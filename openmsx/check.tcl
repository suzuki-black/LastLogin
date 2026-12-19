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
set ::NIGHT_LAST 12                                   ;# 最終夜（data/scn の夜の数）

proc say {msg} { puts $::log $msg ; flush $::log }
# cond は式の文字列（呼んだ側で評価する）。msg は呼んだ側で置き換え済み
proc ok {cond msg} {
    if {[uplevel 1 [list expr $cond]]} { say "OK   $msg" } else { say "NG   $msg" ; incr ::fail }
}
proc meas {i} { rd16 [expr {$::A_MEAS + 2*$i}] }
source [file join [file dirname $::env(MAP)] save_offsets.tcl]
source [file join [file dirname $::env(MAP)] guest_rows.tcl]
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
    step 0.4 key 8 0x20                                   ;# 上 2 回で 1 番目から最後の「PCM ALL」へ（輪になっている）
    step 0.4 key 8 0x20
    step 45  eval {debug write memory [expr {$::A_MEAS + 6}] 0 ; debug write memory [expr {$::A_MEAS + 7}] 0 ; key 8 0x01}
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
    step 1.5 eval {shot name ; key 8 0x01}                ;# 決定 → 第 1 夜の扉（絵を写すのに約 0.45 秒。DECISIONS #77）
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

# ---- 夜を自動で最後まで遊ぶ: 発言の候補があれば 1 番、無ければリロード。「そろそろ寝ないと…」では切断 ----
proc rd_save {key} { debug read memory [expr {$::A_SAVE + $::O($key)}] }
proc night1_start {} { play_night 1 night1_done }
proc play_night {n then} {
    set ::night_n $n ; set ::night_then $then
    set ::reloads 0 ; set ::waits 0 ; set ::polls 0
    set ::t1 [machine_info time]
    set throttle off
    night_loop
}
proc night_loop {} {
    incr ::polls
    if {[rd_save night] == $::night_n + 1} { set throttle on ; after time 2.0 $::night_then ; return }
    if {$::polls > 4000} { set throttle on ; say "NG   第 $::night_n 夜が終わらない" ; incr ::fail ; shot stuck ; finish ; return }
    set st [debug read memory $::A_UIS]
    if {$st == 1} {
        set ::waits 0
        set cur [rd16 [sym _g_screen_cur]]
        if {$cur == [sym _scr_desk] || $cur == [sym _scr_browser]} { digit 1 ; after time 0.3 night_loop ; return }
        if {$cur != [sym _scr_chat]} { key 7 0x04 ; after time 0.3 night_loop ; return }
        if {[debug read memory [sym _g_chat_can_say]]} { digit 1 } else { digit 2 ; incr ::reloads }
    } elseif {$st == 2} {
        incr ::waits
        set clock [rd16 [expr {$::A_SAVE + $::O(clock)}]]
        set vend [rd16 [expr {[sym _g_vm] + $::O(vm_end)}]]
        if {$::waits == 2} { digit [expr {$clock >= $vend ? 2 : 1}] }
        if {$::waits > 6} { key 8 0x01 ; set ::waits 0 }
    }
    after time 0.3 night_loop
}
proc count_bits {off n} {
    set c 0
    for {set i 0} {$i < $n} {incr i} {
        set b [debug read memory [expr {$::A_SAVE + $off + $i}]]
        for {set k 0} {$k < 8} {incr k} { if {$b & (1 << $k)} { incr c } }
    }
    return $c
}
proc night1_done {} {
    set chosen 0
    for {set i 0} {$i < 8} {incr i} {
        set b [debug read memory [expr {$::A_SAVE + $::O(chosen) + $i}]]
        if {$b & 15} { incr chosen }
        if {$b >> 4} { incr chosen }
    }
    say [format "     第 1 夜: リロード %d 回・エミュレータで %.0f 秒" $::reloads [expr {[machine_info time] - $::t1}]]
    ok {$chosen == 6} "第 1 夜の発言の候補 6 回すべてに答えた（$chosen）"
    ok {[count_bits $::O(clues) 16] == 7} "第 1 夜の手がかり 7 つ（[count_bits $::O(clues) 16]）"
    ok {[save_count] == $::cnt0 + 1} "切断で保存して第 2 夜へ（save_count [save_count]）"
    wait_screen _scr_night night1_after
}
# 画面が name に切り替わり、入力を待つようになったら then を呼ぶ
proc wait_screen {name then {n 150}} {
    if {[rd16 [sym _g_screen_cur]] == [sym $name] && [debug read memory $::A_UIS] == 1} { after time 0.5 $then ; return }
    if {$n <= 0} { say "NG   画面 $name にならない" ; incr ::fail ; shot wait_$name ; finish ; return }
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
    shot title_cont
    key 8 0x01                                            ;# つづきから（読めていればカーソルはここ）
    wait_screen _scr_night {ok {[debug read memory [sym _g_vm]] == 2} "つづきから第 2 夜へ" ; enter_night 2 night2_done}
}

