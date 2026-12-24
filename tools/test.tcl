# test.tcl — 自動プレイで遊ばせて、画面と計測値を残す（make test から）
#   SSD_OUT=<出力先> SSD_NOI=build/game.noi SSD_RES=build/res.noi SSD_SEC=<秒> openmsx ... -script test.tcl
#   SSD_NODIE=1 ならゲームオーバーにしない、SSD_NOMERGE=1 なら合体させない（石を 64 個まで積む計測用）
#   SSD_EASY=1 なら難易度 EASY で遊ぶ
#   SSD_SKEW=<秒> だけ始めるのを遅らせる（乱数と積もり方が変わる。重さを何通りかで比べるとき）
# ★after time は相対時間。周期処理は [list proc args] で登録する。音量は触らない。
set out $::env(SSD_OUT)
set ::f [open $out/log.txt w]
proc log {m} { puts $::f $m; flush $::f }
foreach file [list $::env(SSD_RES) $::env(SSD_NOI)] {
  set fh [open $file r]
  foreach line [split [read $fh] "\n"] { if {[regexp {^DEF (\S+) 0x([0-9A-Fa-f]+)} $line -> n h]} { set ::s($n) 0x$h } }
  close $fh
}
proc m8 {n {o 0}} { debug read memory [expr {$::s($n)+$o}] }
proc m16 {n} { expr {[m8 $n]|([m8 $n 1]<<8)} }
proc m32 {n} { expr {[m16 $n]|([m8 $n 2]<<16)|([m8 $n 3]<<24)} }
proc ingame {} { expr {[debug read memory 0xC003] == 1} }
set nomerge [expr {[info exists ::env(SSD_NOMERGE)] ? $::env(SSD_NOMERGE) : 0}]
set nodie [expr {[info exists ::env(SSD_NODIE)] ? $::env(SSD_NODIE) : 0}]
set easy [expr {[info exists ::env(SSD_EASY)] ? $::env(SSD_EASY) : 0}]
set throttle off
set ::t 0
set ::lf 0
set ::lst 0
set ::lc 0
set ::lk 0
set ::lw 0
proc press {} { keymatrixdown 8 1; after time 0.15 {keymatrixup 8 1} }
proc shot {name} { screenshot -raw -prefix {} $::env(SSD_OUT)/$name.png }
proc tick {} {
  incr ::t
  if {[ingame] && [m16 _g_frames] == 0} {
    log [format "t=%3d song select" $::t]
    press
  } elseif {[ingame]} {
    debug write memory $::s(_g_auto) 1
    debug write memory $::s(_g_nodie) $::nodie
    debug write memory $::s(_g_nomerge) $::nomerge
    set fr [m16 _g_frames]
    set stp [m16 _g_steps]
    log [format "t=%3d game fps=%4.1f steps/s=%4.1f stones=%2d score=%6d phys=%5.2fms draw=%5.2fms vdp=%5.2fms pre=%5.2fms solve=%5.2fms post=%5.2fms check=%5.2fms rest=%2d cand/s=%5d cont/s=%5d hammer=%d crucible=%d philo=%d sieve=%d flute=%d" \
      $::t [expr {($fr-$::lf)/1.0}] [expr {($stp-$::lst)/1.0}] [m8 _g_nstones] [m32 _g_score] \
      [expr {[m16 _g_perf_phys]*0.003911}] [expr {[m16 _g_perf_draw]*0.003911}] [expr {[m16 _g_vdp_us]*0.003911}] [expr {[m16 _g_perf_pre]*0.003911}] [expr {[m16 _g_perf_solve]*0.003911}] [expr {[m16 _g_perf_ppost]*0.003911}] [expr {[m16 _g_perf_post]*0.003911}] [m8 _g_nrest] [expr {([m16 _g_ncand]-$::lc)&0xFFFF}] [expr {([m16 _g_ncont]-$::lk)&0xFFFF}] [m8 _g_hm_hits] [m8 _g_cr_hits] [m8 _g_ph_hits] [m8 _g_sv_hits] [m8 _g_fl_hits]]
    set ::lc [m16 _g_ncand]
    set ::lk [m16 _g_ncont]
    set ::lf $fr
    if {[m8 _g_hm_on]} { shot [format "hm%03d" $::t] }
    set ::lst $stp
  } else {
    log [format "t=%3d seg2=%d" $::t [debug read memory 0xC003]]
    if {$::easy} { debug write memory $::s(_g_easy) 1 }
    press
  }
  if {$::t % 5 == 0} { shot [format "s%03d" $::t] }
  if {$::t >= $::env(SSD_SEC)} { close $::f; exit }
  after time 1 tick
}
set skew [expr {[info exists ::env(SSD_SKEW)] ? $::env(SSD_SKEW) : 0}]
after time [expr {5 + $skew}] {shot title; tick}
