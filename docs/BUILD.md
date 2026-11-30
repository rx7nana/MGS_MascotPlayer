# Ver1.2.0 ソースのビルド

固定依存：LLVM-MinGW 20261006 UCRT x86_64、WebView2 SDK、Babylon.js 9.23.0、babylon-mmd 1.3.0、esbuild 0.25.12。Python、Node.js、CMake、Ninjaを別途準備してください。依存の更新はこの版の再現条件に含みません。

`python tools/build.py --help`で各引数を確認し、`--llvm-bin`、`--webview2-sdk`、`--cmake`、`--ninja`、`--esbuild`、`--node-modules`と未使用の`--out build/verification`を指定します。出力先の上書きは拒否します。

スクリプトはUI、正式版リソース付きホスト、正式版リソース付き音声コアをソースから生成します。この構成整理では音声・VMD同期のアルゴリズムを変更していません。異なる配置パス・ツール環境での完全ビット一致を保証するものではありません。

ソース試験：`node --test tests/*.test.cjs tests/*.test.mjs`。音声比較は`tests/compare-native.py`の引数に、比較用EXEと外部COM/曲を別途指定します。COM・曲・VMDはソースZIPへ同梱しません。

## 同梱レンダラー
同梱レンダラーは検証済みの固定部品を採用しています。アプリの版番号を揃える目的だけでは変更しません。
ホスト全体の再ビルドには追加引数 --renderer-exe で、その承認済みmsxvgm2wav.exeを指定してください。SHA-256 f5ad103bb19f3829c2962e9c307090a4b60692c0f5a34d872d9fb5d93542725d を確認してコピーします。これは開発用引数で、アプリにパス設定画面を追加するものではありません。
対応レンダラーソースはソースZIPのrenderer-source/です。build.ps1 -Toolchain <LLVM-MinGW bin> で別途ビルドできますが、環境による同一バイト列を保証せず、別ビルドを承認済み個体として扱いません。
ホスト/音声コアの版情報はアプリの正式版に対応します。レンダラーや第三者部品の独立した版をアプリの番号へ書き換えないでください。
