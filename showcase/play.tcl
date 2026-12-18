# 遊び方の判断(TurboRShowcase 4 章)。人が遊ぶのと同じく、左右のキーで石を動かし、スペースで落とす。
#
# 置き場所の選び方(探す search のときだけ): 石を持ったら、置き場所の候補を 1 つずつ本当に試す。
#   候補の所まで動かして落とし、石が落ち着くまで進めて盤面を点数にし、石を持った時刻まで reverse goto で戻る。
#   全部試したら、いちばん点の高い所へもう一度動かして落とす(同じ入力なので同じに進む)。
#   どこに置いてもゲームオーバーに向かうときは、前の石の判断まで戻って 2 番目の候補にする。
# 録画(record)と監査(audit)では、この判断は動かない(リプレイがキーを出す)。

array set ::P {top_max 0 drag_ok 0 vanish 0 made 0 mode idle i 0 sp 0 cands {} vals {} t0 0 f 0 target 0 hist {} back 0 ok 0}
set ::P(w_seed) 0

proc p_log {s} { trs_log "PLAY $s" }

# 持っている物の半径(ブロック)。13 = 金槌、14 = るつぼ は幅 6
proc held_r {s} { return [expr {$s >= 13 ? 3.0 : [lindex $::DIAM $s] / 2.0}] }

# 置き場所の候補(石の中心 x、0.5 ブロック単位)
proc make_cands {s} {
    set r [held_r $s]
    set lo [expr {2 + $r}]; set hi [expr {42 - $r}]
    set out {}
    set n [expr {int(($hi - $lo) / 2.5)}]
    if {$n < 1} { set n 1 }
    for {set k 0} {$k <= $n} {incr k} {
        lappend out [expr {round(($lo + ($hi - $lo) * $k / double($n)) * 2) / 2.0}]
    }
    return [lsort -real -unique $out]
}

