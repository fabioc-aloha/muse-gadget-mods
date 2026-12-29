![Muse Gadget Mods のバナー: プロジェクトのタイトルのそばにいる、Fabio の犬にちなんで名付けられた Muse、Freddy](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**他の言語で読む:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Fabio の DIY Muse ガジェット向けのカスタムファームウェア作業: Meta のオープンソース
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0) を実行する Waveshare ESP32-S3-Touch-AMOLED-1.75C ボード。ストックの Web フラッシャーファームウェアはテキストのみです。このリポジトリには私たちのビルドと、今後は SDK の上に載せる本格的な機能作業が入ります。

中身: 静電容量式タッチ付きの丸型 466x466 AMOLED スマートディスプレイ、QMI8658 モーションセンサー、スピーカー、AXP2101 PMU 向けの ESP-IDF v6 ファームウェア。懐中時計のアイドルフェイスとアバター同期を備えた音声アシスタントガジェット。インストール可能なゲームカートリッジを持つ WebAssembly (Wasm) アプリプラットフォーム。そして Freddy's Arcade: 物理演算のスノーグローブ、Gyruss 風の円形シューター (GYRE)、Simon 風のメモリーゲーム (Genius)、3 リールのスロットマシン (Freddy Slots) を備えた専用のレトロアーケードゲームファームウェアで、すべて ESP32-S3 上のネイティブ LVGL、ブラウザから ESP Web Tools で書き込みます。

> **AI の擬人化についての一言:** AI アシスタントが人を装うことを心配するのは、当然のことです。だから私たちはこれを、より人間らしくはしませんでした。犬化したのです。このガジェットのアシスタントは犬の Freddy です。尻尾を振り、にっこり笑い、答えを取ってきます。いい子であって、人ではありません。

## ボード

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- ツールチェーン: ESP-IDF v6.0.3、ターゲット esp32s3
- アプリイメージは `0x20000` (ota_0、4 MB) に書き込みます。アプリのみの書き込みでは、NVS に保存された SDK トークン、Wi-Fi、ペアリングが保持されます。

## ビルド

現在のリリース: Standard **2026.12.2.10**、Freddy clips エディション **2026.12.2.11** (どちらも設定のみのリセットを追加。下記参照)、Arcade エディション **2026.12.23.1** (2026-12-23: アプリ向けの加速度センサー機能、機能 004 を追加し、Snow Globe カートリッジが揺れと傾きを感じ取れるようにしました。`docs/BUILD-REPORT-ARCADE.md` を参照)、Games エディション **1.5.1** (2026-12-26: Muse スタックを一切含まない専用ゲームファームウェア。ネイティブゲーム 4 本、設定ページ、アクションを読み上げるデバイス上の音声、懐中時計のスクリーンセーバー。Fabio は同日に 1.5.1 をゴールデンリリースと宣言しました。`games-fw/` を参照)。11 月の行は以前の設定のみのビルドで、参考として残しています。