# 夜の扉 → ダイヤラ（接続して飛ばす）→ デスクトップ → チャット → 最後まで
proc enter_night {n then} {
    set ::en_n $n ; set ::en_then $then
    key 8 0x01
    wait_screen _scr_dialer en_dial
}
proc en_dial {} { key 8 0x01 ; after time 0.6 {key 8 0x01} ; wait_connected en_connected }
# ダイヤラが「接続しました」（g_step = 3）になるまで待つ
proc wait_connected {then {n 150}} {
    if {[debug read memory $::A_STEP] == 3 && [debug read memory $::A_UIS] == 1} { after time 0.5 $then ; return }
    if {$n <= 0} { say "NG   接続しない" ; incr ::fail ; shot wait_dial ; finish ; return }
    after time 0.2 [list wait_connected $then [expr {$n - 1}]]
}
proc en_connected {} { key 8 0x01 ; wait_screen _scr_desk en_desk }
proc en_desk {} { digit 1 ; wait_screen _scr_browser {digit 1 ; wait_screen _scr_chat {play_night $::en_n $::en_then}} }
proc night2_done {} { say "     第 2 夜: リロード $::reloads 回" ; wait_screen _scr_night {enter_night 3 night3_done} }
proc night3_done {} { say "     第 3 夜: リロード $::reloads 回" ; wait_screen _scr_night night4_start }

