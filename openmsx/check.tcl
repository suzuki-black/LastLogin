# SPDX-License-Identifier: MIT
# check.tcl — Phase 0 のヘッドレス確認。起動 → タイトル → 診断（バンク・文字・音・保存）→ リセット → 読み直し
# → ダイヤラ（接続音を最後まで / SPACE で飛ばす）。出力は $OUT（テキスト）と $SHOTDIR/*.png。
# 最後の行が "RESULT PASS" なら合格。
# ★throttle は on のまま（off だと screenshot が古いフレームを返す）。
# ★after time は相対時間。proc 名か list で登録する（"..." は登録時に評価される）。
# ★static のシンボルはマップに出ない。読むのは ram.h の大域変数だけ。

set ::log [open $::env(OUT) w]
set ::fail 0

proc sym {name} {
    set f [open $::env(MAP) r]
    set txt [read $f]
    close $f
    if {[regexp "\\m(\[0-9A-F\]{8})\\s+$name\\M" $txt -> addr]} { return [expr 0x$addr] }
    error "symbol $name not found"
}
proc rd16 {a} { expr {[debug read memory $a] | ([debug read memory [expr {$a+1}]] << 8)} }
set ::A_MAGIC [sym _g_boot_magic]
set ::A_UIS   [sym _g_ui_state]
set ::A_STEP  [sym _g_step]
set ::A_MEAS  [sym _g_measure]
set ::A_STAT  [sym _g_save_status]
set ::A_SAVE  [sym _g_save]
set ::A_KEYS  [sym _g_test_keys]
set ::A_DIGIT [sym _g_test_digit]

proc say {msg} { puts $::log $msg ; flush $::log }
# cond は式の文字列（呼んだ側で評価する）。msg は呼んだ側で置き換え済み
proc ok {cond msg} {
    if {[uplevel 1 [list expr $cond]]} { say "OK   $msg" } else { say "NG   $msg" ; incr ::fail }
}
proc meas {i} { rd16 [expr {$::A_MEAS + 2*$i}] }
source [file join [file dirname $::env(MAP)] save_offsets.tcl]
proc save_count {} { rd16 [expr {$::A_SAVE + $::O(save_count)}] }
proc key {row mask} {
    keymatrixdown $row $mask
    after time 0.15 [list keymatrixup $row $mask]
}
proc digit {d} { debug write memory $::A_DIGIT [expr {$d + 1}] }
proc shot {name} { screenshot -raw [file join $::env(SHOTDIR) $name.png] }

# 手順を 1 つずつ。step <秒> <命令>: 命令を実行し、それから <秒> 待って次の手順へ（★待つのは「後」）
set ::steps {}
proc step {wait args} { lappend ::steps [list $wait $args] }
proc run_steps {} {
    if {[llength $::steps] == 0} return
    lassign [lindex $::steps 0] wait cmd
    set ::steps [lrange $::steps 1 end]
    eval $cmd
    after time $wait run_steps
}

proc finish {} {
    say [expr {$::fail ? "RESULT FAIL ($::fail)" : "RESULT PASS"}]
    close $::log
    exit
}

proc wait_ready {then n} {
    if {[rd16 $::A_MAGIC] == 0x4C4C && [debug read memory 0xFEDA] == 0xC9} { after time 1.5 $then ; return }
    if {$n <= 0} { say [format "NG   boot timeout pc=%04X" [reg pc]] ; incr ::fail ; shot timeout ; finish ; return }
    after time 0.5 [list wait_ready $then [expr {$n - 1}]]
}

# 接続音: g_step が 3 になるまでのエミュレータ時間を測る
proc dial_start {tag} { set ::t0 [machine_info time] ; set ::dtag $tag ; after time 0.2 dial_poll }
proc dial_poll {} {
    if {[debug read memory $::A_STEP] == 3} {
        set ::dial_t [expr {[machine_info time] - $::t0}]
        say [format "     %s: %.2f s" $::dtag $::dial_t]
        return
    }
    if {[machine_info time] - $::t0 > 20} { say "NG   $::dtag: 20 秒たっても接続しない" ; incr ::fail ; return }
    after time 0.05 dial_poll
}

