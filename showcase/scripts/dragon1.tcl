# dragon1 — MSX の起動画面 → タイトル → プレイ → ドラゴン(12 段階目)が 1 つできるまで(作者の頼み、docs/決定記録.md 2026-12-12)。
#   trshow run ~/work/SilverStoneDrop dragon1
#   最後はフェードアウトして終わる(trs_fade_out)。
#   探しを途中から続ける: trshow search ~/work/SilverStoneDrop dragon1 --resume <前の show.omr の写し>@<秒>

proc script_main {} {
    if {[trs_resumed]} {
        # 探しを前のリプレイの途中(プレイ中)から続けている
        trs_wait_until {$::seg == 1} 5
    } else {
        trs_chapter "MSX の起動・タイトル"   ;# 起動の画面から 11 秒でタイトルになる(分けると 10 秒に足りない)
        trs_wait_until {$::seg == 3} 30
        trs_hold_for 6
        trs_press SPACE
        trs_wait_until {$::seg == 1} 30
        pass_select
    }
    trs_chapter "プレイ"
    trs_autoplay 1
    trs_wait_until {$::P(made)}
    trs_autoplay 0
    trs_log "DRAGON MADE score=[score]"
    trs_hold_for 4
    trs_fade_out 2
    trs_hold_for 2
}
