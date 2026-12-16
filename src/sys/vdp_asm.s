; SPDX-License-Identifier: MIT
; vdp_asm.s — VDP I/O の唯一の入口（SDCC sdcccall(1): 第1引数 A/HL, 第2引数 L/DE）
; 1 操作を 1 つの di/ei 区間に閉じる。BIOS の割り込みが S#0 を読むので、
; アドレス設定の途中に割り込みが刺さるとラッチがずれる。
; SCREEN 7 の VRAM 番地 = ページ << 16 | y << 8 | x / 2（1 行 256 バイト）。

	.module	vdp_asm

VDP_DATA = 0x98
VDP_ADDR = 0x99
VDP_IND  = 0x9B
GLUT_HI  = 0xD9			; 色の表は D9E0h〜D9FFh（config.h の GLUT_ADDR。ホットコードの枠の後ろ、スタックの前）
GLUT_LO  = 0xE0

	.globl	_vdp_wreg
	.globl	_vdp_cmd
	.globl	_vdp_wait_cmd
	.globl	_vdp_palette
	.globl	_vdp_pal1
	.globl	_vdp_glyph16
	.globl	_vdp_glyph8
	.globl	_vdp_rect
	.globl	_g_rect_w
	.globl	_g_rect_h
	.globl	_g_gx
	.globl	_g_gy
	.globl	_g_gpage
	.globl	_g_kraw
	.globl	_split_isr
	.globl	_split_old
	.globl	_g_split_on
	.globl	_g_split_r23
	.globl	_g_split_top
	.globl	_g_split_bot
	.globl	_g_split_stage
	.globl	_g_ms_r0a
	.globl	_g_ms_r25a
	.globl	_g_ms_r0b
	.globl	_g_ms_r25b
	.globl	_g_vdp_r8

	.area	_HOT		; RAM で実行（MEMORY_MAP の hot: 行）

; void vdp_wreg(u8 reg, u8 val)   A=reg L=val
_vdp_wreg:
	ld	c, a
	ld	a, l
	di
	out	(VDP_ADDR), a
	ld	a, c
	or	a, #0x80
	out	(VDP_ADDR), a
	ei
	ret

; void vdp_wait_cmd(void)  S#2 の CE が落ちるまで待つ
_vdp_wait_cmd:
	di
	call	wait_cmd_raw
	ei
	ret

; di 済みで呼ぶ。終わったら R#15 を 0 に戻す（BIOS の割り込みは S#0 を読む前提）
; ★待つ間も 1 回ごとに割り込みを通す。縦送り（YMMM）は 10 フレーム近くかかるので、
;   di のまま待つと VBLANK を取りこぼして BGM とフレーム待ちが遅れる。
wait_cmd_raw:
1$:	ld	a, #2
	out	(VDP_ADDR), a
	ld	a, #0x8F
	out	(VDP_ADDR), a
	in	a, (VDP_ADDR)
	ld	c, a
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x8F
	out	(VDP_ADDR), a
	rr	c
	ret	nc
	ei
	nop
	di
	jr	1$

; u8 vdp_busy(void)  VDP のコマンドが走っていれば 1（待たない）
	.globl	_vdp_busy
_vdp_busy:
	di
	ld	a, #2
	out	(VDP_ADDR), a
	ld	a, #0x8F
	out	(VDP_ADDR), a
	in	a, (VDP_ADDR)
	ld	c, a
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x8F
	out	(VDP_ADDR), a
	ei
	ld	a, c
	and	a, #1
	ret

; void vdp_cmd(const VdpCmd *c)   HL -> R#32..R#46 の 15 バイト
; 実行中の VDP が SX/DX を書き換えるので、差分でなく毎回全部書く。
_vdp_cmd:
	di
	call	wait_cmd_raw
	ld	a, #32
	out	(VDP_ADDR), a
	ld	a, #0x91		; R#17 = 32, 自動インクリメント
	out	(VDP_ADDR), a
	ld	bc, #(15 * 256 + VDP_IND)
	otir
	ei
	ret

