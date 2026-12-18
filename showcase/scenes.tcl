# 場面と失敗の条件(TurboRShowcase 4 章)。ゲームの変数は読むだけで、書かない。
#
# 0xC003 はページ 2 に今出しているセグメント(src/res/main.c。1 = ゲーム、3 = タイトル・結果)。tools/test.tcl と同じ読み方。
# 石の配列は固定の番地(src/game/game.c の sx・sy・st など。src/game/phys.inc と同じ)。

set ::DIAM {0 2 3 4 5 6 8 10 12 14 16 18 20}   ;# 段階 → 直径(ブロック。tools/stones.py の DIAM)
set ::NSTAGE 12
set ::seg 0; set ::hold_st 0; set ::hold_x 0; set ::over 0; set ::danger 0
set ::drag 0; set ::top_st 0; set ::nst 0

proc on_read {} {
    set ::seg [rd8 0xC003]
    if {$::seg != 1} return
    set ::hold_st [rd8 [osym game hold_st]]
    set ::hold_x [rds16 [osym game hold_x]]
    set ::over [rd8 [osym game over]]
    set ::danger [rd8 [osym game danger]]
    binary scan [rdblk 0xD200 64] cu* st
    set ::ST $st
    set d 0; set top 0; set n 0
    foreach s $st { if {$s} { incr n; if {$s == $::NSTAGE} { incr d }; if {$s > $top} { set top $s } } }
    set ::drag $d; set ::top_st $top; set ::nst $n
    # ドラゴンどうしが合体して消えた(ドラゴンが 2 つ減った)。探す間に置き場所を試しているフレームは本当の流れではないので数えない
    # ドラゴンができた(ドラゴンが増えた)ときも覚える(台本 dragon1 はここで終える)
    #   drag_ok が -1 のときは、巻き戻した直後で比べる相手が無い
    if {$::P(mode) ne "try"} {
        if {$::P(drag_ok) >= 0} {
            if {$d < $::P(drag_ok) - 1 && !$::P(vanish)} { set ::P(vanish) 1; trs_log "DRAGONS VANISHED" }
            if {$d > $::P(drag_ok) && !$::P(made)} { set ::P(made) 1; trs_log "DRAGON MADE" }
        }
        set ::P(drag_ok) $d
        # いちばん大きい石の段階が上がった(チャプター表を作るため。録画・監査で動画の時刻が分かる)
        if {$top > $::P(top_max)} { set ::P(top_max) $top; trs_log "STAGE $top video=[trs_fmt_time [trs_video_time]] ([format %.2f [trs_video_time]])" }
    }
}

proc scene_now {} {
    switch -- $::seg {
        1 { return [expr {$::over ? "over" : "game"}] }
        3 { return title }
        default { return boot }
    }
}
proc scene_name {sc} {
    return [dict get {boot "MSX の起動" title "タイトル・結果" game "プレイ" over "ゲームオーバー"} $sc]
}

# 失敗: ゲームオーバー(探している間に置き場所を試しているときは、play.tcl が自分で見る)
proc trs_failed {} {
    if {$::seg == 1 && $::over && $::P(mode) ne "try"} { return "game over" }
    return ""
}

# 石の一覧 {段階 x y}(ブロック、中心)
proc stones {} {
    binary scan [rdblk 0xD000 128] s* sx
    binary scan [rdblk 0xD080 128] s* sy
    set out {}
    set i 0
    foreach s $::ST {
        if {$s} { lappend out [list $s [expr {[lindex $sx $i] / 256.0}] [expr {[lindex $sy $i] / 256.0}]] }
        incr i
    }
    return $out
}
# 動いている石があるか(今と前の位置の差。REST_TH と同じ 20)
proc moving {} {
    binary scan [rdblk 0xD000 512] s* a   ;# sx sy qx qy(各 64 個)
    set i 0
    foreach s $::ST {
        if {$s} {
            set v [expr {abs([lindex $a $i] - [lindex $a [expr {$i + 128}]]) + abs([lindex $a [expr {$i + 64}]] - [lindex $a [expr {$i + 192}]])}]
            if {$v >= 20} { return 1 }
        }
        incr i
    }
    return 0
}
