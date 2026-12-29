![Muse Gadget Mods banner: Freddy, the Muse named after Fabio's dog, beside the project title](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**다른 언어로 읽기:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Fabio의 DIY Muse 가젯을 위한 커스텀 펌웨어 작업: Meta의 오픈소스
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0)를 실행하는 Waveshare
ESP32-S3-Touch-AMOLED-1.75C 보드입니다. 기본 웹 플래셔 펌웨어는
텍스트 전용입니다. 이 저장소에는 우리의 빌드와, 앞으로 SDK 위에서
진행할 실제 기능 작업이 들어갑니다.

구성: 정전식 터치를 갖춘 원형 466x466 AMOLED 스마트
디스플레이, QMI8658 모션 센서, 스피커, AXP2101 PMU를 위한
ESP-IDF v6 펌웨어입니다. 회중시계 대기 화면과 아바타 동기화를 갖춘
음성 비서 가젯, 설치 가능한 게임 카트리지를 지원하는 WebAssembly
(Wasm) 앱 플랫폼, 그리고 Freddy's Arcade: 물리 스노 글로브,
Gyruss 스타일 원형 슈터(GYRE), Simon 스타일 기억력 게임
(Genius), 세 릴 슬롯머신(Freddy Slots)을 갖춘 전용 레트로 아케이드
게임 펌웨어까지, 모두 ESP32-S3에서 네이티브 LVGL로 동작하며
ESP Web Tools로 브라우저에서 플래싱합니다.

> **AI 의인화에 대한 참고 사항:** AI 비서가 사람을 흉내 내는 것을
> 사람들이 걱정하는 데는 그럴 만한 이유가 있습니다. 그래서 우리는
> 이 비서를 더 인간답게 만들지 않았습니다. 개처럼 만들었습니다.
> 이 가젯의 비서는 개인 Freddy입니다. 꼬리를 흔들고, 활짝 웃고,
> 답을 물어 옵니다. 사람이 아니라 착한 개입니다.

## 보드

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- 툴체인: ESP-IDF v6.0.3, 타깃 esp32s3
- 앱 이미지는 `0x20000` (ota_0, 4 MB)에 플래싱됩니다. 앱 전용
  플래시는 NVS에 저장된 SDK 토큰, Wi-Fi, 페어링을 그대로 유지합니다.

## 빌드

