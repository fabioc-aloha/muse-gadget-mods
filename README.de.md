![Muse Gadget Mods Banner: Freddy, der Muse benannt nach Fabios Hund, neben dem Projekttitel](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**In anderen Sprachen lesen:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Eigene Firmware-Arbeit für Fabios DIY-Muse-Gadget: ein Waveshare
ESP32-S3-Touch-AMOLED-1.75C Board mit Metas Open-Source
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0). Die Standard-Firmware des Web-Flashers ist rein
textbasiert; dieses Repo enthält unsere Builds und künftig echte
Feature-Arbeit auf Basis des SDK.

Innen: ESP-IDF v6 Firmware für ein rundes 466x466 AMOLED Smart
Display mit kapazitivem Touch, einem QMI8658 Bewegungssensor, einem
Lautsprecher und einer AXP2101 PMU. Ein Sprachassistenten-Gadget mit
Taschenuhr-Ruhebildschirm und Avatar-Sync; eine WebAssembly (Wasm)
App-Plattform mit installierbaren Spielmodulen; und Freddy's Arcade,
eine dedizierte Retro-Arcade-Spiele-Firmware mit einer physikalischen
Schneekugel, einem kreisförmigen Shooter im Gyruss-Stil (GYRE), einem
Gedächtnisspiel im Simon-Stil (Genius) und einem Spielautomaten mit
drei Walzen (Freddy Slots), alles natives LVGL auf ESP32-S3, aus dem
Browser geflasht mit ESP Web Tools.

> **Ein Hinweis zur Anthropomorphisierung von KI:** Man sorgt sich,
> durchaus zu Recht, dass KI-Assistenten vorgeben, Menschen zu sein.
> Also haben wir diesen hier nicht menschlicher gemacht. Wir haben
> ihn verhundlicht. Der Assistent auf diesem Gadget ist Freddy, ein
> Hund: Er wedelt, er grinst, er apportiert Antworten. Braver Junge,
> keine Person.

## Board

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, Target esp32s3
- App-Images werden nach `0x20000` geflasht (ota_0, 4 MB). Reine
  App-Flashes bewahren das SDK-Token, WLAN und Pairing, die im NVS
  gespeichert sind.

## Builds