| ファイル | 機能 | サイズ | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard エディション:** 音声 + 懐中時計のアイドルフェイス (ケースなしの文字盤、独自の SNTP 時計、表示中は減光、コントロールは 設定 → ディスプレイ → 懐中時計) + 設定のみのリセット、通常のストック Muse ピクセルアバター、アバター同期なし | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy clips エディション:** Standard のすべてに加え、アバター同期 (音声状態用の Freddy の肖像) と、組み込み済みの本物のアニメーションクリップ (6 状態すべて、348 KB のスリムなパック)、組み込みパック用パッチ (セルフバインド、メモリ予約、失敗ラッチ再試行) により、アバター同期を待たずにクリップが再生されます | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Arcade エディション (2026.12.23.1):** Standard のすべてに加え、WebAssembly アプリシステム (`CONFIG_MUSE_WASM_APPS`、WAMR インタープリタ) により Muse がガジェットのランチャーから開くゲームやアプリをインストールでき、さらにスピーカー (003) と加速度センサー (004) のアプリ機能。ストックのピクセルアバター、アバター同期なし | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Games エディション (1.5.1、ゴールデン):** 専用ゲームファームウェア、Muse スタックなし、デバイス上の音声付き: 1.1.0 以降、チップ上で合成された sanoTTS の音声がすべてのゲームでアクションを読み上げます (設定の階層 Nano、Clear、Small。数字はライブで合成)。Freddy's Arcade ランチャーで起動し、現在はページ式の 2x2 タイルグリッド (スワイプでページ追加、ページドット、各タイルにはゲームのベストスコアまたはバンクを表示) と設定ページ (サウンドのオン/オフ、画面スリープ 30 秒から 5 分またはオフ、明るさ、音声品質、音量、懐中時計の遅延、時計の時刻、スコアリセット) を備え、4 本のネイティブゲームの上にあります: Snow Globe (Wasm カートリッジから忠実に移植したシーン描画: フラットな空、ハードエッジの形状、カートリッジのパレット。QMI8658 は 125 Hz。雪は実際の重力に沿って降り、本物のグローブのように積もります: 重力が押し付ける描かれたドームの上と、それ以外の場所では円周全体にわたってガラスの上。揺らせるのは素早いシェイクのみで、動的加速度の方向反転で数えるため、グローブをひっくり返してももうかき混ざりません。ES8311 トーンシンセ、画面上の fps カウンター)、GYRE (円形シューター: ドラッグで操縦、タップまたは上ボタンで発射) と Genius (ブラジルのおもちゃの 2 色パネルを使った、見て繰り返すメモリーゲーム)、どちらもベストスコアを NVS に保持したまま Wasm カートリッジから忠実に移植、そして Freddy Slots (このファームウェアのために書かれた 3 リールのスロットマシン: タップまたは上ボタンで回転、リールはイーズアウトして左から右へ止まり、骨 3 つで 100 のジャックポット、ペアならどれでも 2 を支払い、バンクは NVS に保持され、空になると無料で補充されます)。どのゲームでも上ボタンを 1.5 秒長押しするとランチャーに戻ります。1.5.0 以降、Muse エディションの懐中時計がアイドル時にランチャーと Snow Globe を覆います (30 パーセントに減光、表示中はスリープが拒否され、時計はビルド時にシードされ設定で修正されます)。AXP2101 電源管理: 画面は 2 分のアイドル後、または下ボタンの短押しでスリープし、タップまたはボタンで復帰し、下ボタンの 1.5 秒長押しで電源オフ。同じパーティションテーブル、アプリイメージのみ、トークンやペアリングは不要 | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | ストック + ライブ音声通話 (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | 音声 + アバター同期 (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

どちらのイメージにも SDK トークンは焼き込まれていません。ビルドコマンドの全文、設定の検証、書き込み手順は `docs/` にあります。

書き込み (Windows、アプリのみ):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Web フラッシャーでの書き込み

現在の両エディションはブラウザからインストールでき、コマンドラインは不要です:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. コンピューターで Chrome または Edge でページを開きます。Web Serial は Safari、デスクトップ版 Firefox、iOS では動作しません。
2. ガジェットを USB で接続します。
3. 希望するエディションの **Install** ボタン (Standard、または Freddy clips エディション) をクリックし、ガジェットのシリアルポートを選びます。インストールダイアログにはビルドバージョンが表示されます。上記の現在のリリースと一致するはずです。
4. インストーラーがデバイスの消去について尋ねたら、**do not erase** を選んでください。フラッシャーは 0x20000 にアプリイメージだけを書き込みます。SDK トークン、Wi-Fi、Muse のペアリングは NVS にあり、アプリのみの書き込みでは生き残ります。消去すると失われます。
5. 終わったら、抜いてガジェットを起動させます。懐中時計はアイドル遅延 (デフォルト 30 秒) の後にフェイスを引き継ぎます。そのオン/オフ、遅延、減光レベルはガジェット自体の 設定 → ディスプレイ → 懐中時計 コントロールです。
6. 同じページには **Reset settings to defaults** ボタンがあります。USB 経由でガジェットと通信し、Muse のペアリング、SDK トークン、Wi-Fi、パスコードを保持したまま、すべての設定をデフォルトに戻します (機能 002、現在のビルドが必要)。

