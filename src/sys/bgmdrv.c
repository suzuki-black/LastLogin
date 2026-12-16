/* SPDX-License-Identifier: MIT */
/* bgmdrv.c — OPLL の BGM と効果音を VBLANK 割り込み（H.TIMI）で 1/60 秒ずつ進める（前作 DECISIONS #71, #74）。
 * 曲データはページ BGMDATA0〜 にあり、割り込みの中で窓 A（8000h）に載せて読み、終わったら窓をメインの状態に戻す。
 * ★このドライバはコードのバンク（BGM）にある（DECISIONS #45。前は #5 でカーネル）。H.TIMI からはまず RAM の小さな
 *   入口に飛び、g_isr_safe が 1 のとき（カートリッジが 4000h に居るとき）だけ、窓 6000h をこのバンクに切り替えて
 *   bgm_isr を呼び、終わったら g_bank_code（割り込まれた側のバンク）に戻す。外からは中継（FAR）で呼ぶ。
 *   ディスクの読み書き（4000h にディスク ROM が出る）と長い PCM の前後は bgm_hold / bgm_release で包む。
 * ★テンポは割り込みの回数でなく時計で数える。turboR のシステムタイマー（I/O E6h/E7h, 3.911µs ごとに 1 進む
 *   16bit）で前の割り込みからの経過を測り、その分だけ進める。短い PCM で割り込みを落としても追いつく。 */
#include "bgmdrv.h"
#include "../far.h"
#include "../ram.h"
#include "../data/rompages.h"

__sfr __at 0x7C opll_addr;
__sfr __at 0x7D opll_data;
__sfr __at 0xE6 sys_timer_lo;
__sfr __at 0xE7 sys_timer_hi;
__sfr __at 0x99 vdp_ctrl;
extern volatile u8 g_split_on;               /* sys/vdp_asm.s。2 = タイトルのモードの切り替え */

#define TICK_UNITS 4262u        /* 1/60 秒 = 16,667µs ÷ 3.911µs */
#define MAX_CATCHUP 15          /* 1 回の割り込みで追いつく上限（1/4 秒ぶん） */
#define REG_DATAA (*(volatile u8 *)0x7000)
#define PAGE_BASE ((const u8 *)0x8010)       /* ページの中身は窓の先頭 + 10h から */
#define H_TIMI    ((volatile u8 *)0xFD9F)
#define RHYTHM_TRACK 0xFF       /* phys がこれならリズムの行 */

/* オクターブ = OPLL のブロックとしたときの 12 音の F ナンバー（A4 = 440Hz） */
static const u16 fnum[12] = { 172, 183, 194, 205, 217, 230, 244, 258, 274, 290, 307, 326 };

static u16 timer_now(void)
{
    u8 h, l;
    do {
        h = sys_timer_hi;
        l = sys_timer_lo;
    } while (h != sys_timer_hi);
    return (u16)((h << 8) | l);
}

static void clock_reset(void)
{
    g_bgm_clock = timer_now();
    g_bgm_acc = 0;
}

/* ★OPLL はアドレスの後に約 3.4µs、データの後に約 23.5µs 待たせる。R800 は速いので回して待つ */
static void opll_w(u8 reg, u8 val)
{
    volatile u8 i;
    opll_addr = reg;
    for (i = 0; i < 2; i++) { }
    opll_data = val;
    for (i = 0; i < 12; i++) { }
}

/* 効果音が借りている音に、曲の側からは書かない（状態だけ進める） */
static u8 g_quiet;

static void ch_w(u8 reg, u8 val)
{
    if (!g_quiet) opll_w(reg, val);
}

static void key_off(BgmCh *c, u8 phys)
{
    ch_w((u8)(0x20 + phys), (u8)((c->hi & 0x0F) | c->sus));
    c->on = 0;
}

static void note_on(BgmCh *c, u8 phys, u8 note)
{
    u8 block = (u8)(note / 12);
    u16 f = (u16)(fnum[note % 12] + c->detune);
    if (block > 7) block = 7;
    key_off(c, phys);
    c->lo = (u8)f;
    c->hi = (u8)((block << 1) | ((f >> 8) & 1));
    ch_w((u8)(0x10 + phys), c->lo);
    ch_w((u8)(0x20 + phys), (u8)(0x10 | c->sus | c->hi));
    c->on = 1;
}

