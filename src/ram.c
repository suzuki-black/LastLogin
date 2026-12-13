/* SPDX-License-Identifier: MIT */
/* ram.c — RAM 変数の実体。初期値は crt0 がゼロ化するので書かない */
#include "ram.h"
#include "core/doc.h"
#include "core/request.h"

u8 g_cart_slot;
u8 g_bank_code, g_bank_dataA, g_bank_dataB;
VdpCmd g_vdpcmd;
u8 g_gx, g_gy, g_gpage;
u8 g_rect_w, g_rect_h;
u8 g_glut_fg, g_glut_bg;
u8 g_kraw[32];
const char *g_txt_rest;
u8 g_txt_maxcol;
u8 g_txt_target;

u8 g_input_held, g_input_pressed;
u16 g_digit_held;
u8 g_digit_pressed;
u8 g_beep_frames;
DiskReq g_diskreq;
u8 g_sector[512];
BgmCh g_bgm_ch[BGM_TRACKS];
BgmCh g_sfx_ch[SFX_TRACKS];
u8 g_bgm_song, g_bgm_nch, g_bgm_rhythm, g_bgm_page;
u16 g_bgm_base;
u8 g_sfx_song, g_sfx_nch, g_sfx_page;
u16 g_sfx_base;
u16 g_bgm_ticks;
u16 g_bgm_clock, g_bgm_acc;
volatile u8 g_isr_safe;
u8 g_timi_stub[32];
u8 g_pcm_page, g_pcm_rate, g_pcm_off, g_pcm_meter;
u16 g_pcm_ptr, g_pcm_len;

SaveData g_save;
u8 g_save_slot;
FatInfo g_fat;
u8 g_save_status;

const Screen *g_screen_cur, *g_screen_next;
u8 g_dirty;
u16 g_boot_magic;
u8 g_test_keys;
u8 g_test_digit;
u8 g_ui_state;
u8 g_cursor;
u8 g_menu_pos;
u8 g_step;
u16 g_popup[POPUP_MAX + 1];
u8 g_chat_auto;
u8 g_chat_can_say;
u16 g_chat_frames;
u8 g_view_off;
u8 g_ring_ok;
u8 g_ring_b;
u8 g_ring_y0;
u8 g_ring_rows;
u16 g_ring_dirty;
u8 g_ringq_y0;
u8 g_ringq_rows;
u8 g_dial_tried;
u8 g_desk_last, g_desk_frames;
u8 g_ptr_x, g_ptr_y, g_ptr_tx, g_ptr_ty, g_ptr_hide, g_ptr_moved;
u8 g_nav_x, g_nav_y, g_nav_on, g_nav_moved;
ScnVm g_vm;
u8 g_doc_count;
u8 g_doclist[DOCLIST_MAX];
u8 g_req_target, g_req_via;
LogRow g_log[LOG_MAX];
LogRow g_logrow;
LogRow g_unit[4];
u8 g_vev[3], g_vpick, g_vcur;
u8 g_ending, g_end_sec, g_end_frames, g_roll_on, g_roll_next;
u16 g_end_line;
View g_view;
Marquee g_mq[2];
u8 g_anim_frames, g_anim_phase;
u16 g_measure[4];
