# MGS_MascotPlayer Ver1.2.0

## 配布について

Ver1.2.0からは、GitHub Releasesより直接ダウンロードできます。

VGM再生用プログラムを同梱したため、従来の外部VGMレンダラーの入手・配置・パス指定は不要です。

導入方法、利用条件および注意事項についてはREADMEをご確認ください。

Ver1.1.0をご利用中の方には、Ver1.2.0への更新を推奨します。

## 主な変更

- VGM再生用プログラムmsxvgm2wav.exeを同梱しました。VGM用の外部ツールの取得・配置・パス指定は不要です。
- MSX系PSG・OPLL・SCC/SCC+のVGM互換性を改善しました。VGZやすべての音源への対応を意味するものではありません。
- MML・MGS・VGMの最終音量処理を整理しました。MML/MGSの従来の固定2倍増幅は適用しないため、旧版より小さく聞こえる場合があります。gainは線形倍率のままで、保存値は自動変更しません。
- VGMにもLPFを適用します。LPFがONの場合、旧版と音色が変わります。
- 全形式でシークをPCM生成済み区間に統一しました。未生成位置への要求では現在位置・再生状態・VMDを変えず、生成待ちや予約シークを行いません。先読みとバックグラウンド生成は維持します。
- プレイリスト・モーションリストの行高、見出し、スクロールバー、BPM入力の表示を整理しました。入力・選択・追加・削除・並び替え時のスクロール位置を維持します。
- 曲切り替えや終了時の音声出力資産の解放処理を改善しました。
- WebView2のメッセージ送信元確認と画面遷移の制限を強化しました。
- ユーザー向けの案内とエラーメッセージを整理しました。gain・LPFの名称は維持しています。

## 更新時の注意

アプリを終了し、まず設定・演奏セットをバックアップしてください。その後、旧フォルダへ上書きせず、新しい短いフォルダへ展開して更新してください。必要なMGSC.COM/MGSDRV.COMは引き続き別途用意します。旧vgm2wav.exeは不要です。演奏セットはv4で保存し、旧v1～v3を読み込みます。

開発中の高負荷試験で音切れを確認しています。追加試験では再現していませんが、原因は未特定です。長い配置パスで起動できない問題は確認済みの制限です。短いフォルダへ展開してください。別のクリーンPC、Windows 10、WebView2未導入環境等は未検証です。READMEと同梱の制限事項を確認してください。

この版は旧libvgm系レンダラーを使用しません。旧版の脆弱性が修正されたことや、その利用条件が解決したことを意味しません。

ライセンス・著作権・素材条件は同梱のLICENSE、THIRD-PARTY-NOTICES.md、RENDERER-NOTICES.txt、licenses/、ASSET-LICENSE.mdを参照してください。

## WebView2の利用者通知と利用条件

本アプリはMicrosoft Edge WebView2を使用します。WebView2 RuntimeにはMicrosoft Defender SmartScreenが含まれ、[Microsoftのプライバシー声明](https://www.microsoft.com/ja-jp/privacy/privacystatement)および[SmartScreenの説明](https://learn.microsoft.com/en-us/legal/microsoft-edge/privacy#smartscreen)に従って利用者の情報を収集し、Microsoftへ送信します。この送信はアプリ開発者への情報送信を意味しません。詳細は同梱の[WebView2の利用者通知](docs/PRIVACY_NOTICE.txt)を確認してください。

Runtimeは必要な診断データも収集します。任意の診断データはWindowsの設定や組織のポリシーに従います。[Microsoftの公式説明](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/data-privacy)も参照してください。

同梱モデル・テクスチャ・公式アイコンは、プログラムのMITライセンスとは別の[素材利用条件](ASSET-LICENSE.md)が適用されます。利用者が用意する楽曲・VMD・COM等は各提供元の条件に従ってください。第三者コードの原文・著作権表示は同梱の通知・licenses/を参照してください。