/* 音でも休みでもない命令を 1 つ片づける。s は曲の先頭 */
static void command(BgmCh *c, u8 phys, u8 b, const u8 *s)
{
    u8 v = s[c->pos++];
    u8 i;
    switch (b) {
    case 0x81: c->inst = (u8)((v << 4) | (c->inst & 0x0F)); ch_w((u8)(0x30 + phys), c->inst); break;
    case 0x82: c->inst = (u8)((c->inst & 0xF0) | (v & 0x0F)); ch_w((u8)(0x30 + phys), c->inst); break;
    case 0x83: c->sus = v ? 0x20 : 0; break;
    case 0x85: c->detune = (s8)v; break;
    case 0x86:                                  /* ユーザー音色（音色 0）の 8 バイト */
        c->pos--;
        for (i = 0; i < 8; i++) opll_w(i, s[c->pos++]);
        break;
    case 0x87:
        if (c->lp_sp < 2) { c->lp_cnt[c->lp_sp] = v; c->lp_pos[c->lp_sp] = c->pos; c->lp_sp++; }
        break;
    case 0x89: c->gate = v; break;
    case 0x8A:                                  /* リズムの音量 3 バイト（R#36〜38） */
        opll_w(0x36, v);
        opll_w(0x37, s[c->pos++]);
        opll_w(0x38, s[c->pos++]);
        break;
    default: break;
    }
}

static void loop_end(BgmCh *c)
{
    if (!c->lp_sp) return;
    if (--c->lp_cnt[c->lp_sp - 1]) c->pos = c->lp_pos[c->lp_sp - 1];
    else c->lp_sp--;
}

static void play(BgmCh *c, u8 phys, u8 b)
{
    if (phys == RHYTHM_TRACK) {                 /* 叩き直すために、いったん全部離す */
        opll_w(0x0E, 0x20);
        opll_w(0x0E, (u8)(0x20 | b));
    } else {
        note_on(c, phys, b);
    }
}

/* 次の音か休みまで読む。曲の終わりは繰り返し位置へ（無ければその行は止まる） */
static void step(BgmCh *c, u8 phys, const u8 *s)
{
    u8 guard;
    for (guard = 0; guard < 48; guard++) {
        u8 b = s[c->pos++];
        if (b < 0x80) {
            play(c, phys, b);
            c->wait = s[c->pos++];
            c->goff = c->gate < c->wait ? c->gate : 0;
            return;
        }
        if (b == 0x80 || b == 0x84) {           /* 休み / 前の音をのばす（タイ） */
            if (b == 0x80 && phys != RHYTHM_TRACK) key_off(c, phys);
            c->wait = s[c->pos++];
            c->goff = (b == 0x84 && c->gate < c->wait) ? c->gate : 0;
            return;
        }
        if (b == 0xFE) { c->loop = c->pos; continue; }
        if (b == 0xFF) {
            if (!c->loop) { c->wait = 0; c->pos--; if (phys != RHYTHM_TRACK) key_off(c, phys); return; }
            c->pos = c->loop;
            continue;
        }
        if (b == 0x88) { loop_end(c); continue; }
        command(c, phys, b, s);
    }
    c->wait = 0;                                /* 音の無い繰り返し: 止める */
}

static void tick_track(BgmCh *c, u8 phys, const u8 *s)
{
    if (c->wait == 0) return;                   /* 止まった行 */
    if (--c->wait == 0) step(c, phys, s);
    else if (c->wait == c->goff && phys != RHYTHM_TRACK) key_off(c, phys);
}

#define SFX_BASE() ((u8)(g_bgm_rhythm ? 4 : 7))

static void tick_bgm(void)
{
    const u8 *s = PAGE_BASE + g_bgm_base;
    u8 i, base = SFX_BASE();
    g_bgm_ticks++;
    for (i = 0; i < g_bgm_nch; i++) {
        g_quiet = (u8)(g_sfx_song && i >= base && i < base + SFX_TRACKS);
        tick_track(&g_bgm_ch[i], i, s);
    }
    g_quiet = 0;
    if (g_bgm_rhythm) tick_track(&g_bgm_ch[g_bgm_nch], RHYTHM_TRACK, s);
}

/* 効果音が終わったら、借りていた音を曲に返す（音色と音量を書き直す。音は次のノートから） */
static void sfx_end(void)
{
    u8 i, base = SFX_BASE();
    g_sfx_song = 0;
    for (i = 0; i < SFX_TRACKS; i++) {
        u8 p = (u8)(base + i);
        opll_w((u8)(0x20 + p), 0);
        if (p < g_bgm_nch) opll_w((u8)(0x30 + p), g_bgm_ch[p].inst);
    }
}