proc phase1 {} {
    say [format "boot himem=%04X status=%d mode=%s" [rd16 0xFC4A] [debug read memory $::A_STAT] [get_screen_mode]]
    ok {[get_screen_mode] == 7} "SCREEN 7"
    step 0.5 shot title
    step 1.5 key 7 0x04                                   ;# ESC: 診断
    step 0.5 shot diag
    step 3.0 digit 1                                      ;# バンク
    step 0.5 eval {ok {[meas 2] == 0} "バンク: 全ページの見出し（NG [meas 2]）" ; shot bank}
    step 1.0 key 7 0x04
    step 3.0 digit 2                                      ;# 文字
    step 0.5 eval {say "     全画面 13 行の描画: [meas 0] フレーム" ; shot text}
    step 1.5 key 8 0x01                                   ;# 1 行の差し込み
    step 0.5 eval {ok {[meas 1] > 0 && [meas 1] <= 12} "1 行の差し込み [meas 1] フレーム（12 以内）" ; shot text_insert}
    step 1.0 key 7 0x04
    step 1.5 digit 5                                      ;# 音
    step 0.5 shot sound
    step 1.0 key 8 0x01                                   ;# 1 曲目（9 音）
    step 1.0 eval {set ::tick0 [rd16 [sym _g_bgm_ticks]]}
    step 2.0 eval {ok {[rd16 [sym _g_bgm_ticks]] > $::tick0} "OPLL: 曲が進む"}
    step 0.5 key 8 0x40
    step 3.0 key 8 0x01                                   ;# 2 曲目（6 音 + リズム）
    step 0.5 shot sound_rhythm
    step 0.4 key 8 0x80                                   ;# 右で +9、下 2 回で「PCM ALL」（13 番目）
    step 0.4 key 8 0x40
    step 0.4 key 8 0x40
    step 16  eval {debug write memory [expr {$::A_MEAS + 6}] 0 ; debug write memory [expr {$::A_MEAS + 7}] 0 ; key 8 0x01}
    step 0.5 eval {ok {[meas 3] == 2} "PCM: 全素材の後、窓 A000h の鏡写しと割り込みが戻る（[meas 3]）" ; shot sound_pcm}
    step 0.5 key 7 0x04
    step 1.5 digit 4                                      ;# 保存
    step 0.5 eval {set ::cnt0 [save_count]}
    step 4.0 key 8 0x01
    step 0.5 eval {ok {[save_count] == $::cnt0 + 1} "保存した（save_count [save_count]）" ; shot save}
    step 1.0 do_reset
    run_steps
}

proc do_reset {} {
    set ::cnt_saved [save_count]
    debug write memory $::A_MAGIC 0
    debug write memory [expr {$::A_MAGIC+1}] 0
    reset
    after time 1.0 [list wait_ready phase2 80]
}

proc phase2 {} {
    ok {[debug read memory $::A_STAT] == 0 && [save_count] == $::cnt_saved} "リセット後に読み直せた（status [debug read memory $::A_STAT], save_count [save_count]）"
    step 1.0 key 8 0x01                                   ;# はじめから → ダイヤラ
    step 1.0 shot dialer
    step 0.1 key 8 0x01                                   ;# 接続
    step 11  dial_start "接続音（飛ばさない）"
    step 0.5 eval {ok {[info exists ::dial_t] && $::dial_t > 8.5 && $::dial_t < 10.5} "接続音を最後まで（約 9 秒）" ; shot dialer_done}
    step 1.0 key 8 0x01                                   ;# 接続後: タイトルへ
    step 1.0 key 8 0x01                                   ;# はじめから
    step 0.1 eval {unset -nocomplain ::dial_t ; key 8 0x01}
    step 3.0 dial_start "接続音（3 秒で SPACE）"
    step 1.5 key 8 0x01
    step 0.5 eval {ok {[info exists ::dial_t] && $::dial_t > 2.5 && $::dial_t < 4} "SPACE で接続音を飛ばせる" ; shot dialer_skip}
    step 0.5 finish
    run_steps
}

proc phase_nodisk {} {
    ok {[debug read memory $::A_STAT] == 3} "ディスク無しで起動（status [debug read memory $::A_STAT]）"
    step 0.5 shot title_nodisk
    step 1.0 key 8 0x01
    step 1.0 eval {ok {[debug read memory $::A_STEP] == 0} "ディスク無しでダイヤラへ進める" ; shot dialer_nodisk}
    step 0.5 finish
    run_steps
}

if {[info exists ::env(NODISK)]} {
    after time 1.0 [list wait_ready phase_nodisk 80]
} else {
    after time 1.0 [list wait_ready phase1 80]
}
after time 150 {say "NG   全体の時間切れ" ; incr ::fail ; finish}