# 盤面の点数
#   - 大きい石ほど重い(2 つで 1 つ上になると必ず増える)。石の数は少ないほどよい(多いほど強く嫌う)
#   - 同じ段階(と 1 つ違い)が触れ合っていればよい(次に合体しやすい)
#   - 小さい石が大きい石の下に埋まっていると悪い(もう合体できない。上の石が大きいほど悪い)
#   - 同じ段階の大きい石どうしは、触れていなくても近いほどよい
#   - 大きい石(7 段階目から)は左の壁へ寄せる。いちばん大きい石は左の壁に付ける(大きい順に並べて、連鎖させやすくする)
#   - 1 つ違いの石が触れ合っているのもよい(連鎖の並び)
#   - 低く積むほどよい。デッドラインに近い・越えているのはとても悪い
proc board_value {} {
    set ss [stones]
    set v 0.0; set top 47.0
    foreach a $ss {
        lassign $a s x y
        set r [expr {[lindex $::DIAM $s] / 2.0}]
        set v [expr {$v + pow(2, $s) * $s - $::W(count)}]
        if {$s >= 7} { set v [expr {$v - pow(2, $s) * $::W(left) * ($x - 2 - $r) / 40.0}] }
        set t [expr {$y - $r}]
        if {$t < $top} { set top $t }
    }
    # いちばん大きい石(7 段階目から)は左の壁に付ける
    set big {}
    foreach a $ss { if {![llength $big] || [lindex $a 0] > [lindex $big 0]} { set big $a } }
    if {[llength $big] && [lindex $big 0] >= 7} {
        lassign $big s x y
        set g [expr {$x - [lindex $::DIAM $s] / 2.0 - 2}]
        set v [expr {$v - pow(2, $s) * $::W(corner) * $g / 10.0}]
    }
    set n [llength $ss]
    for {set i 0} {$i < $n} {incr i} {
        lassign [lindex $ss $i] s1 x1 y1
        set r1 [expr {[lindex $::DIAM $s1] / 2.0}]
        for {set j [expr {$i + 1}]} {$j < $n} {incr j} {
            lassign [lindex $ss $j] s2 x2 y2
            set r2 [expr {[lindex $::DIAM $s2] / 2.0}]
            set gap [expr {hypot($x1 - $x2, $y1 - $y2) - $r1 - $r2}]
            if {$gap < 1.5} {
                if {$s1 == $s2} { set v [expr {$v + pow(2, $s1) * 3}] } \
                elseif {abs($s1 - $s2) == 1} { set v [expr {$v + pow(2, min($s1, $s2)) * $::W(chain)}] }
            }
            # 同じ段階の大きい石(6 段階目から)どうしは、触れていなくても近いほどよい(間に挟まった石が退けば合体する)
            if {$s1 == $s2 && $s1 >= 6 && $gap >= 1.5 && $gap < 12} {
                set v [expr {$v + pow(2, $s1) * $::W(near) * (1 - $gap / 12.0)}]
            }
            # 埋まっている: 小さいほうが下にあり、横に重なっている。上の石が大きいほど悪い(大きい石が床や相手に届かない)
            if {abs($x1 - $x2) < ($r1 + $r2) * 0.7} {
                if {$s1 < $s2 - 1 && $y1 > $y2} { set v [expr {$v - pow(2, $s1) * $::W(bury) - ($s2 >= 8 ? pow(2, $s2) * $::W(bury2) : 0)}] }
                if {$s2 < $s1 - 1 && $y2 > $y1} { set v [expr {$v - pow(2, $s2) * $::W(bury) - ($s1 >= 8 ? pow(2, $s1) * $::W(bury2) : 0)}] }
            }
        }
    }
    set v [expr {$v - $::W(crowd) * $n * $n}]
    set v [expr {$v - $::W(height) * (47 - $top)}]
    if {$top < 16} { set v [expr {$v - 3000 * (16 - $top)}] }
    if {$::danger} { set v [expr {$v - 100000}] }
    if {$::W(noise)} { set v [expr {$v + ([p_rnd] - 0.5) * $::W(noise)}] }
    return $v
}
array set ::W {count 100 left 1 bury 6 height 20 crowd 4 corner 1 chain 4 noise 0 near 1 bury2 0.1}
# 調べもの: --set w_count=80 などで重みを変える
# 揺らぎの乱数(--set seed=N で筋を変える。共通部の trs_rnd は trs_start が種を戻すので使わない)
set ::P(seed) [expr {[info exists ::ARG(seed)] ? $::ARG(seed) : 1}]
proc p_rnd {} { set ::P(seed) [expr {($::P(seed) * 1103515245 + 12345) & 0x7FFFFFFF}]; return [expr {($::P(seed) >> 8) / double(0x7FFFFF)}] }
foreach k [array names ::W] { if {[info exists ::ARG(w_$k)]} { set ::W($k) $::ARG(w_$k) } }
proc score {} { binary scan [rdblk [sym g_score] 4] iu v; return $v }
# ゲームに入ると、まず曲を選ぶ画面が出る(g_frames が 0 のまま)。少し見せてから SPACE で始める
proc frames {} { binary scan [rdblk [sym g_frames] 2] su v; return $v }
proc pass_select {} {
    trs_hold_for 1.5
    trs_press SPACE
    trs_wait_until {[frames] > 0} 10
}

# 目標の x へ動かし、着いたらスペースで落とす。落としたら 1 を返す
proc steer {keysVar} {
    upvar $keysVar keys
    if {!$::hold_st} { return 0 }
    set d [expr {$::P(target) - $::hold_x / 256.0}]
    set dir [expr {$d > 0 ? "RIGHT" : "LEFT"}]
    if {abs($d) <= 0.3} {
        if {!$::P(sp)} { lappend keys SPACE; set ::P(sp) 1 } else { set ::P(sp) 0 }
    } elseif {abs($d) >= 1.6} {
        lappend keys $dir; set ::P(sp) 0
    } else {
        incr ::P(f)
        if {$::P(f) & 1} { lappend keys $dir }
        set ::P(sp) 0
    }
    return 0
}

# 盤面を 1 行に(調べもの): 段階:x:y …
proc board_dump {} {
    set out {}
    foreach a [stones] { lassign $a s x y; lappend out [format "%d:%.1f:%.1f" $s $x $y] }
    return [join $out " "]
}