static void tick_sfx(void)
{
    const u8 *s = PAGE_BASE + g_sfx_base;
    u8 i, alive = 0, base = SFX_BASE();
    for (i = 0; i < g_sfx_nch; i++) {
        tick_track(&g_sfx_ch[i], (u8)(base + i), s);
        if (g_sfx_ch[i].wait) alive = 1;
    }
    if (!alive) sfx_end();
}

/* VBLANK 割り込みから呼ばれる。前の呼び出しからの実時間ぶん進める */
FAR(void, bgm_isr, (void))
{
    u16 now;
    u8 n = 0;
    /* スタッフロールの縦スクロール（ui/ending.c）: 毎フレーム 1 ドット送る。メインが次の行の字を描いている間も止まらない
     * （前はメインで送っていて、1 行（16 ドット）ごとに字を描く 10 フレームほど止まった。DECISIONS #73）。
     * 割り込みの中なので di のまま R#23 を書く。メインの VDP の操作は di の区間に閉じている（sys/vdp_asm.s） */
    if (g_roll_on) { vdp_ctrl = ++g_end_frames; vdp_ctrl = 0x80 | 23; }
    if (!g_bgm_song && !g_sfx_song) return;
    /* タイトルは画面の途中でモードを切り替える（ui/title.c）。全部の音を鳴らし直す 1 回は 12ms ほどかかり、
     * di のままだと境目の行の割り込みが待たされて、字の欄の上が絵のモードで映った。その間だけ割り込みを通す
     * （来るのは行の割り込みだけで、その処理は RAM の split_isr。ここは VDP を触らないので、ポートのラッチも乱さない） */
    if (g_split_on == 2) __asm__("ei");
    now = timer_now();
    if (now == g_bgm_clock) {                    /* タイマーが動かない機械: 1 回 = 1/60 秒とみなす */
        g_bgm_acc = TICK_UNITS;
    } else {
        g_bgm_acc += (u16)(now - g_bgm_clock);
        g_bgm_clock = now;
    }
    while (g_bgm_acc >= TICK_UNITS && n < MAX_CATCHUP) {
        g_bgm_acc -= TICK_UNITS;
        if (g_bgm_song) { REG_DATAA = g_bgm_page; tick_bgm(); }
        if (g_sfx_song) { REG_DATAA = g_sfx_page; tick_sfx(); }
        n++;
    }
    if (n == MAX_CATCHUP) g_bgm_acc = 0;         /* 長く止まっていたら追いかけきらない */
    REG_DATAA = g_bank_dataA;                    /* メインが載せていたページへ戻す */
    __asm__("di");                               /* 割り込みの入口（BIOS）へは di で返す */
}

static void silence(void)
{
    u8 ch;
    opll_w(0x0E, 0);
    for (ch = 0; ch < 9; ch++) opll_w((u8)(0x20 + ch), 0);
}

static void clear_tracks(BgmCh *c, u8 n)
{
    u8 *p = (u8 *)c;
    u16 i;
    for (i = 0; i < (u16)n * sizeof(BgmCh); i++) p[i] = 0;
}

/* 曲の目次（BGMDATA0 の先頭）: [曲数][{ページ, 位置 u16} × 曲数]。曲: [旗][行数][各行の位置 u16…] */
static const u8 *open_song(u8 song, u8 *page, u16 *base)
{
    const u8 *dir;
    REG_DATAA = PAGE_BGMDATA0;
    dir = PAGE_BASE + 1 + (u16)(song - 1) * 3;
    *page = (u8)(PAGE_BGMDATA0 + dir[0]);
    *base = (u16)(dir[1] | (dir[2] << 8));
    REG_DATAA = *page;
    return PAGE_BASE + *base;
}

static void start_tracks(BgmCh *c, const u8 *s, u8 n)
{
    u8 i;
    clear_tracks(c, n);
    for (i = 0; i < n; i++) {
        c[i].pos = (u16)(s[2 + i * 2] | (s[3 + i * 2] << 8));
        c[i].wait = 1;                           /* 次の 1/60 秒で最初の音を読む */
    }
}

/* リズムを使う曲: 7〜9 音目を太鼓にして、決まった高さを入れておく */
static void rhythm_setup(void)
{
    opll_w(0x16, 0x20); opll_w(0x17, 0x50); opll_w(0x18, 0xC0);
    opll_w(0x26, 0x05); opll_w(0x27, 0x05); opll_w(0x28, 0x01);
    opll_w(0x0E, 0x20);
}