현재 릴리스: Standard **2026.12.2.10**, Freddy
clips edition **2026.12.2.11** (둘 다 아래의 설정 전용 초기화를
추가), Arcade edition **2026.12.23.1** (2026-12-23: 앱용
가속도계 기능인 feature 004를 추가하여 Snow Globe
카트리지가 흔들림과 기울임을 느낄 수 있습니다.
`docs/BUILD-REPORT-ARCADE.md` 참조), 그리고 Games edition
**1.5.1** (2026-12-26: Muse 스택이 전혀 없는 전용 게임
펌웨어로, 네이티브 게임 네 가지, Settings 페이지,
동작을 음성으로 알려주는 온디바이스 음성, 회중시계
화면 보호기를 제공합니다. Fabio는 같은 날 1.5.1을 골든 릴리스로
선언했습니다. `games-fw/` 참조). 11월 행은 초기 설정 전용 빌드로,
참고용으로 남겨 두었습니다.

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard edition:** 음성 + 회중시계 대기 화면 (케이스 없는 다이얼, 자체 SNTP 시계, 화면이 켜져 있는 동안 어둡게 표시, Settings → Display → Pocket watch에서 제어) + 설정 전용 초기화, 기본 내장 Muse 픽셀 아바타, 아바타 동기화 없음 | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy clips edition:** Standard의 모든 기능에 아바타 동기화 (음성 상태용 Freddy의 초상)와 실제 애니메이션 클립 내장 (여섯 가지 상태 모두, 슬림한 348 KB 팩), 내장 팩 패치 (자체 바인딩, 메모리 예약, 실패 래치 재시도) 적용으로 아바타 동기화를 기다리지 않고 클립 재생 | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Arcade edition (2026.12.23.1):** Standard의 모든 기능에 WebAssembly 앱 시스템 (`CONFIG_MUSE_WASM_APPS`, WAMR 인터프리터)을 더해 Muse가 가젯의 런처에서 열리는 게임과 앱을 설치할 수 있으며, 스피커 (003)와 가속도계 (004) 앱 기능 포함; 기본 픽셀 아바타, 아바타 동기화 없음 | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Games edition (1.5.1, golden):** Muse 스택이 없는 전용 게임 펌웨어, 온디바이스 음성 포함: 1.1.0부터 칩에서 합성되는 sanoTTS 음성이 모든 게임의 동작을 알려줍니다 (Settings 등급 Nano, Clear, Small; 숫자는 실시간으로 조합). Freddy's Arcade 런처로 부팅되며, 이제 페이지 방식 2x2 타일 그리드 (스와이프로 페이지 이동, 페이지 점 표시, 각 타일에는 게임의 최고 점수 또는 은행 잔고 표시)와 Settings 페이지 (사운드 켜기/끄기, 화면 절전 30초부터 5분 또는 끄기, 밝기, 음성 품질, 볼륨, 회중시계 지연, 시계 시간, 점수 초기화)를 갖추고, 네이티브 게임 네 가지 위에서 동작합니다: Snow Globe (Wasm 카트리지에서 충실히 이식한 장면 렌더링: 평평한 하늘, 각진 형태, 카트리지 팔레트; QMI8658 125 Hz; 눈은 실제 중력을 따라 내리고 실제 글로브처럼 쌓입니다. 중력이 눌러 붙이는 칠해진 돔 위, 그리고 그 밖의 모든 곳에서는 유리 둘레를 따라 쌓입니다. 빠르게 흔들 때만 눈이 휘저어지며, 동적 가속도의 방향 반전 횟수로 세기 때문에 글로브를 뒤집는 것으로는 휘저어지지 않습니다; ES8311 톤 신스, 화면 fps 카운터), GYRE (원형 슈터: 드래그로 조준, 탭 또는 상단 버튼으로 발사)와 Genius (브라질 장난감의 투톤 패널에서 즐기는 보고 따라 하기 기억력 게임), 두 게임 모두 Wasm 카트리지에서 충실히 이식했고 최고 점수는 NVS에 저장, 그리고 Freddy Slots (이 펌웨어를 위해 새로 만든 세 릴 슬롯머신: 탭 또는 상단 버튼으로 회전, 릴은 속도가 줄며 왼쪽에서 오른쪽 순으로 멈추고, 뼈 세 개는 100 잭팟, 한 쌍은 2를 지급, 은행 잔고는 NVS에 보관되며 비면 무료로 다시 채워짐); 어떤 게임에서든 상단 버튼을 1.5초간 길게 누르면 런처로 돌아갑니다; 1.5.0부터 Muse 에디션의 회중시계가 유휴 상태일 때 런처와 Snow Globe를 덮습니다 (30퍼센트로 어둡게 표시, 표시 중에는 절전이 거부되고, 시계는 빌드 시점에 심어지고 Settings에서 교정); AXP2101 전원 관리: 2분간 유휴 상태이거나 하단 버튼을 짧게 누르면 화면이 절전되고, 탭이나 버튼으로 깨어나며, 하단 버튼을 1.5초간 길게 누르면 전원이 꺼집니다; 동일한 파티션 테이블, 앱 이미지만 사용, 토큰이나 페어링 불필요 | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + 실시간 음성 통화 (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | 음성 + 아바타 동기화 (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

두 이미지 모두에 SDK 토큰이 내장되어 있지 않습니다. 전체 빌드 명령,
구성 검증, 플래싱 지침은 `docs/`에 있습니다.

플래싱 (Windows, 앱만):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## 웹 플래셔로 플래싱

현재 두 에디션 모두 명령줄 없이 브라우저에서 설치됩니다:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. 컴퓨터에서 Chrome 또는 Edge로 페이지를 여세요. Web Serial은
   Safari, 데스크톱 Firefox, iOS에서는 동작하지 않습니다.
2. 가젯을 USB로 연결하세요.
3. 원하는 에디션의 **Install** 버튼 (Standard,
   또는 Freddy clips edition)을 클릭하고 가젯의 시리얼 포트를
   선택하세요.
   설치 대화 상자에 빌드 버전이 표시되며, 위의 현재 릴리스와
   일치해야 합니다.
4. 설치 프로그램이 기기 지우기를 물으면
   **지우지 않음**을 선택하세요. 플래셔는 0x20000에 앱 이미지만
   기록합니다. SDK 토큰, Wi-Fi, Muse 페어링은 NVS에 살고 있어
   앱 전용 플래시에서도 유지됩니다. 지우면 모두 사라집니다.
