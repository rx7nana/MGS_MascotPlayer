// Presentation boundary: detailed exceptions remain in diagnostic records.
export function userMessage(error){
 const s=String(error?.message??error??'');
 if(/MGSC\.COM|MGSDRV\.COM/.test(s))return 'MML・MGSの再生に必要なMGSC.COM v1.11とMGSDRV.COM v3.20を、実行ファイルと同じフォルダへ配置してください。';
 if(/同梱ファイルの内容が一致しません/.test(s))return 'VGM再生用の同梱ファイルの内容が一致しません。アプリを展開し直してください。';
 if(/同梱ファイルが見つかりません/.test(s))return 'VGM再生に必要な同梱ファイルが見つかりません。アプリを展開し直してください。MGS再生は利用できます。';
 if(/Cannot read file|Not a regular file|ファイルを開けません|ENOENT/.test(s))return 'ファイルを読み込めませんでした。保存場所とアクセス権限を確認してください。';
 if(/File size exceeds limit|入力サイズ|サイズが不正/.test(s))return 'ファイルのサイズが対応範囲外です。';
 if(/VGZ|非圧縮/.test(s))return 'このバージョンは非圧縮のVGMに対応しています。VGMファイルを選択してください。';
 if(/未対応の音源|音源には対応/.test(s))return 'このVGMには未対応の音源が含まれています。対応音源はPSG・OPLL・SCC/SCC+です。';
 if(/未対応の命令・動作モード/.test(s))return 'このVGMには未対応の命令・動作モードが含まれています。';
 if(/GD3/.test(s))return 'VGMの曲情報を読み込めませんでした。';
 if(/診断出力上限/.test(s))return 'VGMの再生準備を完了できませんでした。診断ログを確認してください。';
 if(/タイムアウト|timed out/.test(s))return '再生準備が時間内に完了しませんでした。もう一度お試しください。';
 if(/保存できません|WAVを保存/.test(s))return '音声ファイルを保存できませんでした。空き容量と書き込み権限を確認してください。';
 if(/起動できません|開始できません/.test(s))return '音声処理を開始できませんでした。同梱ファイルと実行権限を確認してください。';
 if(/形式|ヘッダー|データが不正/.test(s))return 'ファイルの形式またはデータを読み込めませんでした。対応形式を確認してください。';
 if(/キャンセル|Cancelled/.test(s))return '再生準備をキャンセルしました。';
 if(/上限を超え/.test(s))return '処理できる時間またはデータ量の上限を超えています。';
 if(/先に曲を選択/.test(s))return '先に曲を選択してください。';
 if(/追加先のプレイリスト/.test(s))return '追加先のプレイリストが変更されました。もう一度追加してください。';
 if(/空のテキスト/.test(s))return 'ファイルに演奏データがありません。';
 return '再生の準備または音声処理に失敗しました。診断ログを確認してください。';
}

export function settingsNotice(message){
 const s=String(message??'');
 if(s.includes('移行済み記録を復元しました'))return '以前の設定から作成した演奏セットを復元しました。「演奏セット」の「読み込み」から開けます。';
 if(s.includes('旧設定を演奏セットへ移行しました'))return '以前の設定を演奏セットに保存しました。自動読み込みが無効の場合、次回は空のセットで起動します。保存した演奏セットは保持されます。';
 if(s.includes('前回の演奏セットを読み込めません'))return '前回の演奏セットを読み込めませんでした。保存済みファイルは保持されています。';
 return '保存済み設定を読み込めなかったため、バックアップまたは初期値を使用しています。設定を確認してください。';
}