FAR(void, bgm_play, (u8 song))
{
    const u8 *s;
    if (song == g_bgm_song) return;
    __asm__("di");
    g_bgm_song = 0;
    g_sfx_song = 0;
    silence();
    if (song) {
        s = open_song(song, &g_bgm_page, &g_bgm_base);
        g_bgm_rhythm = (u8)(s[0] & 1);
        g_bgm_nch = s[1];
        start_tracks(g_bgm_ch, s, (u8)(g_bgm_nch + g_bgm_rhythm));
        if (g_bgm_rhythm) rhythm_setup();
        REG_DATAA = g_bank_dataA;
        g_bgm_ticks = 0;
        clock_reset();
        g_bgm_song = song;
    }
    __asm__("ei");
}

FAR(void, bgm_sfx, (u8 song))
{
    const u8 *s;
    __asm__("di");
    if (g_sfx_song) sfx_end();
    s = open_song(song, &g_sfx_page, &g_sfx_base);
    g_sfx_nch = s[1] > SFX_TRACKS ? SFX_TRACKS : s[1];
    start_tracks(g_sfx_ch, s, g_sfx_nch);
    REG_DATAA = g_bank_dataA;
    opll_w((u8)(0x20 + SFX_BASE()), 0);          /* 借りる音で鳴っている曲の音を消す */
    opll_w((u8)(0x21 + SFX_BASE()), 0);
    if (!g_bgm_song) clock_reset();
    g_sfx_song = song;
    __asm__("ei");
}

FAR(u8, bgm_playing, (void))
{
    u8 i;
    if (g_sfx_song) return 1;
    if (!g_bgm_song) return 0;
    for (i = 0; i < g_bgm_nch; i++) if (g_bgm_ch[i].wait) return 1;
    return 0;
}

/* H.TIMI に RAM の入口をつなぐ。入口: push af / g_isr_safe が 0 なら飛ばす / 窓 6000h をこのバンクへ /
 * call bgm_isr / 窓を g_bank_code（割り込まれた側）へ戻す / pop af / 元のフック。
 * このバンクの番号は、ここを中継で呼んだときの g_bank_code（far_tramp が入れる） */
FAR(void, bgm_install, (void))
{
    u8 *p = g_timi_stub;
    u16 safe = (u16)&g_isr_safe, isr = (u16)bgm_isr_b, stub = (u16)g_timi_stub, mirror = (u16)&g_bank_code;
    u8 i, bank = g_bank_code;
    __asm__("di");
    *p++ = 0xF5;                                  /* push af */
    *p++ = 0x3A; *p++ = (u8)safe; *p++ = (u8)(safe >> 8);   /* ld a,(g_isr_safe) */
    *p++ = 0xB7;                                  /* or a */
    *p++ = 0x28; *p++ = 13;                       /* jr z,+13 */
    *p++ = 0x3E; *p++ = bank;                     /* ld a,BGM のバンク */
    *p++ = 0x32; *p++ = 0x00; *p++ = 0x68;        /* ld (6800h),a */
    *p++ = 0xCD; *p++ = (u8)isr; *p++ = (u8)(isr >> 8);     /* call bgm_isr */
    *p++ = 0x3A; *p++ = (u8)mirror; *p++ = (u8)(mirror >> 8); /* ld a,(g_bank_code) */
    *p++ = 0x32; *p++ = 0x00; *p++ = 0x68;        /* ld (6800h),a */
    *p++ = 0xF1;                                  /* pop af */
    for (i = 0; i < 5; i++) *p++ = H_TIMI[i];     /* 元のフック（ディスクのモーター停止などが使う） */
    *p = 0xC9;                                    /* ret */
    H_TIMI[0] = 0xC3; H_TIMI[1] = (u8)stub; H_TIMI[2] = (u8)(stub >> 8);   /* jp 入口 */
    silence();
    g_isr_safe = 1;
    __asm__("ei");
}

FAR(void, bgm_hold, (void))
{
    g_isr_safe = 0;
    silence();
}

FAR(void, bgm_release, (void))
{
    u8 ch;
    if (g_bgm_song) {
        if (g_bgm_rhythm) rhythm_setup();
        for (ch = 0; ch < g_bgm_nch; ch++) {
            BgmCh *c = &g_bgm_ch[ch];
            if (!c->on) continue;
            opll_w((u8)(0x10 + ch), c->lo);
            opll_w((u8)(0x20 + ch), (u8)(0x10 | c->sus | c->hi));
        }
    }
    clock_reset();                               /* 止まっていた間は追いかけない */
    g_isr_safe = 1;
}