Aktuelle Releases: Standard **2026.12.2.10**, Freddy
Clips Edition **2026.12.2.11** (beide ergänzen den Nur-Einstellungen-Reset,
siehe unten), die Arcade Edition **2026.12.23.1** (2026-12-23: ergänzt
die Accelerometer-Fähigkeit für Apps, Feature 004, damit das
Snow-Globe-Modul Schütteln und Neigen spüren kann. Siehe
`docs/BUILD-REPORT-ARCADE.md`), und die Games Edition
**1.5.1** (2026-12-26: eine dedizierte Spiele-Firmware ganz ohne
Muse-Stack: vier native Spiele, eine Settings-Seite, eine
On-Device-Stimme, die das Geschehen ansagt, und der Taschenuhr-
Bildschirmschoner. Fabio erklärte 1.5.1 noch am selben Tag zum
goldenen Release; siehe `games-fw/`). Die November-Zeilen sind die
früheren reinen Konfigurations-Builds, der Referenz halber
aufgeführt.

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard Edition:** Stimme + Taschenuhr-Ruhebildschirm (gehäuseloses Zifferblatt, eigene SNTP-Uhr, während der Anzeige gedimmt, Steuerung unter Settings → Display → Pocket watch) + Nur-Einstellungen-Reset, der reguläre Muse-Pixel-Avatar, kein Avatar-Sync | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy Clips Edition:** alles aus Standard, plus Avatar-Sync (Freddys Porträt für die Sprachzustände) und seine echten Animationsclips eingebettet (alle sechs Zustände, schlankes 348 KB Paket) mit den Built-in-Pack-Patches (Self-Bind, Memory Reserve, Failure-Latch Retry), sodass die Clips spielen, ohne auf den Avatar-Sync zu warten | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Arcade Edition (2026.12.23.1):** alles aus Standard, plus das WebAssembly-Apps-System (`CONFIG_MUSE_WASM_APPS`, WAMR-Interpreter), sodass Muse Spiele und Apps installieren kann, die sich aus dem Launcher des Gadgets öffnen, plus die App-Fähigkeiten Lautsprecher (003) und Accelerometer (004); Standard-Pixel-Avatar, kein Avatar-Sync | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Games Edition (1.5.1, golden):** dedizierte Spiele-Firmware, kein Muse-Stack, mit einer On-Device-Stimme: Seit 1.1.0 sagt eine auf dem Chip synthetisierte sanoTTS-Stimme in jedem Spiel das Geschehen an (Settings-Stufen Nano, Clear, Small; Zahlen werden live zusammengesetzt). Sie startet in den Freddy's Arcade Launcher, inzwischen ein seitenweises 2x2-Kachelraster (Wischen für weitere Seiten, Seitenpunkte, jede Kachel zeigt den besten Score oder die Bank des Spiels) mit einer Settings-Seite (Ton an/aus, Bildschirm-Sleep 30 Sek. bis 5 Min. oder aus, Helligkeit, Stimmqualität, Lautstärke, Taschenuhr-Verzögerung, Uhrzeit, Score-Reset), über vier nativen Spielen: die Snow Globe (Szenen-Rendering originalgetreu aus dem Wasm-Modul portiert: flacher Himmel, hartkantige Formen, Modul-Palette; QMI8658 mit 125 Hz; Schnee fällt entlang der echten Schwerkraft und sammelt sich wie in einer echten Kugel: auf der bemalten Kuppel, wo die Schwerkraft ihn hineindrückt, und auf dem Glas rund um den gesamten Umfang überall sonst; nur ein kurzes Schütteln wirbelt ihn auf, gezählt über Richtungswechsel der dynamischen Beschleunigung, sodass Umdrehen der Kugel nicht mehr aufwirbelt; ES8311 Tonsynthese, FPS-Zähler auf dem Bildschirm), GYRE (der kreisförmige Shooter: Ziehen zum Steuern, Tippen oder obere Taste zum Feuern) und Genius (das Gedächtnisspiel zum Zuschauen und Wiederholen im zweifarbigen Panel des brasilianischen Spielzeugs), beide originalgetreu aus ihren Wasm-Modulen portiert mit besten Scores im NVS, und Freddy Slots (ein Spielautomat mit drei Walzen, geschrieben für diese Firmware: Tippen oder obere Taste zum Drehen, die Walzen laufen aus und stoppen von links nach rechts, drei Knochen zahlen den 100er Jackpot, jedes Paar zahlt 2, die Bank liegt im NVS und füllt sich kostenlos wieder auf, wenn sie leer ist); obere Taste in einem beliebigen Spiel 1,5 Sek. halten, um zum Launcher zurückzukehren; seit 1.5.0 bedeckt die Taschenuhr der Muse-Editionen den Launcher und die Snow Globe im Leerlauf (auf 30 Prozent gedimmt, Sleep wird blockiert, solange sie oben ist, ihre Uhr wird zur Build-Zeit gesetzt und in den Settings korrigiert); AXP2101 Power-Management: Bildschirm schläft nach 2 Minuten Leerlauf oder auf kurzes Drücken der unteren Taste, wacht per Tippen oder Taste auf, 1,5 Sek. Halten der unteren Taste schaltet aus; gleiche Partitionstabelle, nur App-Image, kein Token oder Pairing nötig | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + Live-Sprachanrufe (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voice + Avatar Sync (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

In keinem der beiden Images ist ein SDK-Token eingebacken. Vollständige
Build-Befehle, Konfigurationsprüfung und Flash-Anleitungen stehen in
`docs/`.

Flash (Windows, nur App):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flashen mit dem Web-Flasher

Beide aktuellen Editionen installieren aus dem Browser, ganz ohne
Kommandozeile:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Die Seite in Chrome oder Edge auf einem Computer öffnen. Web
   Serial funktioniert nicht in Safari, Firefox auf dem Desktop
   oder auf iOS.
2. Das Gadget per USB verbinden.
3. Auf den **Install**-Button für die gewünschte Edition klicken
   (Standard oder die Freddy Clips Edition) und den seriellen Port
   des Gadgets wählen. Der Installationsdialog zeigt die
   Build-Version; sie sollte mit dem aktuellen Release oben
   übereinstimmen.
4. Wenn der Installer fragt, ob das Gerät gelöscht werden soll,
   **nicht löschen** wählen. Der Flasher schreibt nur das
   App-Image nach 0x20000; das SDK-Token, WLAN und Muse-Pairing
   leben im NVS und überstehen einen reinen App-Flash. Löschen
   entfernt sie.
5. Wenn er fertig ist, abstecken und das Gadget booten lassen. Die
   Taschenuhr übernimmt das Display nach der Leerlauf-Verzögerung
   (standardmäßig 30 Sekunden); ihre An/Aus-, Verzögerungs- und
   Dimm-Einstellungen sind die eigenen Steuerelemente des Gadgets
   unter Settings → Display → Pocket watch.