5. 완료되면 케이블을 뽑고 가젯이 부팅되게 두세요. 회중
   시계는 유휴 지연 (기본값 30초)이 지나면 화면을 차지합니다.
   켜기/끄기, 지연, 밝기 수준은 가젯 자체의
   Settings → Display → Pocket watch 제어 항목입니다.
6. 같은 페이지에는 **Reset settings to defaults** 버튼이 있습니다.
   USB로 가젯과 통신하여 Muse 페어링, SDK 토큰, Wi-Fi,
   암호는 유지한 채 모든 설정을 기본값으로 되돌립니다
   (feature 002, 현재 빌드 필요).

**처음 설치하거나 가젯을 완전히 지웠나요?** 이 플래셔는 업데이터입니다.
가젯에 이미 있는 SDK 토큰은 보존하지만, 토큰을 새로 넣을 수는
없습니다. 먼저 전체 설정을 한 번 수행하세요:

1. [gadgets.muse.ai](https://gadgets.muse.ai)에서 SDK 토큰을 받으세요
   (Account, 그다음 SDK tokens).
2. [공식 Muse 플래셔](https://facebookincubator.github.io/muse-gadget-sdk/)를
   실행하세요.
   기본 펌웨어를 플래싱하고 토큰을 프로비저닝합니다.
3. Muse 앱에서 가젯을 페어링하세요.
4. 이 플래셔로 돌아와 커스텀 빌드와 이후 업데이트를 진행하세요.

작동 방식: `flasher/index.html`은 ESP Web Tools를 로드하고,
매니페스트 (`flasher/manifest.json`, `flasher/manifest-clips.json`)는
오프셋 131072 (0x20000)의 `firmware/`에 있는 앱 바이너리를
가리키며, `new_install_prompt_erase`가 설정되어 지우기는 기본값이
아닌 선택 사항입니다. 매니페스트와 펌웨어 URL에는 릴리스 버전이
쿼리 문자열로 붙습니다 (`?v=2026.12.2.11`). 펌웨어 파일은 릴리스마다
이름이 같으므로, 버전 태그가 없으면 브라우저가 캐시에서 이전
릴리스를 거리낌 없이 플래싱합니다.
GitHub Pages가 이 폴더를 제공합니다 (저장소 루트의 `.nojekyll`이
Pages가 사이트를 처리하지 않게 합니다).

## 아바타에 대해 알려진 것 (2026-12-02 조사)

- 아바타 **동기화** ("My Muse" 소스)는 설계상 정지 이미지만 지원합니다.
  펌웨어의 WebP 로더는 애니메이션 파일을 거부하고 이미지를
  512 KiB로 제한합니다 (업스트림 이슈 #514).
- **아바타 애니메이션**은 별도의 업스트림 기능입니다
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, 아바타 동기화 이후 로드).
  보드는 `esp32/tools/muse/avatar_clips.py`를 통해 변환된 휴대폰
  아바타 클립 (대기, 깨어남, 작업 중, 무언가 만드는 중, 기다림,
  레벨업)을 재생합니다. 클립은 말하기, 듣기, 쓰다듬기, 오류,
  꺼짐 상태를 다루지 않습니다.
- **내장 아바타**는 절차적 픽셀 아트 렌더러
  (`muse_pixel.c`)로, 모든 상태에 애니메이션이 있습니다. 업스트림의
  `tools/muse/avatar.py`와 `AVATAR_RECIPE.md`를 이용하면 Muse가
  그 렌더러를 커스텀 캐릭터로 다시 그릴 수 있으며, 애니메이션별
  GIF 미리보기가 제공됩니다.

## 기능

- **001, 회중시계 대기 화면** (2026-12-02 빌드, 같은 날 보드에서
  확인): 가젯이 유휴 상태일 때 아날로그 회중시계가 화면을
  차지하며 가장자리까지 그려집니다 (기기 자체가 케이스입니다).
  4시 위치에 IIII를 쓴 로마 숫자, 빨간 초침을 갖추고 있습니다.
  자체 시계를 SNTP로 공급하고 (Wi-Fi 빌드는 휴대폰의 시간을
  받지 않습니다), 화면이 켜져 있는 동안 계속 켜져 있으며
  (자동 절전이 거부됩니다), 화면 보호기처럼 어둡게 동작합니다.
  켜기/끄기, 유휴 지연, 밝기 수준은 가젯 자체의
  Settings → Display → Pocket watch에 있습니다.
  소스와 적용 노트는
  `features/pocket-watch-face/`에, 설계와 전체 수정 이력은
  `docs/pocket-watch-face.md`에 있으며,
  `config/sdkconfig.pocket-watch-fragment`로 활성화됩니다.
- **002, 설정 전용 초기화** (2026-12-02 빌드): 모든 가젯
  설정을 기본값으로 되돌리면서 Muse 페어링, SDK 토큰,
  Wi-Fi 네트워크, 암호는 유지합니다. 플래셔
  페이지의 Reset 버튼 (Web Serial)이나 USB의 `>settings.reset`으로
  실행합니다. 설계와 유지 목록의 근거는
  `features/settings-reset/`에 있습니다.

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, 애니메이션 픽셀 아바타** (실험, 2026-12-02):
  절차적 렌더러를 Fabio의 개로 다시 그린 것입니다. 황갈색 털,
  검은 모자, 크림색 주둥이, 빨간 반다나, 흰 이어버드,
  흔드는 꼬리를 갖추고 있습니다.
  소유자의 평가는 이렇습니다. 개 색상의 Muse 아바타로 읽힐 뿐
  개로는 읽히지 않으므로, 현재 어떤 빌드의 얼굴도 **아닙니다**.
  clips edition에서는 클립도 동기화된 초상도 없는 상태에 대한
  깊은 폴백 렌더러로만 유지됩니다. 시도의 기록으로 여기에
  남깁니다: `avatar/muse_pixel_freddy.c`, 미리보기는
  `avatar/previews/`에 있습니다.

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  (시뮬레이터 화면: Freddy 위의 디지털 시계는 시뮬레이터의
  항상 켜진 홈 UI가 그린 것입니다. 1.75C Wi-Fi 빌드에는 그런
  시계가 없으며, 그래서 회중시계 화면이 있는 것입니다.)

## 로드맵

- **Freddy's Arcade는 개발 프로젝트입니다** (2026-12-23부터):
  마일스톤, 백로그, 작업 합의는
  `docs/ROADMAP.md`에 있습니다. 현재 릴리스 1.5.1, 골든
  릴리스 (2026-12-26).
- 1.75C에서 Freddy clips edition의 클립 재생을 확인하세요
  (소유자가 지금 테스트 중입니다. Standard edition과
  회중시계 설정은 보드에서 확인되었습니다).
- 구성 플래그를 넘어서는 더 많은 기능: 이 저장소가 그 기능들의
  집입니다.

## 구성

- `firmware/` 빌드된 앱 이미지
- `config/` sdkconfig 프래그먼트 (업스트림과의 실제 차이)
- `docs/` 빌드 보고서와 기능 설계를 포함하며,
  `docs/GAMES-FIRMWARE.md` (게임 펌웨어 참조)와
  `docs/ROADMAP.md` (Freddy's Arcade 프로젝트 로드맵) 포함
- `features/` 기능 모듈과 그 SDK 변경 사항
- `avatar/` Freddy 픽셀 렌더러와 미리보기
- `games/` Wasm 게임 카트리지 (GYRE, Genius, Snow Globe)
- `games-fw/` 전용 네이티브 게임 펌웨어 (Freddy's Arcade)

Upstream SDK: https://github.com/facebookincubator/muse-gadget-sdk

## 크레딧

- Meta의 오픈소스
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  (Apache-2.0)를 기반으로 합니다. 여기에 있는 Muse 에디션은
  그 소스에 대한 기능 패치입니다. 전체 출처 표시는 NOTICE 파일을
  참조하세요.
- 게임 펌웨어의 온디바이스 음성은 Ampixa의
  [sanoTTS](https://github.com/ampixa/sano)를 사용하고, 디스플레이는
  LVGL 컴포넌트 (MIT)로 동작합니다.

**기여자는 항상 크레딧을 받습니다.** 기능, 수정, 번역,
필드 보고서를 기여하시면, 여러분의 이름이나
GitHub 핸들이 이 섹션과 여러분의 작업이 실리는 버전의
릴리스 노트에 올라갑니다. 크레딧은 여기서 호의가 아닙니다.
거래의 일부입니다.

## 관련 프로젝트

같은 집에서 나온 프로젝트:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  이 프로젝트를 포함한 Muse 프로젝트의 웹사이트 디렉터리입니다.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  Muse 소유자를 위한 유지보수 의식, 커넥터, 스킬입니다.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  Spotify, YouTube, Apple Music의 여정 플레이리스트입니다.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  비판적 사고 스킬 61가지입니다.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  증거 우선 YouTube 리서치를 위한 MCP 서버입니다.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