# ---- 第 4 夜: 全員のページと掲示板を読み、メモ帳に写し、過去ログと人物メモを見る（Phase 2 の受け入れ） ----
proc night4_start {} {
    shot night4
    key 8 0x01
    wait_screen _scr_dialer {key 8 0x01 ; after time 0.6 {key 8 0x01} ; wait_connected {key 8 0x01 ; wait_screen _scr_desk n4_desk}}
}
proc n4_desk {} { shot n4_desk ; digit 2 ; wait_screen _scr_mail n4_mail }
proc n4_mail {} {
    set ::mails [debug read memory [expr {[sym _g_view] + 3}]]
    shot n4_mail ; key 8 0x01 ; wait_screen _scr_view n4_mail_open
}
proc n4_mail_open {} { shot n4_mail_open ; digit 1 ; after time 1.5 {shot n4_mail_hdr ; key 7 0x04 ; wait_screen _scr_mail {key 7 0x04 ; wait_screen _scr_desk n4_bbs}} }
# ブラウザ → 部屋の掲示板
proc n4_bbs {} { digit 1 ; wait_screen _scr_browser {shot n4_browser ; digit 2 ; wait_screen _scr_view n4_room} }
proc n4_room {} {
    ok {[rd16 [expr {[sym _g_view] + 12}]] > 0} "第 4 夜: 部屋の掲示板を読める"
    shot n4_room
    key 7 0x04
    wait_screen _scr_browser n4_web
}
proc n4_web {} { digit 4 ; wait_screen _scr_web n4_web_list }
proc n4_web_list {} {
    set ::sites [debug read memory [expr {[sym _g_view] + 3}]]
    set ::site_order {}                                    ;# ブックマークの並び（人物の番号の順。ui/lists.c の web_init）
    for {set k 1} {$k <= 8} {incr k} { if {[rd_save sites] & (1 << ($k - 1))} { lappend ::site_order $k } }
    shot n4_web ; set ::site_i 0 ; n4_site
}
proc n4_site {} {
    if {$::site_i >= $::sites} { n4_web_done ; return }
    for {set k 0} {$k < $::site_i} {incr k} { after time [expr {$k * 0.25}] {key 8 0x40} }
    after time [expr {$::site_i * 0.25 + 0.4}] {key 8 0x01}
    after time [expr {$::site_i * 0.25 + 0.6}] {wait_screen _scr_view n4_site_open}
}
proc n4_site_open {} {
    if {[rd16 [expr {[sym _g_view] + 12}]] > 3} { incr ::sites_ok }
    shot n4_site$::site_i
    after time 1.0 {shot n4_site${::site_i}_b ; n4_guest}
}
# そのページのゲストブックへのリンク（build/guest_rows.tcl: ビルドが出した行の番号）へ行ってたどり、
# 閉じたら元のページへ戻ることを確かめる
proc guest_row {site} {
    set best -1 ; set row -1
    foreach key [array names ::GUEST_ROW "$site,*"] {
        set from [lindex [split $key ,] 1]
        if {$from <= 4 && $from > $best} { set best $from ; set row $::GUEST_ROW($key) }
    }
    return $row
}
proc n4_guest {} {
    set ::site_doc [debug read memory [expr {[sym _g_view] + 1}]]
    set row [guest_row [lindex $::site_order $::site_i]]
    if {$row < 0} { n4_next_site ; return }
    # キーを続けて押すと、送りの描画の間に押して離したキーを取りこぼす。カーソルの位置を直接書いて描き直させる
    set v [sym _g_view]
    set top [expr {$row > 10 ? $row - 10 : 0}]
    debug write memory [expr {$v + 8}] [expr {$top & 255}]
    debug write memory [expr {$v + 9}] 0
    debug write memory [expr {$v + 10}] [expr {$row & 255}]
    debug write memory [expr {$v + 11}] 0
    debug write memory [sym _g_dirty] 1
    after time 1.0 {wait_screen _scr_view {key 8 0x01 ; after time 3.0 n4_guest_open}}
}
proc n4_guest_open {} {
    if {[debug read memory [sym _g_view]] != 1} { n4_next_site ; return }
    incr ::guests_ok
    shot n4_guest$::site_i
    key 7 0x04                                            ;# 閉じるとページへ戻る
    after time 3.0 {
        if {[debug read memory [sym _g_view]] == 0 && [debug read memory [expr {[sym _g_view] + 1}]] == $::site_doc} { incr ::guest_back }
        n4_next_site
    }
}
proc n4_next_site {} { incr ::site_i ; key 7 0x04 ; wait_screen _scr_web n4_site }
proc n4_web_done {} {
    ok {$::sites_ok == $::sites && $::sites == 7} "第 4 夜: 全員のホームページを読める（$::sites_ok / $::sites）"
    say "     ゲストブック: サイトのリンクから $::guests_ok 件、閉じて元のページへ $::guest_back 件"
    key 8 0x01                                            ;# 最後に開いたサイトをもう一度開き、文の行をメモ帳へ
    wait_screen _scr_view n4_copy
}
proc n4_copy {} {
    after time 0.2 {key 8 0x40}
    after time 0.5 {key 8 0x40}
    after time 0.8 {key 8 0x40}
    after time 1.3 {key 8 0x01}                           ;# 文の行なら「メモ帳に写す」
    after time 2.0 {digit 1}                              ;# はい（リンクなら箱が出ず、何も起きない）
    after time 2.8 {key 8 0x01}                           ;# 「写しました」を閉じる
    after time 3.5 {key 7 0x04 ; wait_screen _scr_web {key 7 0x04 ; wait_screen _scr_browser n4_log}}
}
proc n4_log {} { digit 3 ; wait_screen _scr_pastlog {shot n4_logs ; key 8 0x01 ; wait_screen _scr_view n4_log_open} }
proc n4_log_open {} {
    shot n4_log
    after time 0.2 {key 8 0x40}
    after time 0.6 {key 8 0x01}                           ;# 2 行目をメモ帳へ
    after time 1.3 {digit 1}
    after time 2.1 {key 8 0x01}
    after time 2.8 {key 7 0x04 ; wait_screen _scr_pastlog {key 7 0x04 ; wait_screen _scr_browser {key 7 0x04 ; wait_screen _scr_desk n4_memo}}}
}
proc n4_memo {} { digit 3 ; wait_screen _scr_memo {shot n4_memo ; ok {[memo_count] >= 1} "メモ帳に出典つきで残る（[memo_count] 件）" ; key 7 0x04 ; wait_screen _scr_desk n4_people} }
proc n4_people {} {
    digit 4
    wait_screen _scr_people {key 8 0x01 ; after time 1.0 {shot n4_people ; ok {$::guests_ok == 6 && $::guest_back == $::guests_ok} "ゲストブックは各人のサイトから入り、閉じると元のページへ（$::guests_ok 件）" ; n4_rest}}
}

