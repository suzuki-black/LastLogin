; SPDX-License-Identifier: MIT
; kanji_asm.s — 漢字ROM から 16x16 の字形 32 バイトを g_kraw へ読む。
; 第1水準は I/O D8h/D9h、第2水準は DAh/DBh。番地 = 字番号 × 32。
; 下位のポートに字番号の下位 6bit、上位のポートに上位 6bit を書き、上位のポートから 32 回読む。
; 字形は 8x8 の 4 ブロック（左上・右上・左下・右下）の順に並んでいる。

	.module	kanji_asm

	.globl	_kanji_read
	.globl	_g_kraw

	.area	_HOT		; RAM で実行（MEMORY_MAP の hot: 行）

; void kanji_read(u16 index)   HL = 字番号。bit15 が立っていれば第2水準
_kanji_read:
	ld	c, #0xD8
	bit	7, h
	jr	z, 1$
	ld	c, #0xDA
	res	7, h
1$:	ld	a, l
	and	a, #0x3F
	out	(c), a
	add	hl, hl
	add	hl, hl			; H = 字番号 >> 6
	ld	a, h
	and	a, #0x3F
	inc	c
	out	(c), a
	ld	hl, #_g_kraw
	ld	b, #32
	inir
	ret