proc goto_t0 {t} {
    reverse goto $t
    reverse truncatereplay
    set ::TRS(resync) 1
    set ::P(sp) 0
    set ::P(drag_ok) -1  ;# 戻した先のドラゴンの数から数え直す(戻したことを「消えた」「できた」と見ない)
}

proc on_frame {} {
    set keys {}
    if {$::seg != 1} { return $keys }
    if {$::over && $::P(mode) ne "try"} { return $keys }
    switch -- $::P(mode) {
        idle {
            if {!$::hold_st || $::P(vanish)} { return $keys }
            set ::P(t0) [machine_info time]
            set ::P(cands) [make_cands $::hold_st]
            set ::P(vals) {}
            set ::P(i) 0
            set ::P(target) [lindex $::P(cands) 0]
            set ::P(mode) try; set ::P(dropped) 0; set ::P(f) 0
            set ::P(held) $::hold_st
            set ::P(drag0) $::drag
        }
        try {
            if {!$::P(dropped) && !$::over} {
                if {$::hold_st} { steer keys; return $keys }
                set ::P(dropped) 1; set ::P(f) 0; set ::P(dv) 0
            }
            incr ::P(f)
            if {$::drag < $::P(drag0) - 1} { set ::P(dv) 1 }
            set hm [rd8 [sym g_hm_on]]
            if {!$::over && !$::P(dv) && ($::P(f) < 30 || ($::P(f) < 120 && ($hm || [moving])))} { return $keys }
            set v [expr {$::over ? -1e9 : ($::P(dv) ? 1e9 : [board_value])}]
            lappend ::P(vals) $v
            incr ::P(i)
            goto_t0 $::P(t0)
            if {$::P(i) < [llength $::P(cands)]} {
                set ::P(target) [lindex $::P(cands) $::P(i)]; set ::P(dropped) 0; set ::P(f) 0
                return {}
            }
            # 全部試した: 点の高い順に並べ、いちばん上にする
            set order {}
            foreach c $::P(cands) v $::P(vals) { lappend order [list $c $v] }
            set order [lsort -real -decreasing -index 1 $order]
            set best [lindex $order 0]
            if {[lindex $best 1] < -50000 && [llength $::P(hist)]} {
                # どこもだめ: 前の判断まで戻って、次の候補にする。続けて行き詰まるほど深く戻る
                incr ::P(back)
                set depth [expr {min($::P(back), [llength $::P(hist)])}]
                while {1} {
                    set h [lindex $::P(hist) end-[expr {$depth - 1}]]
                    set ::P(hist) [lrange $::P(hist) 0 end-$depth]
                    lassign $h t0 ord
                    set ord [lrange $ord 1 end]
                    if {[llength $ord] && [lindex $ord 0 1] > -50000} break
                    if {![llength $::P(hist)]} break
                    set depth 1
                }
                p_log "BOARD [board_dump]"
                p_log "DEAD END (best [format %.0f [lindex $best 1]]) back=$::P(back) to [format %.2f $t0], [llength $ord] left"
                if {[llength $ord]} {
                    goto_t0 $t0
                    lappend ::P(hist) [list $t0 $ord]
                    set ::P(target) [lindex $ord 0 0]; set ::P(mode) commit; set ::P(f) 0
                    return {}
                }
            }
            if {[lindex $best 1] > -50000} { incr ::P(ok); if {$::P(ok) > 20} { set ::P(back) 0; set ::P(ok) 0 } }
            lappend ::P(hist) [list $::P(t0) $order]
            if {[llength $::P(hist)] > 60} { set ::P(hist) [lrange $::P(hist) end-59 end] }
            set ::P(target) [lindex $best 0]; set ::P(mode) commit; set ::P(f) 0
            p_log [format "st=%d x=%.1f v=%.0f stones=%d top=%d dragons=%d score=%d" $::P(held) [lindex $best 0] [lindex $best 1] $::nst $::top_st $::drag [score]]
        }
        commit {
            if {$::hold_st} { steer keys; return $keys }
            set ::P(mode) idle
        }
    }
    return $keys
}

proc on_fail {t retry} {
    set ::P(mode) idle; set ::P(sp) 0; set ::P(hist) {}; set ::P(drag_ok) -1
    p_log "FAIL at [format %.2f $t] retry=$retry"
}
