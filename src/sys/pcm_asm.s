; SPDX-License-Identifier: MIT
; pcm_asm.s — turboR の PCM（8bit DAC, I/O A4h = データ / A5h = 制御）を自前で流す。
; BIOS の PCMPLY は使わない: ROM のページを跨いで流す・STOP で止めない・切れ目で途切れさせないため。
; A4h を読むと約 15.7kHz で進む 2bit のカウンタ、A4h に書くとカウンタが 0 に戻る（openMSX の
; MSXTurboRPCM.cc で確認。DECISIONS #6）。カウンタが g_pcm_rate（1 か 2）になるのを待って 1 標本ずつ書く。
; 標本は符号なし 8bit（80h が中心）。割り込みは止めたまま。256 標本ごとにキーを見る。

	.module	pcm_asm

PCM_DATA  = 0xA4
PCM_CTRL  = 0xA5
PPI_B     = 0xA9
PPI_C     = 0xAA
BANK_DATAB = 0x7800
WIN_B     = 0xA000
PAGE_HDR  = 16

	.globl	_pcm_run
	.globl	_g_pcm_page
	.globl	_g_pcm_len
	.globl	_g_pcm_ptr
	.globl	_g_pcm_rate
	.globl	_g_bank_dataB
	.globl	_g_test_keys

	.area	_HOT		; RAM で実行（窓 A000h を切り替えながら走る。前作 DECISIONS #72）

; u8 pcm_run(void)   ページ g_pcm_page の番地 g_pcm_ptr（窓 A000h の中）から g_pcm_len 標本を流す。
;                    素材は続けて詰めてあるので、ページの途中から始まり、次のページへ続く。キーで打ち切ったら 1
_pcm_run:
	di
	in	a, (PCM_CTRL)
	and	a, #0x1F
	ld	(old_ctrl), a
	ld	a, #0x02		; MUTE = 1（音を出す）, BUFF = 0（書いた時に出る）
	out	(PCM_CTRL), a
	xor	a, a
	ld	(armed), a
	ld	a, (_g_pcm_rate)
	ld	e, a
	ld	a, (_g_pcm_page)
	ld	d, a
	ld	bc, (_g_pcm_len)
	ld	a, b
	or	a, c
	jr	z, done
	ld	hl, (_g_pcm_ptr)
	ld	a, d
	ld	(BANK_DATAB), a
sample:
	in	a, (PCM_DATA)
	and	a, #0x03
	cp	a, e
	jr	c, sample
	ld	a, (hl)
	out	(PCM_DATA), a
	dec	bc
	ld	a, b
	or	a, c
	jr	z, done
	inc	hl
	ld	a, l
	or	a, a
	jr	nz, sample
	call	keys			; 256 標本ごと
	jr	nz, skipped
	ld	a, h
	cp	a, #0xC0
	jr	nz, sample
	inc	d			; ページの終わり: 次のページへ
	ld	a, d
	ld	(BANK_DATAB), a
	ld	hl, #(WIN_B + PAGE_HDR)
	jr	sample
skipped:
	ld	l, #1
	jr	finish
done:
	ld	l, #0
finish:
	ld	a, #0x80		; 中心に戻す（残すとブツッと鳴る）
	out	(PCM_DATA), a
	ld	a, (old_ctrl)
	or	a, #0x02
	out	(PCM_CTRL), a
	ld	a, (_g_bank_dataB)
	ld	(BANK_DATAB), a
	ld	a, l
	ei
	ret

; SPACE / RETURN / ESC が「離れてから押された」ら NZ。始める時に押しっぱなしのキーでは止めない。
; 自動テストの g_test_keys は押したことにする。BC, DE, HL を保つ
keys:
	ld	a, (_g_test_keys)
	or	a, a
	jr	nz, 3$
	push	bc
	in	a, (PPI_C)
	and	a, #0xF0
	or	a, #8
	out	(PPI_C), a
	in	a, (PPI_B)
	cpl
	and	a, #0x01		; 行 8: SPACE
	ld	b, a
	in	a, (PPI_C)
	and	a, #0xF0
	or	a, #7
	out	(PPI_C), a
	in	a, (PPI_B)
	cpl
	and	a, #0x84		; 行 7: RETURN, ESC
	or	a, b
	pop	bc
	jr	nz, 1$
	ld	a, #1
	ld	(armed), a
	xor	a, a
	ret
1$:	ld	a, (armed)
	or	a, a
	ret
3$:	xor	a, a
	ld	(_g_test_keys), a
	inc	a
	ret

	.area	_DATA
old_ctrl:	.ds	1
armed:		.ds	1
