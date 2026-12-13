/* SPDX-License-Identifier: MIT */
/* ram.h — RAM に置く変数はすべてここに宣言する（仕様 §13）。実体は ram.c。
 * 合計は make の最後に "RAM used" として表示される。 */
#ifndef RAM_H
#define RAM_H
#include "types.h"
#include "sys/vdp.h"
#include "sys/bios.h"
#include "sys/bgmdrv.h"
#include "core/save.h"
#include "core/fat12.h"
#include "ui/screen.h"
#include "ui/popup.h"
#include "core/scn_vm.h"
#include "ui/view.h"
#include "ui/anim.h"

/* sys/: バンクと描画 */
extern u8 g_cart_slot;
extern u8 g_bank_code, g_bank_dataA, g_bank_dataB;
extern VdpCmd g_vdpcmd;
extern u8 g_gx, g_gy, g_gpage;  /* 次に描く字の位置（バイト単位の x、y、ページ） */
extern u8 g_rect_w, g_rect_h;   /* vdp_rect の大きさ（バイト、行） */
extern u8 g_glut_fg, g_glut_bg; /* 色の表（GLUT_ADDR）をいまどの色で作ってあるか。0xFF = まだ */
extern u8 g_kraw[32];           /* 漢字ROM から読んだ 1 字 */
extern const char *g_txt_rest;  /* txt_draw が描き終えた位置（折り返し用） */
extern u8 g_txt_maxcol;         /* 文字をこの桁の手前で止める（0 = 画面の右端） */
extern u8 g_txt_target;         /* 文字列の 03h（依頼の相手）に出す人物 */

/* sys/: 入力・音・ディスク */
extern u8 g_input_held, g_input_pressed;
extern u16 g_digit_held;
extern u8 g_digit_pressed;
extern u8 g_beep_frames;
extern DiskReq g_diskreq;
extern u8 g_sector[512];
extern BgmCh g_bgm_ch[BGM_TRACKS];
extern BgmCh g_sfx_ch[SFX_TRACKS];
extern u8 g_bgm_song, g_bgm_nch, g_bgm_rhythm, g_bgm_page;
extern u16 g_bgm_base;
extern u8 g_sfx_song, g_sfx_nch, g_sfx_page;
extern u16 g_sfx_base;
extern u16 g_bgm_ticks;               /* BGM を進めた回数（1/60 秒単位。テンポの確認用） */
extern u16 g_bgm_clock, g_bgm_acc;    /* テンポの時計（システムタイマーの値と、たまった経過） */
extern volatile u8 g_isr_safe;        /* 1 = 割り込みで BGM を進めてよい（ディスクと長い PCM の間は 0） */
extern u8 g_timi_stub[32];            /* H.TIMI から飛ぶ RAM の入口（sys/bgmdrv.c） */
extern u8 g_pcm_page, g_pcm_rate, g_pcm_off;
extern u8 g_pcm_meter;              /* 0 でなければ、再生中に音量の棒を描く上端の y（録音の再生。sys/pcm_asm.s） */
extern u16 g_pcm_ptr, g_pcm_len;

/* セーブ */
extern SaveData g_save;
extern u8 g_save_slot;         /* 次に書くスロット 0=A 1=B */
extern FatInfo g_fat;          /* セーブディスクの FAT12 と LLSAVE.DAT の場所（core/fat12.h） */
extern u8 g_save_status;       /* 起動時ロードの結果 SD_* */

/* 画面 */
extern const Screen *g_screen_cur, *g_screen_next;
extern u8 g_dirty;
extern u16 g_boot_magic;      /* 起動完了の目印（自動テストが待つ） */
extern u8 g_test_keys;        /* 自動テストが書くボタン（次のフレームで 1 回だけ押したことになる） */
extern u8 g_test_digit;       /* 自動テストが書く数字キー（数字 + 1。0 = なし） */
extern u8 g_ui_state;         /* UIS_*: 自動テストが「いま押してよいか」を知るため */
extern u8 g_cursor;
extern u8 g_menu_pos;         /* メニューへ戻ったときのカーソル位置 */
extern u8 g_step;             /* 画面の中の段階（ダイヤラの進み具合など） */
extern u16 g_popup[POPUP_MAX + 1];  /* 選択の箱の中身（ui/popup.h） */
extern u8 g_chat_auto;        /* 自動リロード */
extern u8 g_chat_can_say;     /* 答えを待っている選択肢がある（発言のボタンを光らせる） */
extern u16 g_chat_frames;     /* 自動リロードまでの数え */
extern u8 g_view_off;         /* チャットのログをどれだけ古い方へ送って読んでいるか */
extern u8 g_ring_ok;          /* ページ 1 の輪（チャットのログの写し）が表のログと同じか。ページ 1 に書いたら 0（ui/chat_draw.c） */
extern u8 g_ring_b;           /* 輪を出すときの R#23（表示の行 y は輪の行 y + g_ring_b） */
extern u8 g_ring_y0, g_ring_rows;   /* 輪に写してある範囲（表の y と行数） */
extern u16 g_ring_dirty;      /* 表で描き直した範囲の行（ビット）。次に送るとき輪へ写す */
extern u8 g_ringq_y0, g_ringq_rows; /* 次に送る範囲（ui/ring.c の ring_begin に渡す） */
extern u8 g_dial_tried;        /* この夜、一度かけて話し中だった */
extern u8 g_desk_last, g_desk_frames;   /* デスクトップのダブルクリック（1 回目に押したアイコンと、それからのフレーム） */
extern u8 g_ptr_x, g_ptr_y, g_ptr_tx, g_ptr_ty, g_ptr_hide, g_ptr_moved;
extern u8 g_nav_x, g_nav_y, g_nav_on, g_nav_moved;   /* ナビゲーションモードのポインタ（sys/pointer.c） */   /* マウスのポインタの演出（sys/pointer.c） */
extern u8 g_vev[3], g_vpick, g_vcur;   /* 推理の提出: 添える証拠（メモの欄 + 1）、メモ帳で選んでいる欄、カーソル */
extern u8 g_ending, g_end_sec, g_end_frames;   /* 結末の画面: 選ばれた結末、出している区切り、流すフレーム（= R#23） */
extern u8 g_roll_on, g_roll_next;              /* スタッフロール: 割り込みで R#23 を送る / 次の行を描く g_end_frames */
extern u16 g_end_line;
extern LogRow g_logrow;      /* log_get の結果（メモ帳・推理の提出から過去ログの行を読む） */
extern LogRow g_unit[4];     /* log_unit_far の結果: 1 つの発言の行（UNIT_MAX 行まで） */
extern View g_view;
extern Marquee g_mq[2];       /* 流れる文字（ui/anim.h） */
extern u8 g_anim_frames, g_anim_phase;           /* 行を読む画面と一覧の画面（ui/view.h） */
extern u16 g_measure[4];      /* 診断画面の計測値: [0] 全画面の描画 [1] 1 行の差し込み（フレーム）[2] バンクの NG 数 [3] PCM の後の確認 */

/* crt0.s が置く静的 RAM の終端 */
extern const u16 ram_end;
#endif