; void vdp_palette(const u8 *pal)   HL -> 16 色 × 2 バイト
_vdp_palette:
	di
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x90		; R#16 = 0
	out	(VDP_ADDR), a
	ld	bc, #(32 * 256 + 0x9A)
	otir
	ei
	ret

; void vdp_pal1(u8 index, const u8 *pal)   A=番号, DE -> 2 バイト
_vdp_pal1:
	di
	out	(VDP_ADDR), a
	ld	a, #0x90
	out	(VDP_ADDR), a
	ex	de, hl
	ld	bc, #(2 * 256 + 0x9A)
	otir
	ei
	ret

; いまの行 (g_gpage, cur_y, g_gx) に書き込み番地を合わせ、cur_y を 1 進める。di のまま戻る。A, H を壊す
setrow:
	ld	a, (cur_y)
	ld	h, a
	rlca
	rlca
	and	a, #0x03
	ld	l, a
	ld	a, (_g_gpage)
	add	a, a
	add	a, a
	or	a, l
	di
	out	(VDP_ADDR), a
	ld	a, #0x8E		; R#14 = ページ << 2 | y >> 6
	out	(VDP_ADDR), a
	ld	a, (_g_gx)
	out	(VDP_ADDR), a
	ld	a, h
	and	a, #0x3F
	or	a, #0x40
	out	(VDP_ADDR), a
	inc	h
	ld	a, h
	ld	(cur_y), a
	ret

; A の 8 ドットを 4bpp の 4 バイトにして書く。4 ドットずつ色の表（GLUT, 16 通り × 2 バイト）を引いて
; OUTI で 2 バイトずつ出す。C = 98h のまま呼ぶ。B, E, HL を壊す
exp8:
	ld	e, a
	rrca
	rrca
	rrca
	rrca
	and	a, #0x0F
	add	a, a
	add	a, #GLUT_LO
	ld	l, a
	ld	h, #GLUT_HI
	outi
	outi
	ld	a, e
	and	a, #0x0F
	add	a, a
	add	a, #GLUT_LO
	ld	l, a
	ld	h, #GLUT_HI
	outi
	outi
	ret

; ページ 0 に描くときだけ、走っている VDP コマンドの終わりを待つ（コマンドが後から上書きするため）。
; ページ 1 に描くときは待たない: 1 行の差し込みで、ページ 0 の縦送りと並行して裏に描くため
; （ページ 1 を触るコマンドが走っていないことは呼ぶ側が保証する）
glyph_begin:
	ld	a, (_g_gpage)
	or	a, a
	jr	nz, 1$
	di
	call	wait_cmd_raw
	ei
1$:	ld	a, (_g_gy)
	ld	(cur_y), a
	ld	c, #VDP_DATA
	ret

; void vdp_glyph16(void)   g_kraw = 8x8 の 4 ブロック（左上・右上・左下・右下）
_vdp_glyph16:
	push	ix
	call	glyph_begin
	ld	ix, #_g_kraw
	ld	d, #16
1$:	call	setrow
	ld	a, 0 (ix)
	call	exp8
	ld	a, 8 (ix)
	call	exp8
	ei
	inc	ix
	dec	d
	jr	z, 2$
	ld	a, d
	cp	a, #8
	jr	nz, 1$
	push	de			; 上半分が終わった: 左下のブロックへ
	ld	de, #8
	add	ix, de
	pop	de
	jr	1$
2$:	pop	ix
	ret

; void vdp_glyph8(const u8 *bits)   HL -> 8 行。各行を 2 回書いて 8x16 にする
_vdp_glyph8:
	push	ix
	push	hl
	pop	ix
	call	glyph_begin
	ld	d, #8
