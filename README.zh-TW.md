![Muse Gadget Mods banner: Freddy, the Muse named after Fabio's dog, beside the project title](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**以其他語言閱讀：** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Fabio 的 DIY Muse gadget 客製韌體工作：一塊 Waveshare
ESP32-S3-Touch-AMOLED-1.75C 板子，執行 Meta 的開源
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0)。原廠 web-flasher 韌體只有文字；這個 repo 保存我們的
builds，以及今後在 SDK 之上的真正功能開發。

內容包括：為圓形 466x466 AMOLED 智慧顯示器、電容觸控、QMI8658
動作感測器、喇叭與 AXP2101 PMU 撰寫的 ESP-IDF v6 韌體。一個具備
懷錶待機錶面與頭像同步的語音助理 gadget；可安裝遊戲卡帶的
WebAssembly (Wasm) 應用平台；以及 Freddy's Arcade，一款專用的
復古街機遊戲韌體，內含物理雪景球、Gyruss 風格的環形射擊遊戲
(GYRE)、Simon 風格的記憶遊戲 (Genius) 與三軸拉霸機 (Freddy
Slots)，全部在 ESP32-S3 上以原生 LVGL 執行，並透過 ESP Web Tools
從瀏覽器刷寫。

> **關於把 AI 擬人化的一點說明：** 人們合理地擔心 AI 助理假裝成人。
> 所以我們沒有把它做得更像人。我們把它變成了一隻狗 (doggify)。
> 這個 gadget 上的助理是 Freddy，一隻狗：牠搖尾巴、咧嘴笑、把答案
> 叼回來。好孩子，不是人。

## Board

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- App 映像刷寫於 `0x20000` (ota_0, 4 MB)。僅刷 App 會保留儲存在
  NVS 中的 SDK token、Wi-Fi 與配對資訊。

## Builds

目前版本：Standard **2026.12.2.10**、Freddy
clips edition **2026.12.2.11**（兩者皆加入下述的 settings-only
reset)、Arcade edition **2026.12.23.1**（2026-12-23：為應用加入
加速度計能力，feature 004，讓 Snow Globe 卡帶能感應搖晃與傾斜。
見 `docs/BUILD-REPORT-ARCADE.md`)，以及 Games edition
**1.5.1**（2026-12-26：一款專用遊戲韌體，完全沒有 Muse stack：
四款原生遊戲、一個 Settings 頁面、在裝置上合成並播報動作的
語音，以及懷錶螢幕保護程式。Fabio 在同一天宣告 1.5.1 為黃金
版本；見 `games-fw/`)。November 的列是早期的僅設定 builds，保留
供參考。

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard edition：** 語音 + 懷錶待機錶面（無殼錶盤、自有 SNTP 時鐘、顯示時變暗、控制項在 Settings → Display → Pocket watch）+ settings-only reset、一般原廠 Muse 像素頭像、無頭像同步 | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy clips edition：** Standard 的全部功能，加上頭像同步（語音狀態用的 Freddy 肖像）與內嵌的真實動畫片段（全部六種狀態，精簡的 348 KB 包），並含內建包修補（self-bind、memory reserve、failure-latch retry)，讓片段不需等待頭像同步即可播放 | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Arcade edition (2026.12.23.1)：** Standard 的全部功能，加上 WebAssembly 應用系統 (`CONFIG_MUSE_WASM_APPS`、WAMR interpreter)，讓 Muse 能安裝從 gadget 啟動器開啟的遊戲與應用，另加喇叭 (003) 與加速度計 (004) 應用能力；原廠像素頭像，無頭像同步 | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Games edition (1.5.1, golden)：** 專用遊戲韌體，無 Muse stack，具備裝置端語音：自 1.1.0 起，在晶片上合成的 sanoTTS 語音會在每個遊戲中播報動作（Settings tiers Nano、Clear、Small；數字即時組合）。開機進入 Freddy's Arcade 啟動器，現為分頁的 2x2 磁磚格（滑動切換頁面、頁面圓點，每個磁磚顯示該遊戲的最高分或銀行餘額），並有 Settings 頁面（聲音 on/off、螢幕睡眠 30 sec 到 5 min 或 off、亮度、語音品質、音量、懷錶延遲、時鐘時間、score reset)，其下有四款原生遊戲：Snow Globe（場景渲染忠實移植自 Wasm 卡帶：平坦天空、硬邊形狀、卡帶色盤；QMI8658 以 125 Hz 運作；雪沿真實重力落下並如真實雪景球般堆積：在彩繪圓頂上重力壓實之處，以及其他所有地方沿圓周的玻璃上；只有快速搖晃才能攪動它，以 dynamic acceleration 的方向反轉次數計算，因此把球倒過來不再攪動；ES8311 音調合成器、螢幕 fps 計數器)、GYRE（環形射擊遊戲：拖曳轉向、點按或按上方按鈕開火）與 Genius（巴西玩具雙色面板上的看後重複記憶遊戲），兩者皆忠實移植自其 Wasm 卡帶，最高分保存在 NVS 中，以及 Freddy Slots（為此韌體撰寫的三軸拉霸機：點按或按上方按鈕旋轉，捲軸緩緩由左至右停下，三根骨頭賠付 100 jackpot，任一對子賠付 2，銀行餘額保存在 NVS 中，空了免費補滿）；在任何遊戲中長按上方按鈕 1.5 s 返回啟動器；自 1.5.0 起，Muse editions 的懷錶在待機時覆蓋啟動器與 Snow Globe（變暗至 30 percent，顯示期間否決睡眠，其時鐘在 build 時播種並在 Settings 中校正）；AXP2101 電源管理：閒置 2 分鐘後或短按下方按鈕螢幕睡眠，點按或按鈕喚醒，長按下方按鈕 1.5 s 關機；相同的 partition table，僅 App 映像，不需 token 或配對 | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + 即時語音通話 (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voice + 頭像同步 (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

