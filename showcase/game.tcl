# SILVER STONE DROP の TurboRShowcase のアダプタ(~/work/TurboRShowcase。docs/指示書.md 4 章)。
# bin/trshow がこのファイルの trs_game の行を読んで openMSX を起動する(Tcl の中でも同じ値が ::GAME に入る)。
trs_game name     SilverStoneDrop
trs_game machine  My_FS-A1ST_512K
trs_game rom      build/SilverStoneDrop.rom
trs_game romtype  ASCII8
trs_game build    make
# 番地の表: 常駐部(res.noi)、ゲームの部分(game.noi)、ゲームの static(hold_x など。game.map と game.sym から)
trs_game syms     noi:build/res.noi noi:build/game.noi ovl:game:build/game.map
# 毎フレームの判断をする所: ゲームが入力を読む関数の入口(タイトルでもゲームでも 1 フレームに 1 回呼ばれる)
trs_game frame    input_read
