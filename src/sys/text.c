/* SPDX-License-Identifier: MIT */
/* text.c — 文字列描画。文字列のページの目次（TEXT0 ページ先頭）から位置を引く。
 * 漢字ROM の字番号: 非漢字は (hi-20h)*96+(lo-20h)、第1水準は 1024+(hi-30h)*96+(lo-20h)、
 * 第2水準（hi >= 50h）は別の ROM で (hi-50h)*96+(lo-20h)。 */
#include "text.h"
#include "vdp.h"
#include "bios.h"
#include "bank.h"
#include "../ram.h"
#include "../config.h"
#include "../data/rompages.h"
#include "../data/scn_ids.h"

void kanji_read(u16 index);

static u16 sjis_index(u8 s1, u8 s2)
{
    u8 hi, lo;
    if (s1 >= 0xE0) s1 -= 0x40;
    hi = (u8)((s1 - 0x81) * 2 + 0x21);
    if (s2 >= 0x9F) {
        hi++;
        lo = (u8)(s2 - 0x7E);
    } else {
        lo = (u8)(s2 - 0x1F);
        if (s2 >= 0x80) lo--;
    }
    if (hi < 0x30) return (u16)((hi - 0x20) * 96 + (lo - 0x20));
    if (hi < 0x50) return (u16)(1024 + (hi - 0x30) * 96 + (lo - 0x20));
    return (u16)(0x8000u | ((hi - 0x50) * 96 + (lo - 0x20)));
}

/* 4 ドット（上位ビットが左）→ 4bpp の 2 バイト、の 16 通りの表（vdp_asm.s の exp8 が引く）。
 * 前と同じ色なら作り直さない */
static void set_colors(u8 fg, u8 bg)
{
    u8 *t = (u8 *)GLUT_ADDR;
    u8 c[4], n;
    if (fg == g_glut_fg && bg == g_glut_bg) return;
    g_glut_fg = fg;
    g_glut_bg = bg;
    c[0] = (u8)((bg << 4) | bg);
    c[1] = (u8)((bg << 4) | fg);
    c[2] = (u8)((fg << 4) | bg);
    c[3] = (u8)((fg << 4) | fg);
    for (n = 0; n < 16; n++) {
        *t++ = c[n >> 2];
        *t++ = c[n & 3];
    }
}

static u8 is_lead(u8 c)
{
    return (u8)((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC));
}

/* 漢字ROM に無い字（02h + 番号, tools/build_scn.py の GLYPHS）。字形の並びは漢字ROM と同じ 8x8 の 4 つ */
static const u8 glyphs[1][32] = {
    { 0x07, 0x08, 0x30, 0x20, 0x40, 0x81, 0x82, 0x80, 0xE0, 0x10, 0x0C, 0x04, 0x82, 0x81, 0x81, 0x81,
      0x80, 0x80, 0x80, 0x43, 0x20, 0x30, 0x08, 0x07, 0x81, 0x81, 0x81, 0xE2, 0x04, 0x0C, 0x10, 0xE0 },   /* ① */
};
static const u16 npc_names[NPC_COUNT] = { NPC_NAME_IDS };

/* 01h はプレイヤーのハンドル（シナリオの {あなた}）、02h + 番号は専用の字形、03h は依頼の相手（g_txt_target）の名前、
 * 04h + N は行の頭から N 桁目へ飛ぶ（{桁:N}。飛んだところは描かない）、05h はいまの作中の時刻 HH:MM（{時刻}） */
static u8 left;                     /* txt_draw の行の頭の桁 */
static u8 put(u8 cx, const char *s, u8 lim)
{
    while (*s && cx < lim) {
        u8 c = (u8)*s;
        g_gx = (u8)(cx << 2);
        if (c == 4 && s[1]) {
            u8 to = (u8)(left + (u8)s[1]);
            if (cx < to) cx = to;
            s += 2;
            continue;
        }
        if (c == 5) {
            char t[6];
            u8 h = (u8)(g_save.clock / 60), m = (u8)(g_save.clock % 60);
            t[0] = (char)('0' + h / 10); t[1] = (char)('0' + h % 10); t[2] = ':';
            t[3] = (char)('0' + m / 10); t[4] = (char)('0' + m % 10); t[5] = 0;
            s++;
            cx = put(cx, t, lim);
            continue;
        }
        if (c == 1) {
            s++;
            cx = put(cx, g_save.handle, lim);
            continue;
        }
        if (c == 2 && s[1]) {
            u8 i;
            for (i = 0; i < 32; i++) g_kraw[i] = glyphs[(u8)s[1] - 1][i];
            vdp_glyph16();
            s += 2;
            cx += 2;
            continue;
        }
        if (c == 3) {                             /* 名前は別の文字列のページにあるかもしれない。描いたら窓を戻す */
            u8 page = g_bank_dataB;
            s++;
            if (g_txt_target >= 1 && g_txt_target <= NPC_COUNT) cx = put(cx, txt_ptr(npc_names[g_txt_target - 1]), lim);
            bank_dataB(page);
            continue;
        }
        if (is_lead(c) && s[1]) {
            if (cx + 1 >= lim) break;
            s++;
            kanji_read(sjis_index(c, (u8)*s++));
            vdp_glyph16();
            cx += 2;
        } else {
            s++;
            vdp_glyph8(BIOS_CGTABL + (u16)c * 8);
            cx++;
        }
    }
    g_txt_rest = s;                 /* 右端で止まったら続きの位置（折り返し用） */
    return cx;
}

