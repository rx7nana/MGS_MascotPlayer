msxvgm2wav v071 隔離試験用CLI
独自パーサー＋未改変emu2149/emu2413/emu2212。libvgm/MDPlayer非依存。
実行：msxvgm2wav.exe --samplerate 48000 --bps 16 --loops 1 --fade 0 -- input.vgm output.wav
PCM16 mono、44100/48000Hz、入力最大256MiB、最大7200秒、非圧縮VGM。CREATE_NEWで既存出力保護。4096フレーム追記。
未宣言音源の検証済み書込みを共通に消費し、MSXVGM_RESULT JSONをstderrへ出力。normal/compatibilityを区別。宣言済み未対応音源や不正データは失敗。勝手なclock補完・部分再生はしない。
正常0、エラー2、協調cancel3。親のJob/所有WAV回収が必要。
ライセンス原文と著作権表示はLICENSE/THIRD-PARTY-NOTICES.txt/licensesを参照し保持。新規第三者コードなし。
ビルド：利用可能なPowerShellでbuild.ps1 -Toolchain <LLVM-MinGW bin>。使用コマンドはreports/renderer-build.json。
SHA256 3bad91addb1544c76be9a696b86ada0f24a006f99404afe3d8f2dbaf3749411b