6. Dieselbe Seite hat einen **Reset settings to defaults**-Button:
   Er spricht mit dem Gadget über USB und setzt jede Einstellung
   auf ihren Standard zurück, während Muse-Pairing, SDK-Token,
   WLAN und Passcode erhalten bleiben (Feature 002, braucht die
   aktuellen Builds).

**Zum ersten Mal, oder vollständig gelöschtes Gadget?** Dieser
Flasher ist ein Updater: Er bewahrt das SDK-Token, das bereits auf
dem Gadget ist, kann aber keines dorthin bringen. Die vollständige
Einrichtung einmal zuerst durchführen:

1. Ein SDK-Token bei [gadgets.muse.ai](https://gadgets.muse.ai)
   holen (Account, dann SDK tokens).
2. Den [offiziellen Muse-Flasher](https://facebookincubator.github.io/muse-gadget-sdk/)
   ausführen: Er flasht die Stock-Firmware und richtet das Token
   ein.
3. Das Gadget in der Muse-App pairen.
4. Für den Custom-Build und künftige Updates zu diesem Flasher
   zurückkehren.

So funktioniert es: `flasher/index.html` lädt ESP Web Tools, und
die Manifeste (`flasher/manifest.json`, `flasher/manifest-clips.json`)
verweisen auf die App-Binärdateien in `firmware/` mit Offset 131072
(0x20000), `new_install_prompt_erase` so gesetzt, dass das Löschen
eine Wahl ist, nie ein Standard. Die Manifest- und Firmware-URLs
tragen die Release-Version als Query-String (`?v=2026.12.2.11`): Die
Firmware-Dateien behalten bei jedem Release dieselben Namen, und
ohne das Versions-Tag flasht ein Browser gern das vorherige Release
aus seinem Cache. GitHub Pages stellt den Ordner bereit (`.nojekyll`
im Repo-Root hindert Pages daran, die Site zu verarbeiten).

## Was wir über den Avatar wissen (recherchiert 2026-12-02)

- Avatar-**Sync** (Quelle "My Muse") ist konstruktionsbedingt nur
  Stills: Der WebP-Loader der Firmware lehnt animierte Dateien ab
  und begrenzt Bilder auf 512 KiB (Upstream-Issue #514).
- **Avatar-Animationen** sind ein separates Upstream-Feature
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, geladen nach dem Avatar-Sync):
  Das Board spielt konvertierte Clips des Telefon-Avatars (idle,
  waking, working, making something, waiting, level-up) über
  `esp32/tools/muse/avatar_clips.py`. Clips decken die Zustände
  Sprechen, Zuhören, Streicheln, Fehler oder Aus nicht ab.
- Der **eingebaute Avatar** ist ein prozeduraler Pixel-Art-Renderer
  (`muse_pixel.c`) mit einer Animation für jeden Zustand. Upstreams
  `tools/muse/avatar.py` + `AVATAR_RECIPE.md` erlauben es einem
  Muse, diesen Renderer als eigenen Charakter neu zu zeichnen, mit
  GIF-Vorschauen pro Animation.

## Features

- **001, Taschenuhr-Ruhebildschirm** (gebaut 2026-12-02, am
  selben Tag auf dem Board bestätigt): Eine analoge Taschenuhr
  übernimmt das Display, wenn das Gadget im Leerlauf sitzt,
  gezeichnet von Rand zu Rand (das Gerät selbst ist das Gehäuse),
  römische Ziffern mit IIII bei der 4, ein roter Sekundenzeiger.
  Sie speist ihre eigene Uhr per SNTP (der WLAN-Build erhält nie
  die Zeit des Telefons), bleibt beleuchtet, solange sie oben ist
  (Auto-Sleep wird blockiert), und läuft gedimmt wie ein
  Bildschirmschoner. An/Aus, die Leerlauf-Verzögerung und die
  Dimm-Stufe sind Settings → Display → Pocket watch auf dem Gadget
  selbst. Quellen und Apply-Notizen in
  `features/pocket-watch-face/`, Design und die vollständige
  Fix-Historie in `docs/pocket-watch-face.md`, aktiviert durch
  `config/sdkconfig.pocket-watch-fragment`.
- **002, Nur-Einstellungen-Reset** (gebaut 2026-12-02): Jede
  Gadget-Einstellung zurück auf ihren Standard, während
  Muse-Pairing, SDK-Token, WLAN-Netzwerk und Passcode überleben,
  ausgelöst durch den Reset-Button der Flasher-Seite (Web Serial)
  oder `>settings.reset` auf der USB-Konsole. Design und die
  Begründung der Keep-Liste in `features/settings-reset/`.

  ![Taschenuhr-Ruhebildschirm im SDK-Simulator](assets/screenshot-pocket-watch.png)

- **Freddy, animierter Pixel-Avatar** (Experiment, 2026-12-02): der
  prozedurale Renderer neu gezeichnet als Fabios Hund: hellbraunes
  Fell, schwarze Kappe, cremefarbene Schnauze, rotes Bandana, weiße
  Earbuds, wedelnder Schwanz. Das Urteil des Besitzers: Er liest
  sich als Muse-Avatar in Hundefarben, nicht als Hund, also ist er
  **nicht** das Gesicht eines aktuellen Builds; die Clips Edition
  behält ihn nur als tiefen Fallback-Renderer für Zustände ohne
  Clip und ohne synchronisiertes Porträt. Hier aufbewahrt als
  Protokoll des Versuchs: `avatar/muse_pixel_freddy.c`, Vorschauen
  in `avatar/previews/`.

  ![Freddy Leerlauf-Animation](avatar/previews/idle.gif)

  ![Freddy in allen neun Zuständen](avatar/previews/all-states.png)

  ![Freddy auf der Face-Seite im SDK-Simulator](assets/screenshot-freddy-face.png)

  (Simulator-Aufnahme: Die digitale Uhr über Freddy wird von der
  Always-on-Home-UI des Simulators gezeichnet; der 1.75C
  WLAN-Build hat keine solche Uhr, und genau dafür ist der
  Taschenuhr-Bildschirm da.)

## Roadmap

- **Freddy's Arcade ist ein Entwicklungsprojekt** (seit
  2026-12-23): Meilensteine, Backlog und Arbeitsvereinbarungen
  leben in `docs/ROADMAP.md`. Aktuelles Release 1.5.1, das goldene
  Release (2026-12-26).
- Die Clip-Wiedergabe der Freddy Clips Edition auf der 1.75C
  bestätigen (wird gerade vom Besitzer getestet; die Standard
  Edition und die Taschenuhr-Einstellungen sind auf dem Board
  bestätigt).
- Mehr Features jenseits von Config-Flags: Dieses Repo ist ihre
  Heimat.

## Layout

- `firmware/` gebaute App-Images
- `config/` sdkconfig-Fragmente (die tatsächlichen Deltas gegenüber Upstream)
- `docs/` Build-Berichte und Feature-Designs, darunter
  `docs/GAMES-FIRMWARE.md`, die Referenz der Games-Firmware, und
  `docs/ROADMAP.md`, die Projekt-Roadmap von Freddy's Arcade
- `features/` Feature-Module und ihre SDK-Änderungen
- `avatar/` der Freddy-Pixel-Renderer und seine Vorschauen
- `games/` die Wasm-Spielmodule (GYRE, Genius, Snow Globe)
- `games-fw/` die dedizierte native Games-Firmware (Freddy's Arcade)

Upstream SDK: https://github.com/facebookincubator/muse-gadget-sdk

## Credits

- Gebaut auf Metas Open-Source
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  (Apache-2.0). Die Muse-Editionen hier sind Feature-Patches
  gegen seine Quellen; siehe die NOTICE-Datei für die vollständige
  Attribution.
- Die On-Device-Stimme der Games-Firmware nutzt
  [sanoTTS](https://github.com/ampixa/sano) von Ampixa, und ihr
  Display läuft auf der LVGL-Komponente (MIT).

**Mitwirkende werden immer genannt.** Wenn du ein Feature, einen
Fix, eine Übersetzung oder einen Feldbericht beisteuerst, steht
dein Name oder GitHub-Handle in diesem Abschnitt und in den
Release Notes der Version, die deine Arbeit ausliefert. Credit ist
hier kein Gefallen; er ist Teil des Deals.

## Verwandte Projekte

Aus demselben Haus:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  ein Website-Verzeichnis von Muse-Projekten, dieses hier
  eingeschlossen.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  Wartungsrituale, Connectors und Skills für Muse-Besitzer.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  Journey-Playlists auf Spotify, YouTube und Apple Music.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  61 Skills für kritisches Denken.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  ein MCP-Server für evidenzbasierte YouTube-Recherche.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