3$:	call	setrow
	ld	a, 0 (ix)
	call	exp8
	ei
	call	setrow
	ld	a, 0 (ix)
	call	exp8
	ei
	inc	ix
	dec	d
	jr	nz, 3$
	pop	ix
	ret

; void vdp_rect(const u8 *src)   HL -> g_rect_w バイト × g_rect_h 行（4bpp。画像の 1 段）を (g_gpage, g_gy, g_gx) へ
_vdp_rect:
	ex	de, hl
	call	glyph_begin
	ld	a, (_g_rect_h)
7$:	push	af
	call	setrow
	ex	de, hl
	ld	a, (_g_rect_w)
	ld	b, a
	ld	c, #VDP_DATA
	otir
	ex	de, hl
	ei
	pop	af
	dec	a
	jr	nz, 7$
	ret

; ---- 画面の途中で表示を切り替える（チャットのログを滑らかに送る。ui/chat_draw.c） ----
; H.KEYI から飛んでくる（BIOS の割り込みの入口は、全部のレジスタを積んでから H.KEYI を呼び、その後で S#0 を読む）。
; g_split_on のとき、走査線割り込み（S#1 の FH）で、上の境目（R#19 = g_split_top）からは表示をページ 1 にして
; 縦スクロール R#23 = g_split_r23、下の境目（表示の行 g_split_bot）からはページ 0・R#23 = 0 に戻す。
; 走査線割り込みでないとき（VBLANK）は、次のフレームのために上の状態へ戻す。
; ★R#23 を動かすと、走査線割り込みの行も R#23 だけずれる（R#19 は VRAM の行で比べる）ので、下の境目は bot + r23。
; ★ここに来るとき割り込みは禁止。主の側の VDP の操作はどれも di の中なので、ポートのラッチの途中には来ない。
_split_isr:
	ld	a, (_g_split_on)
	or	a, a
	jp	z, _split_old
	ld	a, #1
	out	(VDP_ADDR), a
	ld	a, #0x8F		; R#15 = 1
	out	(VDP_ADDR), a
	in	a, (VDP_ADDR)		; S#1（読むと FH が落ちる）
	ld	b, a
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x8F		; R#15 = 0（BIOS は S#0 を読む）
	out	(VDP_ADDR), a
	rr	b
	ld	a, (_g_split_on)
	dec	a			; ★dec はキャリー（FH）を変えない
	jp	nz, mode_split		; 2 = モードの切り替え（タイトル）
	jr	nc, 2$			; FH でない = VBLANK
	ld	a, #2			; ★行の途中で書き換えると、その行の一部が別のページ・別の送りで出るので、帰線を待つ
	out	(VDP_ADDR), a
	ld	a, #0x8F		; R#15 = 2（HR を読む）
	out	(VDP_ADDR), a
	ld	a, (_g_split_stage)
	or	a, a
	jr	nz, 1$			; 下の境目
	call	hblank
	ld	a, (_g_split_r23)
	ld	c, a
	out	(VDP_ADDR), a
	ld	a, #0x97		; R#23 = r23
	out	(VDP_ADDR), a
	ld	a, #0x3F
	out	(VDP_ADDR), a
	ld	a, #0x82		; R#2 = ページ 1
	out	(VDP_ADDR), a
	ld	a, (_g_vdp_r8)
	or	a, #0x02
	out	(VDP_ADDR), a
	ld	a, #0x88		; R#8 の SPD = 1（ログの範囲ではスプライトを出さない。R#23 はスプライトの縦の位置にも
	out	(VDP_ADDR), a		;   効くので、上の欄にあるポインタがログの中に映り込んだ）
	ld	a, (_g_split_bot)
	add	a, c
	out	(VDP_ADDR), a
	ld	a, #0x93		; R#19 = bot + r23（走査線割り込みの行も R#23 だけずれる）
	out	(VDP_ADDR), a
	ld	a, #1
	jr	3$
