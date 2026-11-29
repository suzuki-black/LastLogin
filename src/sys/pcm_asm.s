; SPDX-License-Identifier: MIT
; pcm_asm.s — turboR の PCM（8bit DAC, I/O A4h = データ / A5h = 制御）を自前で流す。
; BIOS の PCMPLY は使わない: ROM のページを跨いで流す・STOP で止めない・切れ目で途切れさせないため。
; A4h を読むと約 15.7kHz で進む 2bit のカウンタ、A4h に書くとカウンタが 0 に戻る（openMSX の
; MSXTurboRPCM.cc で確認。DECISIONS #6）。カウンタが g_pcm_rate（1 か 2）になるのを待って 1 標本ずつ書く。
; 標本は符号なし 8bit（80h が中心）。割り込みは止めたまま。256 標本ごとにキーを見る。
; g_pcm_meter が 0 でなければ、256 標本ごとに音量の棒も描く（録音の再生。SCENARIO.md §7.3: 鳴っていることを目でも）。

	.module	pcm_asm

PCM_DATA  = 0xA4
PCM_CTRL  = 0xA5
PPI_B     = 0xA9
PPI_C     = 0xAA
BANK_DATAB = 0x7800
VDP_ADDR  = 0x99
VDP_IND   = 0x9B
METER_X   = 256		; 棒の左端（ドット）と幅 256、高さ。色は config.h の COL_GREEN と COL_DGRAY（下端の帯の地）
METER_H   = 6
METER_LIT = 0x99
METER_OFF = 0x22
WIN_B     = 0xA000
PAGE_HDR  = 16

	.globl	_pcm_run
	.globl	_g_pcm_page
	.globl	_g_pcm_len
	.globl	_g_pcm_ptr
	.globl	_g_pcm_rate
	.globl	_g_bank_dataB
	.globl	_g_test_keys
	.globl	_g_pcm_meter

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
	inc	a
	ld	(phase), a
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
	call	meter			; 256 標本ごと
	call	keys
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

;---------------------------------------------------------------------------
; 音量の棒。次の 16 標本の振れ幅の最大で長さを決め、灯る部分と消える部分を、呼ばれるたびに交互に 1 つずつ塗る。
; VDP の命令がまだ走っていたら何もしない（待つと、その間の標本が出ずに音が途切れる）。BC, DE, HL を保つ
meter:
	ld	a, (_g_pcm_meter)
	or	a, a
	ret	z
	push	bc
	push	de
	push	hl
	ld	a, #2			; S#2 の CE
	out	(VDP_ADDR), a
	ld	a, #0x8F
	out	(VDP_ADDR), a
	in	a, (VDP_ADDR)
	ld	c, a
	xor	a, a
	out	(VDP_ADDR), a
	ld	a, #0x8F
	out	(VDP_ADDR), a
	bit	0, c
	jr	nz, 9$
	ld	a, (phase)
	xor	a, #1
	ld	(phase), a
	jr	nz, 5$
	ld	bc, #0x1000		; B = 16 標本, C = いままでの最大
1$:	ld	a, (hl)
	sub	a, #0x80
	jr	nc, 2$
	neg
2$:	cp	a, c
	jr	c, 3$
	ld	c, a
3$:	inc	hl
	djnz	1$
	ld	a, c
	add	a, a
	jr	nc, 4$
	ld	a, #0xFE
4$:	and	a, #0xFE
	ld	(width), a
	jr	z, 9$
	ld	e, a
	ld	d, #0
	ld	hl, #METER_X
	ld	a, #METER_LIT
	call	hmmv
	jr	9$
5$:	ld	a, (width)		; 消える部分: 灯った部分の右から棒の右端まで
	ld	e, a
	ld	d, #0
	ld	hl, #METER_X
	add	hl, de
	ex	de, hl
	ld	hl, #(METER_X + 256)
	or	a, a
	sbc	hl, de
	ex	de, hl			; HL = 左端, DE = 幅
	ld	a, #METER_OFF
	call	hmmv
9$:	pop	hl
	pop	de
	pop	bc
	ret

; HMMV: HL = 左端, DE = 幅（ドット）, A = 色のバイト。上端 g_pcm_meter（ページ 0）、高さ METER_H
hmmv:
	ld	c, a
	ld	a, #36
	out	(VDP_ADDR), a
	ld	a, #0x91		; R#17 = 36（続けて書く）
	out	(VDP_ADDR), a
	ld	a, l
	out	(VDP_IND), a
	ld	a, h
	out	(VDP_IND), a
	ld	a, (_g_pcm_meter)
	out	(VDP_IND), a
	xor	a, a
	out	(VDP_IND), a
	ld	a, e
	out	(VDP_IND), a
	ld	a, d
	out	(VDP_IND), a
	ld	a, #METER_H
	out	(VDP_IND), a
	xor	a, a
	out	(VDP_IND), a
	ld	a, c
	out	(VDP_IND), a		; R#44 色
	xor	a, a
	out	(VDP_IND), a		; R#45
	ld	a, #0xC0
	out	(VDP_IND), a		; R#46 HMMV
	ret

	.area	_DATA
phase:	.ds	1
width:	.ds	1
old_ctrl:	.ds	1
armed:		.ds	1