任一映像都沒有內嵌 SDK token。完整的 build 指令、config 驗證
與刷寫說明在 `docs/` 中。

Flash (Windows, app only):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flashing with the web flasher

目前兩個 editions 都可從瀏覽器安裝，不需命令列：

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. 在電腦上以 Chrome 或 Edge 開啟該頁面。Web Serial 在 Safari、
   桌面版 Firefox 或 iOS 上無法運作。
2. 以 USB 連接 gadget。
3. 點按想要的 edition 的 **Install** 按鈕（Standard 或 Freddy
   clips edition)，並選取 gadget 的序列埠。安裝對話框會顯示
   build 版本；應與上方的目前版本相符。
4. 當安裝程式詢問是否抹除裝置時，選擇 **do not erase**。
   flasher 只在 0x20000 寫入 App 映像；SDK token、Wi-Fi 與 Muse
   配對位於 NVS 中，能在僅刷 App 時保留。抹除會清掉它們。
5. 完成後拔除並讓 gadget 開機。懷錶在待機延遲後接管錶面
   （預設 30 秒）；其 on/off、延遲與變暗程度是 gadget 自己的
   Settings → Display → Pocket watch 控制項。
6. 同一頁面有 **Reset settings to defaults** 按鈕：它透過 USB
   與 gadget 通訊，在保留 Muse 配對、SDK token、Wi-Fi 與
   passcode 的同時，將每項設定回復為預設值 (feature 002，需要
   目前的 builds)。

**第一次使用，或 gadget 已完全抹除？** 這個 flasher 是更新器：
它能保留 gadget 上已有的 SDK token，但無法在上面放入一個。
先完成一次完整設定：