1$:	call	hblank
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x97		; R#23 = 0
	out	(VDP_ADDR), a
	ld	a, #0x1F
	out	(VDP_ADDR), a
	ld	a, #0x82		; R#2 = ページ 0
	out	(VDP_ADDR), a
	jr	4$
2$:	xor	a, a			; VBLANK: 次のフレームのために上の状態へ（待たない）
	out	(VDP_ADDR), a
	ld	a, #0x97
	out	(VDP_ADDR), a
	ld	a, #0x1F
	out	(VDP_ADDR), a
	ld	a, #0x82
	out	(VDP_ADDR), a
4$:	ld	a, (_g_vdp_r8)
	out	(VDP_ADDR), a
	ld	a, #0x88		; R#8 を元に（スプライトを出す）
	out	(VDP_ADDR), a
	ld	a, (_g_split_top)
	out	(VDP_ADDR), a
	ld	a, #0x93		; R#19 = top
	out	(VDP_ADDR), a
	xor	a, a
3$:	ld	(_g_split_stage), a
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x8F		; R#15 = 0（hblank が 2 にした）
	out	(VDP_ADDR), a
	jr	_split_old

; タイトル（g_split_on = 2）: 境目の行から下は R#0・R#25 を「後」の値（SCREEN 7）、VBLANK で「前」の値（SCREEN 11）に。
; 境目の前後のラインは、絵も字の欄もバイト 0（どちらのモードでも黒）なので、切り替わる行が少しずれても見えない
mode_split:
	jr	nc, 5$
	ld	a, #2
	out	(VDP_ADDR), a
	ld	a, #0x8F		; R#15 = 2（HR を読む）
	out	(VDP_ADDR), a
	call	hblank
	ld	a, (_g_ms_r0b)
	ld	b, a
	ld	a, (_g_ms_r25b)
	jr	6$
5$:	ld	a, (_g_ms_r0a)
	ld	b, a
	ld	a, (_g_ms_r25a)
6$:	ld	c, a
	ld	a, b
	out	(VDP_ADDR), a
	ld	a, #0x80		; R#0
	out	(VDP_ADDR), a
	ld	a, c
	out	(VDP_ADDR), a
	ld	a, #0x99		; R#25
	out	(VDP_ADDR), a
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x8F		; R#15 = 0
	out	(VDP_ADDR), a
_split_old:				; 元の H.KEYI（vdp.c の vdp_split_install が写す）
	.db	0xC9, 0xC9, 0xC9, 0xC9, 0xC9
	ret

; 水平帰線に入るまで待つ（S#2 の HR が 1 になるまで。R#15 = 2 で呼ぶ）。
; ★R#2（ページ）と R#23（縦の送り）は同じ帰線で書く。openMSX では、走査線割り込みと HR は同じ時点（行の右の縁の
;   始まり）で立ち、ビットマップのモードの R#23 は次の VRAM の読み出しまで遅れて効く。書く順・待ち方・何行前かを
;   27 通り試して（openMSX, FS-A1ST）、境目の外（入室者の行・状態の行）が乱れず、ログの端の乱れが最も少ない形にした。
;   送っている間のいくつかのフレームで、ログの一番上・一番下の 1〜2 行が別の行に見えることは残る
hblank:
6$:	in	a, (VDP_ADDR)
	and	a, #0x20
	jr	z, 6$
	ret
_g_split_on:	.db	0
_g_split_r23:	.db	0
_g_split_top:	.db	0
_g_split_bot:	.db	0
_g_split_stage:	.db	0
_g_ms_r0a:	.db	0		; タイトルの境目より上（SCREEN 11）の R#0・R#25
_g_ms_r25a:	.db	0
_g_ms_r0b:	.db	0		; 境目より下（SCREEN 7）
_g_ms_r25b:	.db	0
_g_vdp_r8:	.db	0		; R#8 にいま書いてある値（sys/pointer.c が書くたびに残す）

	.area	_DATA
cur_y:	.ds	1
