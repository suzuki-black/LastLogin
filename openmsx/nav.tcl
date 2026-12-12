# SPDX-License-Identifier: MIT
# nav.tcl — ナビゲーションモードの検査（`make check-nav`。DECISIONS #66）。タイトルでコナミコマンドを打って隠しコンフィグを開き、
# ナビを入にして始め、あとは桃色のポインタ（g_nav_x / g_nav_y）だけを見てキーを押す「自動操縦」で最後まで遊ぶ。
# 真犯人逮捕（結末 0）で、シオンが助かった（F_HOSPITAL_CALLED）なら合格。ナビが指す所と押すキーの対応は下の pilot_body。
# 画面の並び（ポップアップの箱の位置・チャットのボタン・一覧の行）を変えたら、ここも直す。20 分ほどかかる
set ::LIB_ONLY 1
source [file join [file dirname [info script]] check.tcl]

# ---- ナビの自動操縦: 桃色のポインタだけを見てキーを押し、最終夜の結末まで遊ぶ ----
proc rd8 {name} { debug read memory [sym $name] }
proc scr {} { rd16 [sym _g_screen_cur] }
proc is {name} { expr {[scr] == [sym $name]} }
proc rowof {y} { expr {($y - 2) / 16} }          ;# ROW_Y(r) = r*16+2 の r（y は行の中の位置でもよい）
set ::acts 0
set ::last ""
set ::last_t 0
proc act {what} {
    incr ::acts
    set ::last_t [machine_info time]
    if {$what ne $::last || [string match "箱*" $what]} { say "  [format %5.1f [machine_info time]]s night [rd_save night] [format %02X [scr]] $what" ; set ::last $what }
}
proc konami {} {
    set seq {{8 0x20} {8 0x20} {8 0x40} {8 0x40} {8 0x10} {8 0x80} {8 0x10} {8 0x80} {2 0x80} {2 0x40}}
    set t 0.3
    foreach k $seq { after time $t [list key [lindex $k 0] [lindex $k 1]] ; set t [expr {$t + 0.3}] }
    after time [expr {$t + 1.0}] cfg
}
proc cfg {} {
    ok {[is _scr_config]} "タイトルでコナミコマンド → 隠しコンフィグ"
    shot cfg0
    key 8 0x40 ; after time 0.5 {key 8 0x01} ; after time 1.0 {
        shot cfg1
        ok {([rd_save settings] & 0x10) != 0} "隠しコンフィグでナビゲーションモードを入にした"
        key 7 0x04 ; after time 1.0 newgame
    }
}
proc newgame {} {
    set ::steps {}
    step 1.0 key 8 0x01
    step 1.0 key 8 0x20
    step 0.5 key 8 0x01
    step 0.5 key 8 0x40
    step 0.5 key 8 0x01
    step 1.0 eval {set throttle off ; pilot}
    run_steps
}
proc pilot {} {
    if {[catch pilot_body err]} { set throttle on ; say "NG エラー: $err" ; shot err ; finish }
}
set ::chat_b 0 ; set ::chat_t 0
set ::silent [expr {[info exists ::env(NAV_SILENT)]}]   ;# make check-lurk: 第 1 夜に何も言わずに抜ける
proc pilot_body {} {
    if {[is _scr_ending]} { set throttle on ; after time 2.0 done ; return }
    if {[machine_info time] > 3000} { set throttle on ; say "NG 時間切れ" ; shot stuck ; finish ; return }
    set st [debug read memory $::A_UIS]
    if {$::last_t && [machine_info time] - $::last_t > 120} { set throttle on ; say "NG 2 分押していない（止まった）" ; incr ::fail ; shot stall ; finish ; return }
    if {$st == 0} { after time 0.1 pilot ; return }
    if {![rd8 _g_nav_on]} {
        # ナビが何も指していない: 打っている途中などは待つ。夜の扉の前などは SPACE
        after time 0.2 pilot ; return
    }
    set x [expr {([rd8 _g_nav_x] - 6) * 2}] ; set y [expr {[rd8 _g_nav_y] - 6}]
    set r [rowof $y]
    set px [expr {[rd8 _g_ptr_tx] * 2}] ; set pr [rowof [rd8 _g_ptr_ty]]
    if {$x == 144 && $r >= 5 && $r <= 11} { act "箱の項目 [expr {$r - 4}]" ; digit [expr {$r - 4}] ; after time 0.6 pilot ; return }
    if {$x == 336 && $r == 5} { act "箱の OK" ; key 8 0x01 ; after time 0.6 pilot ; return }
    if {$x == 440 && $r == 12} { act "戻る（ESC）" ; key 7 0x04 ; after time 0.8 pilot ; return }
    if {[is _scr_night] || [is _scr_dialer]} { act "SPACE（扉・ダイヤラ）" ; key 8 0x01 ; after time 1.0 pilot ; return }
    if {[is _scr_desk]} {
        set i [expr {(($x - 68) / 96) * 3 + ($y - 22) / 56}]
        act "デスクトップのアイコン $i" ; digit [lindex {1 2 3 4 0} $i] ; after time 1.0 pilot ; return   ;# 4 = 回線を切る（キー 0）
    }
    if {[is _scr_browser]} { act "ブラウザの $r 行目" ; digit $r ; after time 1.0 pilot ; return }
    if {[is _scr_chat]} {
        set b [dict get {220 1 344 2 416 3 272 5} $x]
        # 「発言」「頼む」を押してから箱が開くまで、ナビはそのボタンを指したまま。そこで押し直すと、その数字が
        # 箱の項目として読まれる（「発言」の 1 が 1 番目の答えになっていた）。押し直すのはリロードだけ
        if {$b != 2 && $b == $::chat_b && [machine_info time] - $::chat_t < 2.0} { after time 0.1 pilot ; return }
        set ::chat_b $b ; set ::chat_t [machine_info time]
        if {$::silent && $b == 1 && [rd_save night] == 1} { set b 2 }   ;# 黙っている（第 1 夜は発言しない）
        if {$b == 2} { act "リロード" } else { act "チャットのボタン $b" }
        digit $b ; after time 0.4 pilot ; return
    }
    if {[is _scr_mail] && $x == 16} { act "メールの 1（新規）" ; digit 1 ; after time 0.8 pilot ; return }
    if {[is _scr_verdict]} {
        if {$pr < $r} { key 8 0x40 } elseif {$pr > $r} { key 8 0x20 } elseif {$r >= 6 && $r <= 8 || $r == 10} { act "推理の $r 行目で SPACE" ; key 8 0x01 } else { act "推理の $r 行目で →" ; key 8 0x80 }
        after time 0.6 pilot ; return
    }
    # 右端を指していたら、その向きへ送る（上の端なら ↑、ほかは ↓）
    if {$x == 480} { if {$r <= 2} { key 8 0x20 } else { key 8 0x40 } ; after time 0.3 pilot ; return }
    # 一覧（過去ログの夜・行、メモ帳）: 選んでいる行（普通のポインタ）をナビの行にそろえて SPACE
    if {$pr < $r} { key 8 0x40 } elseif {$pr > $r} { key 8 0x20 } else { act "[format %02X [scr]] の $r 行目で SPACE" ; key 8 0x01 }
    after time 0.4 pilot
}
proc done {} {
    shot ending
    set e [rd8 _g_ending]
    set f [debug read memory [expr {$::A_SAVE + $::O(flags) + 110 / 8}]]
    say "結末 $e（0 = 真犯人逮捕）・F_HOSPITAL_CALLED [expr {($f >> (110 % 8)) & 1}]・押した回数 $::acts・エミュレータで [format %.0f [machine_info time]] 秒"
    set c [expr {$::A_SAVE + $::O(counters)}]
    say "     推理の答え [debug read memory $c] [debug read memory [expr {$c+1}]] [debug read memory [expr {$c+2}]] [debug read memory [expr {$c+3}]]・託す [debug read memory [expr {$c+4}]]・ゆきうさぎの信頼 [debug read memory [expr {$::A_SAVE + $::O(trust) + 3}]]"
    if {$::silent} {
        ok {$e == 7 && [rd_save night] == 1} "第 1 夜に何も言わずに抜けたら、その夜で「ROM のまま」の結末になった（結末 $e・夜 [rd_save night]）"
    } else {
        ok {$e == 0 && (($f >> (110 % 8)) & 1)} "ナビに従って、真犯人逮捕＋シオンが助かる結末に着いた"
    }
    finish
}
after time 1.0 [list wait_ready konami 80]
after time 3600 {say "NG 全体の時間切れ" ; finish}