# ---- 第 4 夜を最後まで遊び、第 5 夜に依頼をする（Phase 3） ----
proc n4_rest {} { key 7 0x04 ; wait_screen _scr_desk {digit 1 ; wait_screen _scr_browser {digit 1 ; wait_screen _scr_chat {play_night 4 n5_start}}} }
proc n5_start {} { wait_screen _scr_night {enter_chat 5 n5_chat} }
# 夜の扉 → 接続 → デスクトップ → ブラウザ → チャットに入ったら then
proc enter_chat {n then} {
    key 8 0x01
    wait_screen _scr_dialer [list en_chat_dial $then]
}
proc en_chat_dial {then} { key 8 0x01 ; after time 0.6 {key 8 0x01} ; wait_connected [list en_chat_conn $then] }
proc en_chat_conn {then} { key 8 0x01 ; wait_screen _scr_desk [list en_chat_desk $then] }
proc en_chat_desk {then} { digit 1 ; wait_screen _scr_browser [list digit 1] ; after time 2.0 [list wait_screen _scr_chat $then] }
proc pending_count {} {
    set n 0
    for {set i 0} {$i < 8} {incr i} { if {[debug read memory [expr {$::A_SAVE + $::O(req) + $i * 6}]]} { incr n } }
    return $n
}
proc reports_got {} {
    set n 0
    for {set i 0} {$i < 136} {incr i} { if {[debug read memory [expr {$::A_SAVE + $::O(rpt_night) + $i}]]} { incr n } }
    return $n
}
# チャットで頼む: 5 = 頼む → 1 人目 → 1 つ目の依頼
proc n5_chat {} {
    shot n5_chat
    set ::rep0 [reports_got]
    digit 5
    after time 1.5 {shot n5_ask_who ; digit 1}
    after time 3.0 {shot n5_ask_what ; digit 1}
    after time 9.0 {
        shot n5_asked
        set ::pend_chat [expr {[pending_count] + [reports_got] - $::rep0}]
        ok {$::pend_chat >= 1} "第 5 夜: チャットで頼んだ（待っている報告 [pending_count]、届いた報告 [expr {[reports_got] - $::rep0}]）"
        key 7 0x04
        wait_screen _scr_browser {key 7 0x04 ; wait_screen _scr_desk n5_mail}
    }
}
# メールで頼む: HatoBin → 1 = 新規作成 → 1 人目 → 1 つ目の依頼 →「送信しました」
proc n5_mail {} {
    digit 2
    wait_screen _scr_mail {
        set ::pend0 [pending_count]
        digit 1
        after time 1.5 {digit 1}
        after time 3.0 {shot n5_mail_what ; digit 1}
        after time 4.5 {shot n5_mail_sent ; key 8 0x01}
        after time 5.5 {
            ok {[pending_count] > $::pend0} "第 5 夜: メールで頼んだ（待っている報告 [pending_count]）"
            key 7 0x04
            wait_screen _scr_desk {digit 1 ; wait_screen _scr_browser {digit 1 ; wait_screen _scr_chat {play_night 5 n6_start}}}
        }
    }
}
proc n6_start {} {
    wait_screen _scr_night {
        shot night6
        enter_chat 6 n6_chat
    }
}
proc n6_chat {} {
    ok {[reports_got] > $::rep0} "第 6 夜: 頼んだことの報告のメールが届いた（[expr {[reports_got] - $::rep0}] 通）"
    key 7 0x04
    wait_screen _scr_browser {key 7 0x04 ; wait_screen _scr_desk {digit 2 ; wait_screen _scr_mail {shot n6_mail ; key 8 0x01 ; wait_screen _scr_view {shot n6_report ; n6_to_last}}}}
}
# ---- 最終夜（Phase 4）: 第 6 夜で切断して保存し、夜の扉で夜を最終夜に書き換えて入る。推理を提出し、結末からタイトルへ ----
proc n6_to_last {} {
    key 7 0x04
    wait_screen _scr_mail {key 7 0x04 ; wait_screen _scr_desk n6_skip}
}
# 夜の番号を最終夜の 1 つ前にしてから切断する（切断が 1 つ進めて保存し、夜の扉が最終夜を始める）
proc n6_skip {} {
    debug write memory [expr {$::A_SAVE + $::O(night)}] [expr {$::NIGHT_LAST - 1}]
    digit 0 ; after time 1.5 {digit 1} ; wait_screen _scr_night n12_enter 400
}
proc n12_enter {} {
    ok {[debug read memory [expr {$::A_SAVE + $::O(night)}]] == $::NIGHT_LAST} "最終夜へ飛んだ（night [debug read memory [expr {$::A_SAVE + $::O(night)}]]）"
    enter_chat $::NIGHT_LAST n12_chat
}
# 「伝える」が出るまでリロード
proc n12_chat {{n 60}} {
    if {[debug read memory [expr {$::A_SAVE + $::O(opened)}]] & 1} { shot n12_chat ; digit 5 ; wait_screen _scr_verdict n12_verdict ; return }
    if {$n <= 0} { say "NG   最終夜: 推理の提出が開かない" ; incr ::fail ; shot n12_noverdict ; finish ; return }
    if {[debug read memory $::A_UIS] == 1} { digit 2 }
    after time 1.0 [list n12_chat [expr {$n - 1}]]
}
# 答えを ← → で選び、証拠の欄からメモ帳へ行って 1 件選び、「この推理を伝える」→「はい」
proc n12_verdict {} {
    set ::steps {}
    step 1.0 key 8 0x80                                  ;# (1) →（画面が出るのを待ってから）
    step 0.4 key 8 0x40
    step 0.4 key 8 0x80                                  ;# (2) →
    step 0.4 key 8 0x40
    step 0.4 key 8 0x80                                  ;# (3) →
    step 0.4 key 8 0x40
    step 0.4 key 8 0x80                                  ;# (4) →
    step 0.4 key 8 0x40
    step 1.5 key 8 0x01                                  ;# (5) 証拠 1 → メモ帳
    step 1.5 eval {ok {[rd16 [sym _g_screen_cur]] == [sym _scr_memo]} "最終夜: 証拠の欄からメモ帳を開ける" ; shot n12_memo ; key 8 0x01}
    step 1.5 eval {ok {[rd16 [sym _g_screen_cur]] == [sym _scr_verdict] && [debug read memory [sym _g_vev]]} "最終夜: メモを証拠に添えた" ; shot n12_verdict}
    step 0.4 key 8 0x40
    step 0.4 key 8 0x40
    step 0.4 key 8 0x40
    step 0.4 key 8 0x40                                  ;# 「この推理を伝える」
    step 1.0 key 8 0x01
    step 1.0 eval {shot n12_sure ; digit 1}
    step 2.0 n12_ending
    run_steps
}
proc n12_ending {{pages 0}} {
    set cur [rd16 [sym _g_screen_cur]]
    if {$pages == 0} { set ::cnt_end [save_count] }
    if {$cur == [sym _scr_title]} {
        set e [debug read memory [sym _g_ending]]
        ok {$pages >= 3} "最終夜: 結末（$e 番）からスタッフロールを経てタイトルへ（$pages 回 SPACE）"
        ok {([rd_save endings_seen] >> $e) & 1 && [save_count] > $::cnt_end && [rd_save night] == $::NIGHT_LAST} \
            "見た結末を記録して保存した（印 [rd_save endings_seen]、保存の回数 $::cnt_end → [save_count]、夜 [rd_save night]）"
        shot n12_title
        set ::steps {}
        step 1.0 key 8 0x40                                  ;# つづきから → 音の説明 → 音のテスト
        step 0.4 key 8 0x40
        step 0.6 key 8 0x01
        step 1.5 eval {ok {[rd16 [sym _g_screen_cur]] == [sym _scr_juke]} "クリア後: タイトルから音のテストを開ける" ; shot juke ; key 8 0x01}
        step 2.0 eval {shot juke_play ; key 7 0x04}
        step 1.5 finish
        run_steps
        return
    }
    if {$cur != [sym _scr_ending]} { say "NG   最終夜: 結末の画面にならない" ; incr ::fail ; shot n12_noend ; finish ; return }
    if {$pages > 60} { say "NG   最終夜: 結末が終わらない" ; incr ::fail ; finish ; return }
    if {$pages < 8} { shot n12_end$pages }
    key 8 0x01
    after time 2.0 [list n12_ending [expr {$pages + 1}]]
}
proc memo_count {} {
    set n 0
    for {set i 0} {$i < 48} {incr i} { if {[debug read memory [expr {$::A_SAVE + $::O(memo) + $i * 4}]]} { incr n } }
    return $n
}
set ::sites_ok 0
set ::guests_ok 0
set ::guest_back 0

proc phase_nodisk {} {
    ok {[debug read memory $::A_STAT] == 3} "ディスク無しで起動（status [debug read memory $::A_STAT]）"
    step 0.5 shot title_nodisk
    step 1.0 key 8 0x01
    step 1.0 eval {ok {[debug read memory $::A_STEP] == 0} "ディスク無しでダイヤラへ進める" ; shot dialer_nodisk}
    step 0.5 finish
    run_steps
}

# ほかの検査（openmsx/nav.tcl）が手続きだけを使うときは、::LIB_ONLY を立ててから source する
if {![info exists ::LIB_ONLY]} {
if {[info exists ::env(NODISK)]} {
    after time 1.0 [list wait_ready phase_nodisk 80]
} else {
    after time 1.0 [list wait_ready phase1 80]
}
after time 2200 {say "NG   全体の時間切れ" ; incr ::fail ; finish}
}
