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

	.area	_DATA
cur_y:	.ds	1