**初めての場合、または完全に消去したガジェットの場合:** このフラッシャーはアップデーターです。ガジェット上にすでにある SDK トークンは保持しますが、そこに入れることはできません。まず一度だけ、完全なセットアップを行ってください:

1. [gadgets.muse.ai](https://gadgets.muse.ai) で SDK トークンを取得します (Account、次に SDK tokens)。
2. [公式 Muse フラッシャー](https://facebookincubator.github.io/muse-gadget-sdk/) を実行します: ストックファームウェアを書き込み、トークンをプロビジョニングします。
3. Muse アプリでガジェットをペアリングします。
4. カスタムビルドと今後のアップデートのために、このフラッシャーに戻ってきます。

仕組み: `flasher/index.html` は ESP Web Tools を読み込み、マニフェスト (`flasher/manifest.json`、`flasher/manifest-clips.json`) がオフセット 131072 (0x20000) で `firmware/` のアプリバイナリを指し、`new_install_prompt_erase` が設定されているため、消去は選択肢であってデフォルトにはなりません。マニフェストとファームウェアの URL にはクエリ文字列としてリリースバージョンが付きます (`?v=2026.12.2.11`): ファームウェアファイルはリリースごとに同じ名前を保ち、バージョンタグがないと、ブラウザは喜んでキャッシュから前回のリリースを書き込みます。GitHub Pages がフォルダを提供します (リポジトリルートの `.nojekyll` により、Pages がサイトを処理しなくなります)。

## アバターについてわかっていること (2026-12-02 調査)

- アバターの**同期** ("My Muse" ソース) は設計上、静止画のみです: ファームウェアの WebP ローダーはアニメーションファイルを拒否し、画像を 512 KiB に制限します (アップストリームの issue #514)。
- **アバターアニメーション**は別のアップストリーム機能です (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`、アバター同期の後に読み込まれます): ボードは `esp32/tools/muse/avatar_clips.py` を介して、電話のアバターの変換済みクリップ (アイドル、起床、作業中、何かを作成中、待機中、レベルアップ) を再生します。クリップは会話中、聞き取り中、なでる、エラー、オフの状態はカバーしません。
- **組み込みアバター**は手続き型のピクセルアートレンダラー (`muse_pixel.c`) で、すべての状態にアニメーションがあります。アップストリームの `tools/muse/avatar.py` + `AVATAR_RECIPE.md` を使えば、Muse がそのレンダラーをカスタムキャラクターとして描き直せ、アニメーションごとの GIF プレビューも得られます。

## 機能

- **001、懐中時計のアイドルフェイス** (2026-12-02 ビルド、同日にボードで確認): ガジェットがアイドル状態になるとアナログの懐中時計がフェイスを引き継ぎ、端から端まで描画されます (デバイス自体がケースです)。ローマ数字で 4 には IIII、赤い秒針。独自の時計を SNTP で供給し (Wi-Fi ビルドが電話の時刻を受け取ることはありません)、表示中は点灯し続け (自動スリープは拒否されます)、スクリーンセーバーのように減光して動作します。オン/オフ、アイドル遅延、減光レベルはガジェット自体の 設定 → ディスプレイ → 懐中時計 です。ソースと適用ノートは `features/pocket-watch-face/`、設計と修正履歴の全文は `docs/pocket-watch-face.md`、有効化は `config/sdkconfig.pocket-watch-fragment` によるものです。
- **002、設定のみのリセット** (2026-12-02 ビルド): Muse のペアリング、SDK トークン、Wi-Fi ネットワーク、パスコードを残したまま、ガジェットのすべての設定をデフォルトに戻します。フラッシャーページのリセットボタン (Web Serial) または USB コンソールの `>settings.reset` でトリガーします。設計と保持リストの理由は `features/settings-reset/` にあります。

  ![SDK シミュレーターでの懐中時計のアイドルフェイス](assets/screenshot-pocket-watch.png)

- **Freddy、アニメーションするピクセルアバター** (実験、2026-12-02): 手続き型レンダラーを Fabio の犬として描き直したもの: 黄褐色の毛、黒いキャップ、クリーム色のマズル、赤いバンダナ、白いイヤーバッド、振れる尻尾。オーナーの評決: 犬の色をした Muse アバターと読めて、犬とは読めないため、現在のどのビルドの顔でも**ありません**。clips エディションでは、クリップも同期済み肖像もない状態のための深いフォールバックレンダラーとしてのみ残しています。試みの記録としてここに残します: `avatar/muse_pixel_freddy.c`、プレビューは `avatar/previews/` にあります。

  ![Freddy のアイドルアニメーション](avatar/previews/idle.gif)

  ![9 状態すべての Freddy](avatar/previews/all-states.png)

  ![SDK シミュレーターのフェイスページでの Freddy](assets/screenshot-freddy-face.png)

  (シミュレーターの撮影: Freddy の上のデジタル時計は、シミュレーターの常時オンのホーム UI が描いたものです。1.75C の Wi-Fi ビルドにはそのような時計はなく、それが懐中時計フェイスの存在理由です。)

## ロードマップ

- **Freddy's Arcade は開発プロジェクトです** (2026-12-23 以降): マイルストーン、バックログ、作業合意は `docs/ROADMAP.md` にあります。現在のリリースは 1.5.1、ゴールデンリリース (2026-12-26)。
- Freddy clips エディションのクリップ再生を 1.75C で確認する (現在オーナーがテスト中。Standard エディションと懐中時計の設定はボードで確認済み)。
- 設定フラグを超えるさらなる機能: このリポジトリがその本拠地です。

## レイアウト

- `firmware/` ビルド済みアプリイメージ
- `config/` sdkconfig フラグメント (アップストリームとの実際の差分)
- `docs/` ビルドレポートと機能設計。`docs/GAMES-FIRMWARE.md` (ゲームファームウェアのリファレンス) と `docs/ROADMAP.md` (Freddy's Arcade プロジェクトのロードマップ) を含む
- `features/` 機能モジュールとその SDK 変更
- `avatar/` Freddy ピクセルレンダラーとそのプレビュー
- `games/` Wasm ゲームカートリッジ (GYRE、Genius、Snow Globe)
- `games-fw/` 専用のネイティブゲームファームウェア (Freddy's Arcade)

アップストリーム SDK: https://github.com/facebookincubator/muse-gadget-sdk

## クレジット

- Meta のオープンソース [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk) (Apache-2.0) の上に構築されています。ここにある Muse エディションは、そのソースに対する機能パッチです。完全な帰属表示は NOTICE ファイルを参照してください。
- ゲームファームウェアのデバイス上の音声は Ampixa の [sanoTTS](https://github.com/ampixa/sano) を使い、ディスプレイは LVGL コンポーネント (MIT) 上で動作します。

**貢献者は、常にクレジットされます。** 機能、修正、翻訳、フィールドレポートのいずれかで貢献した場合、あなたの名前または GitHub ハンドルがこのセクションと、その作業を出荷するバージョンのリリースノートに載ります。クレジットはここでは好意ではありません。取引の一部です。

## 関連プロジェクト

同じ家から:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/): Muse プロジェクトのウェブサイトディレクトリで、このプロジェクトも含まれます。
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox): Muse オーナーのためのメンテナンスの作法、コネクター、スキル。
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj): Spotify、YouTube、Apple Music でのジャーニープレイリスト。
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse): 61 のクリティカルシンキングスキル。
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools): 証拠優先の YouTube リサーチのための MCP サーバー。

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