1. 在 [gadgets.muse.ai](https://gadgets.muse.ai) 取得 SDK token
   (Account，然後 SDK tokens)。
2. 執行[官方 Muse flasher](https://facebookincubator.github.io/muse-gadget-sdk/)：
   它會刷入原廠韌體並佈建你的 token。
3. 在 Muse 應用中配對 gadget。
4. 回到這個 flasher 取得客製 build 與後續更新。

運作方式：`flasher/index.html` 載入 ESP Web Tools，manifests
(`flasher/manifest.json`、`flasher/manifest-clips.json`) 將它指向
`firmware/` 中的 App 二進位檔，offset 為 131072 (0x20000)，
`new_install_prompt_erase` 設定為讓抹除成為選項，永遠不是預設。
Manifest 與 firmware URL 以 query string 攜帶版本
(`?v=2026.12.2.11`)：firmware 檔案每次發行都保持相同名稱，沒有
版本標籤時，瀏覽器會高高興興地從快取刷入上一個版本。GitHub
Pages 提供該資料夾（repo 根目錄的 `.nojekyll` 讓 Pages 不處理
該站點）。

## What we know about the avatar (researched 2026-12-02)

- 頭像 **sync**（"My Muse" 來源）依設計僅支援靜態圖：韌體的
  WebP 載入器拒絕動畫檔案，並將影像上限設為 512 KiB (upstream
  issue #514)。
- **Avatar animations** 是另一項 upstream 功能
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`，在頭像同步後載入）：板子
  透過 `esp32/tools/muse/avatar_clips.py` 播放手機頭像的轉換
  片段（idle、waking、working、making something、waiting、
  level-up）。片段不涵蓋 talking、listening、petting、error 或
  off 狀態。
- **Built-in avatar** 是程序化像素藝術渲染器 (`muse_pixel.c`)，
  每種狀態都有動畫。Upstream 的 `tools/muse/avatar.py` +
  `AVATAR_RECIPE.md` 讓 Muse 能把該渲染器重繪為客製角色，
  並為每個動畫提供 GIF 預覽。

## Features

- **001, pocket watch idle face**（2026-12-02 建立，同日在板子上
  確認）：當 gadget 閒置時，一只類比懷錶接管錶面，邊到邊繪製
  （裝置本身就是錶殼），羅馬數字，4 點位置為 IIII，紅色秒針。
  它以 SNTP 供應自己的時鐘（Wi-Fi build 永遠收不到手機的時間），
  顯示期間保持亮起（auto-sleep 被否決），並如螢幕保護程式般
  變暗執行。On/off、待機延遲與變暗程度在 gadget 本身的
  Settings → Display → Pocket watch 中。Sources 與套用說明在
  `features/pocket-watch-face/`，設計與完整修正歷史在
  `docs/pocket-watch-face.md`，由
  `config/sdkconfig.pocket-watch-fragment` 啟用。
- **002, settings-only reset**（2026-12-02 建立）：每項 gadget
  設定回復預設，同時 Muse 配對、SDK token、Wi-Fi 網路與
  passcode 保留，由 flasher 頁面的 Reset 按鈕 (Web Serial) 或
  USB 主控台上的 `>settings.reset` 觸發。Design 與保留清單的
  理由在 `features/settings-reset/`。

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, animated pixel avatar**（實驗，2026-12-02）：程序化
  渲染器重繪為 Fabio 的狗：tan 毛色、黑色小帽、cream 色口鼻、
  紅色 bandana、白色 earbuds、搖動的尾巴。主人的評價：它讀起來
  是狗色調的 Muse 頭像，而不是一隻狗，因此它**不是**任何目前
  build 的臉；clips edition 僅將它保留為深層後備渲染器，用於
  沒有片段也沒有同步肖像的狀態。保留在此作為嘗試的記錄：
  `avatar/muse_pixel_freddy.c`，預覽在 `avatar/previews/`。

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  （Simulator 畫面：Freddy 上方的數位時鐘由 simulator 的常開
  home UI 繪製；1.75C Wi-Fi build 沒有這種時鐘，這正是懷錶錶面
  存在的理由。）

## Roadmap

- **Freddy's Arcade 是開發專案**（自 2026-12-23 起）：里程碑、
  backlog 與工作協議在 `docs/ROADMAP.md`。目前版本 1.5.1，
  黃金版本 (2026-12-26)。
- 在 1.75C 上確認 Freddy clips edition 的片段播放（目前由主人
  測試中；Standard edition 與懷錶設定已在板子上確認）。
- 超越 config flags 的更多功能：這個 repo 就是它們的家。

## Layout

- `firmware/` built app images
- `config/` sdkconfig fragments（與 upstream 的實際差異）
- `docs/` build 報告與功能設計，包括
  `docs/GAMES-FIRMWARE.md`，遊戲韌體參考，以及
  `docs/ROADMAP.md`，Freddy's Arcade 專案路線圖
- `features/` 功能模組及其 SDK 變更
- `avatar/` Freddy 像素渲染器及其預覽
- `games/` Wasm 遊戲卡帶 (GYRE, Genius, Snow Globe)
- `games-fw/` 專用原生遊戲韌體 (Freddy's Arcade)

Upstream SDK: https://github.com/facebookincubator/muse-gadget-sdk

## Credits

- 建立於 Meta 的開源
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  (Apache-2.0) 之上。此處的 Muse editions 是針對其 sources 的
  功能修補；完整出處見 NOTICE 檔案。
- 遊戲韌體的裝置端語音使用 Ampixa 的
  [sanoTTS](https://github.com/ampixa/sano)，其顯示以 LVGL
  component (MIT) 執行。

**貢獻者一律獲得署名。** 如果你貢獻了功能、修正、翻譯或實地
報告，你的名字或 GitHub 帳號會出現在本節，以及收錄你工作的
版本的發行說明中。署名在這裡不是人情；它是約定的一部分。

## Related projects

出自同一家：

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/)：
  Muse 專案的網站目錄，本專案也在其中。
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox)：
  為 Muse 使用者準備的維護儀式、connectors 與 skills。
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj)：
  在 Spotify、YouTube 與 Apple Music 上的旅程播放清單。
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse)：
  61 項批判性思考 skills。
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools)：
  用於證據優先 YouTube 研究的 MCP 伺服器。

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