/* 英数字の語（ドメイン・アドレスの字を含む） */
static u8 word(u8 c)
{
    return (u8)((c >= '0' && c <= '9') || ((u8)(c | 0x20) >= 'a' && (u8)(c | 0x20) <= 'z') ||
                c == '.' || c == '-' || c == '@' || c == '_' || c == '<' || c == '>');
}

/* 枠（g_txt_maxcol）で切るとき、ドメインやアドレス（「.」を含む語）の途中では切らず、その語の手前で止める。
 * 切れた「…shiominet.ne.jp」が、本物のドメインに見えないように（作中のドメインは末尾が .example。DECISIONS #75） */
static u8 guard(u8 cx, const char *s, u8 lim)
{
    const char *t;
    u8 in = 0, wx = 0, dot = 0;
    while (*s) {
        u8 c = (u8)*s, lead = (u8)(is_lead(c) && s[1]);
        if (c < 6) return lim;                        /* 特別な印のある文字列は見ない */
        if (lead ? cx + 1 >= lim : cx >= lim) {       /* この字から切れる */
            if (!in || lead || !word(c)) return lim;
            for (t = s; word((u8)*t); t++) if (*t == '.') dot = 1;
            return dot ? wx : lim;
        }
        if (!lead && word(c)) { if (!in) { in = 1; wx = cx; dot = 0; } if (c == '.') dot = 1; }
        else in = 0;
        s += lead ? 2 : 1;
        cx += lead ? 2 : 1;
    }
    return lim;
}

u8 txt_draw(u8 cx, u8 y, const char *s, u8 fg, u8 bg)
{
    set_colors(fg, bg);
    g_gy = y;
    left = cx;
    if (g_txt_maxcol) return put(cx, s, guard(cx, s, g_txt_maxcol));   /* 枠の中で止める */
    return put(cx, s, TEXT_COLS);                                       /* 0 = 画面の右端 */
}

u8 txt_width(const char *s)
{
    u8 w = 0;
    while (*s) {
        if (is_lead((u8)*s) && s[1]) { s++; w++; }
        w++;
        s++;
    }
    return w;
}

/* 目次: u16 件数, {u8 ページ, u16 位置} × 件数（その文字列の集まりの最初のページの中身の先頭）。
 * 目次が 1 ページに入らないときは、TXT_DIR_PER_PAGE 件ずつ続くページに分かれている（tools/build_data.py の pack）。
 * id の最上位ビットが立っていればシナリオの文字列（画面の文言のページの後ろ, tools/build_scn.py） */
#define TXT_DIR_PER_PAGE 2724           /* (8192 - 16 - 2) / 3。tools/build_data.py の DIR_PER_PAGE */
const char *txt_ptr(u16 id)
{
    const u8 *dir;
    u8 base = PAGE_TEXT0, page, dpage = 0;
    u16 off;
    if (id & 0x8000) {
        base += SCN_TEXT_PAGE;
        id &= 0x7FFF;
    }
    while (id >= TXT_DIR_PER_PAGE) { id -= TXT_DIR_PER_PAGE; dpage++; }
    bank_dataB((u8)(base + dpage));
    dir = (const u8 *)(WIN_DATAB + PAGE_HDR_SIZE + 2 + id * 3);
    page = dir[0];
    off = (u16)(dir[1] | (dir[2] << 8));
    bank_dataB((u8)(base + page));
    return (const char *)(WIN_DATAB + PAGE_HDR_SIZE + off);
}

u8 txt_id(u8 cx, u8 y, u16 id, u8 fg, u8 bg)
{
    return txt_draw(cx, y, txt_ptr(id), fg, bg);
}

/* u32 の割り算は遅いので 10 のべき乗を引いて桁を出す */
static const u32 pow10[10] = {
    1000000000UL, 100000000UL, 10000000UL, 1000000UL, 100000UL,
    10000UL, 1000UL, 100UL, 10UL, 1UL,
};

u8 txt_num(u8 cx, u8 y, u32 v, u8 fg, u8 bg)
{
    char buf[11];
    u8 i, n = 0;
    for (i = 0; i < 10; i++) {
        char d = '0';
        while (v >= pow10[i]) { v -= pow10[i]; d++; }
        if (d != '0' || n || i == 9) buf[n++] = d;
    }
    buf[n] = 0;
    return txt_draw(cx, y, buf, fg, bg);
}

/* 0 で埋めた width 桁（アクセスカウンタの「001234」） */
u8 txt_num_pad(u8 cx, u8 y, u32 v, u8 width, u8 fg, u8 bg)
{
    char buf[11];
    u8 i = width;
    if (i > 10) i = 10;
    buf[i] = 0;
    while (i--) {
        u8 d = 0;
        u32 q = v / 10;
        d = (u8)(v - q * 10);
        v = q;
        buf[i] = (char)('0' + d);
    }
    return txt_draw(cx, y, buf, fg, bg);
}

u8 txt_hex(u8 cx, u8 y, u16 v, u8 digits, u8 fg, u8 bg)
{
    char buf[5];
    u8 i = digits;
    buf[i] = 0;
    while (i--) {
        u8 d = (u8)(v & 15);
        buf[i] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
        v >>= 4;
    }
    return txt_draw(cx, y, buf, fg, bg);
}

u8 txt_id_width(u16 id)
{
    return txt_width(txt_ptr(id));
}
