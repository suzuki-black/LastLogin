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
    step 1.5 key 8 0x01                                   ;# はじめから → ハンドル入力
    step 1.0 key 8 0x20                                   ;# 「決定」から上の字へ
    step 0.5 key 8 0x01                                   ;# 1 字入れる
    step 0.5 key 8 0x40                                   ;# 「決定」へ
    step 0.5 eval {shot name ; key 8 0x01}                ;# 決定 → 第 1 夜の扉
    step 1.5 eval {shot night1 ; key 8 0x01}              ;# ダイヤラへ
    step 1.5 shot dialer
    step 0.1 eval {unset -nocomplain ::dial_t ; key 8 0x01}
    step 3.0 dial_start "接続音（3 秒で SPACE）"
    step 1.5 key 8 0x01
    step 0.5 eval {ok {[info exists ::dial_t] && $::dial_t > 2.5 && $::dial_t < 4} "SPACE で接続音を飛ばせる" ; shot dialer_skip}
    step 1.5 key 8 0x01                                   ;# デスクトップへ
    step 0.5 eval {shot desktop ; set ::cnt0 [save_count] ; digit 1}   ;# 1: チャット
    step 3.0 shot chat_enter
    step 0.1 night1_start
    run_steps
}

# 第 1 夜を最後まで: 発言の候補があれば 1 番を選び、無ければリロード。「そろそろ寝ないと…」では切断（2 番）
proc rd_save {key} { debug read memory [expr {$::A_SAVE + $::O($key)}] }
proc night1_start {} {
    set ::says 0 ; set ::reloads 0 ; set ::waits 0 ; set ::polls 0
    set ::t1 [machine_info time]
    set throttle off
    night1_loop
}
proc night1_loop {} {
    incr ::polls
    if {[rd_save night] == 2} { set throttle on ; after time 2.0 night1_done ; return }
    if {$::polls > 4000} { set throttle on ; say "NG   第 1 夜が終わらない（clock [rd16 [expr {$::A_SAVE + $::O(clock)}]]）" ; incr ::fail ; shot night1_stuck ; finish ; return }
    set st [debug read memory $::A_UIS]
    set clock [rd16 [expr {$::A_SAVE + $::O(clock)}]]
    set vend [rd16 [expr {[sym _g_vm] + $::O(vm_end)}]]
    if {$st == 1} {
        set ::waits 0
        if {[debug read memory [sym _g_chat_can_say]]} { digit 1 ; incr ::says } else { digit 2 ; incr ::reloads }
        if {$::reloads == 20} { set throttle on ; after time 0.5 {shot night1_mid ; set throttle off} }
    } elseif {$st == 2} {
        incr ::waits
        if {$::waits == 2} { digit [expr {$clock >= $vend ? 2 : 1}] }
        if {$::waits > 6} { key 8 0x01 ; set ::waits 0 }
    }
    after time 0.3 night1_loop
}
proc night1_done {} {
    set clues 0
    for {set i 0} {$i < 16} {incr i} {
        set b [debug read memory [expr {$::A_SAVE + $::O(clues) + $i}]]
        for {set k 0} {$k < 8} {incr k} { if {$b & (1 << $k)} { incr clues } }
    }
    say [format "     第 1 夜: リロード %d 回・発言 %d 回・エミュレータで %.0f 秒" $::reloads $::says [expr {[machine_info time] - $::t1}]]
    set chosen 0
    for {set i 0} {$i < 8} {incr i} {
        set b [debug read memory [expr {$::A_SAVE + $::O(chosen) + $i}]]
        if {$b & 15} { incr chosen }
        if {$b >> 4} { incr chosen }
    }
    ok {$chosen == 6} "第 1 夜の発言の候補 6 回すべてに答えた（$chosen）"
    ok {$clues == 7} "第 1 夜の手がかり 7 つ（$clues）"
    ok {[save_count] == $::cnt0 + 1} "切断で保存して第 2 夜へ（save_count [save_count]）"
    wait_screen _scr_night night1_after
}
# 画面が name に切り替わるまで待ってから then を呼ぶ
proc wait_screen {name then {n 100}} {
    if {[rd16 [sym _g_screen_cur]] == [sym $name] && [debug read memory $::A_UIS] == 1} { after time 0.5 $then ; return }
    if {$n <= 0} { say "NG   画面 $name にならない" ; incr ::fail ; finish ; return }
    after time 0.2 [list wait_screen $name $then [expr {$n - 1}]]
}
proc night1_after {} {
    shot night2
    key 8 0x01
    wait_screen _scr_dialer night2_dial
}
proc night2_dial {} {
    unset -nocomplain ::dial_t
    key 8 0x01
    dial_start "接続音（第 2 夜, 飛ばさない）"
    step 11  eval {}                                      ;# 鳴り終わるのを待つ
    step 0.5 eval {ok {[info exists ::dial_t] && $::dial_t > 8.5 && $::dial_t < 10.5} "接続音を最後まで（約 9 秒）" ; shot dialer_done}
    step 1.5 key 8 0x01                                   ;# デスクトップ
    step 1.5 digit 1                                      ;# チャット
    step 4.0 shot night2_chat
    step 1.0 do_reset2
    run_steps
}

# リセットして「つづきから」で第 2 夜の扉に入れるか（仕様 Phase 1 の受け入れ）
proc do_reset2 {} {
    debug write memory $::A_MAGIC 0
    debug write memory [expr {$::A_MAGIC+1}] 0
    reset
    after time 1.0 [list wait_ready phase3 80]
}
proc phase3 {} {
    ok {[debug read memory $::A_STAT] == 0 && [rd_save night] == 2} "リセット後、セーブは第 2 夜の始め（night [rd_save night]）"
    step 1.0 shot title_cont
    step 1.5 key 8 0x01                                   ;# つづきから（読めていればカーソルはここ）
    step 0.5 eval {ok {[debug read memory [sym _g_vm]] == 2} "つづきから第 2 夜へ" ; shot night2_cont}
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
after time 600 {say "NG   全体の時間切れ" ; incr ::fail ; finish}
