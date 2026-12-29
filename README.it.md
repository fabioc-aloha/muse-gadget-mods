![Banner di Muse Gadget Mods: Freddy, il Muse che prende il nome dal cane di Fabio, accanto al titolo del progetto](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**Leggi in altre lingue:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Lavoro di firmware personalizzato per il gadget Muse fai-da-te di Fabio: una scheda Waveshare
ESP32-S3-Touch-AMOLED-1.75C che esegue il
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
open source di Meta (Apache-2.0). Il firmware stock del web flasher è solo testuale; questa repo
contiene le nostre build e, da qui in avanti, il vero lavoro sulle funzionalità sopra l'SDK.

All'interno: firmware ESP-IDF v6 per un display smart AMOLED rotondo da 466x466 con touch capacitivo, un sensore di movimento QMI8658, un altoparlante
e un PMU AXP2101. Un gadget assistente vocale con quadrante da orologio da tasca
inattivo e sincronizzazione dell'avatar; una piattaforma di app WebAssembly (Wasm) con
cartucce di gioco installabili; e Freddy's Arcade, un firmware dedicato
ai giochi retro arcade con una palla di neve fisica, uno
sparattutto circolare in stile Gyruss (GYRE), un gioco di memoria in stile Simon
(Genius) e una slot machine a tre rulli (Freddy Slots), tutto
LVGL nativo su ESP32-S3, flashato dal browser con ESP Web
Tools.

> **Una nota sull'antropomorfizzazione dell'IA:** le persone si preoccupano, a ragione, degli
> assistenti IA che fingono di essere persone. Quindi non abbiamo reso questo
> più umano. Lo abbiamo caninizzato. L'assistente su questo gadget è Freddy,
> un cane: scodinzola, sorride, riporta le risposte. Bravo ragazzo, non una persona.

## Scheda

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- Le immagini app vengono flashate a `0x20000` (ota_0, 4 MB). I flash solo app preservano
  il token SDK, il Wi-Fi e l'abbinamento memorizzati in NVS.

## Build

Versioni attuali: Standard **2026.12.2.10**, edizione Freddy
clips **2026.12.2.11** (entrambe aggiungono il reset delle sole impostazioni,
sotto), l'edizione Arcade **2026.12.23.1** (2026-12-23: aggiunge la
capacità accelerometro per le app, funzionalità 004, così la cartuccia Snow Globe
può percepire scosse e inclinazioni. Vedi
`docs/BUILD-REPORT-ARCADE.md`), e l'edizione Games
**1.5.1** (2026-12-26: un firmware dedicato ai giochi senza
alcuno stack Muse: quattro giochi nativi, una pagina Impostazioni, una
voce sul dispositivo che commenta l'azione, e l'orologio da tasca
come screen saver. Fabio ha dichiarato la 1.5.1 la release golden lo
stesso giorno; vedi `games-fw/`). Le righe di novembre sono le build precedenti, solo configurazione,
conservate come riferimento.

| File | Funzionalità | Dimensione | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Edizione Standard:** voce + quadrante da orologio da tasca inattivo (quadrante senza cassa, orologio SNTP proprio, attenuato mentre è attivo, controlli in Impostazioni → Display → Orologio da tasca) + reset delle sole impostazioni, il normale avatar pixel stock di Muse, nessuna sincronizzazione dell'avatar | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Edizione Freddy clips:** tutto quello della Standard, più la sincronizzazione dell'avatar (il ritratto di Freddy per gli stati vocali) e le sue vere clip di animazione incorporate (tutti e sei gli stati, pacchetto snello da 348 KB) con le patch del pacchetto integrato (self-bind, riserva di memoria, retry con latch degli errori), così le clip partono senza aspettare la sincronizzazione dell'avatar | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Edizione Arcade (2026.12.23.1):** tutto quello della Standard, più il sistema di app WebAssembly (`CONFIG_MUSE_WASM_APPS`, interprete WAMR) così Muse può installare giochi e app che si aprono dal launcher del gadget, più le capacità app altoparlante (003) e accelerometro (004); avatar pixel stock, nessuna sincronizzazione dell'avatar | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Edizione Games (1.5.1, golden):** firmware dedicato ai giochi, nessuno stack Muse, con una voce sul dispositivo: dalla 1.1.0 una voce sanoTTS sintetizzata sul chip commenta l'azione in ogni gioco (livelli Impostazioni Nano, Clear, Small; numeri composti in tempo reale). Si avvia nel launcher di Freddy's Arcade, ora una griglia di riquadri 2x2 a pagine (scorri per altre pagine, puntini di pagina, ogni riquadro mostra il miglior punteggio o il banco del gioco) con una pagina Impostazioni (audio on/off, spegnimento schermo da 30 sec a 5 min o mai, luminosità, qualità della voce, volume, ritardo dell'orologio da tasca, ora dell'orologio, reset dei punteggi), sopra quattro giochi nativi: lo Snow Globe (rendering della scena portato fedelmente dalla cartuccia Wasm: cielo piatto, forme dai bordi netti, palette della cartuccia; QMI8658 a 125 Hz; la neve cade seguendo la gravità reale e si accumula come in una palla vera: sulla cupola dipinta dove la gravità la preme, e sul vetro lungo tutta la circonferenza ovunque altrove; solo una scossa rapida la smuove, contata dalle inversioni di direzione dell'accelerazione dinamica, così capovolgere la palla non la smuove più; sintetizzatore di toni ES8311, contatore fps su schermo), GYRE (lo sparatutto circolare: trascina per sterzare, tocca o premi il pulsante superiore per sparare) e Genius (il gioco di memoria guarda e ripeti nel pannello bicolore del giocattolo brasiliano), entrambi portati fedelmente dalle loro cartucce Wasm con i migliori punteggi conservati in NVS, e Freddy Slots (una slot machine a tre rulli scritta per questo firmware: tocca o premi il pulsante superiore per girare, i rulli rallentano e si fermano da sinistra a destra, tre ossi pagano il jackpot di 100, qualsiasi coppia paga 2, il banco è conservato in NVS e si ricarica gratis quando è vuoto); tieni premuto il pulsante superiore per 1,5 s in qualsiasi gioco per tornare al launcher; dalla 1.5.0 l'orologio da tasca delle edizioni Muse copre il launcher e lo Snow Globe quando inattivi (attenuato al 30 percento, sospensione vietata mentre è attivo, il suo orologio è inizializzato al momento della build e corretto nelle Impostazioni); gestione dell'alimentazione AXP2101: lo schermo si spegne dopo 2 minuti di inattività o con una breve pressione del pulsante inferiore, si risveglia con un tocco o un pulsante, una pressione di 1,5 s del pulsante inferiore spegne; stessa tabella delle partizioni, solo immagine app, nessun token o abbinamento necessario | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + chiamate vocali in tempo reale (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voce + sincronizzazione dell'avatar (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

Nessun token SDK è integrato in nessuna delle due immagini. Comandi di build completi, verifica
della configurazione e istruzioni di flash sono in `docs/`.

Flash (Windows, solo app):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flash dal web flasher

Entrambe le edizioni attuali si installano dal browser, senza riga di comando:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Apri la pagina in Chrome o Edge su un computer. Web Serial non
   funziona in Safari, in Firefox su desktop o su iOS.
2. Collega il gadget via USB.
3. Fai clic sul pulsante **Install** per l'edizione che vuoi (Standard,
   o l'edizione Freddy clips) e scegli la porta seriale del gadget.
   La finestra di installazione mostra la versione della build; dovrebbe corrispondere alla
   versione attuale sopra.
4. Quando il programma di installazione chiede se cancellare il dispositivo, scegli
   **do not erase**. Il flasher scrive solo l'immagine app a
   0x20000; il token SDK, il Wi-Fi e l'abbinamento Muse vivono in NVS e
   sopravvivono a un flash solo app. Cancellare li elimina.
5. Quando ha finito, scollega e lascia avviare il gadget. L'orologio da
   tasca prende il quadrante dopo il ritardo di inattività (30 secondi per
   impostazione predefinita); i suoi controlli on/off, ritardo e livello di attenuazione sono le
   Impostazioni → Display → Orologio da tasca del gadget stesso.
6. La stessa pagina ha un pulsante **Reset settings to defaults**: 
   comunica con il gadget via USB e riporta ogni impostazione al suo
   valore predefinito mantenendo l'abbinamento Muse, il token SDK, il Wi-Fi e
   il passcode (funzionalità 002, richiede le build attuali).

**Prima volta, o gadget completamente cancellato?** Questo flasher è un aggiornatore:
preserva il token SDK già presente sul gadget, ma non può metterne
uno. Fai prima una volta la configurazione completa:

1. Ottieni un token SDK su [gadgets.muse.ai](https://gadgets.muse.ai)
   (Account, poi SDK tokens).
2. Esegui il [flasher ufficiale di Muse](https://facebookincubator.github.io/muse-gadget-sdk/):
   flasha il firmware stock e provisiona il tuo token.
3. Abbina il gadget nell'app Muse.
4. Torna a questo flasher per la build personalizzata e gli aggiornamenti futuri.

Come funziona: `flasher/index.html` carica ESP Web Tools e i
manifest (`flasher/manifest.json`, `flasher/manifest-clips.json`)
lo puntano ai binari app in `firmware/` con offset 131072
(0x20000), `new_install_prompt_erase` impostato così la cancellazione è una scelta,
mai un'impostazione predefinita. Gli URL del manifest e del firmware portano la
versione come stringa di query (`?v=2026.12.2.11`): i file del firmware
mantengono gli stessi nomi a ogni release, e senza il tag della versione un
browser flasha volentieri la release precedente dalla sua cache.
GitHub Pages serve la cartella (`.nojekyll` nella radice della repo impedisce a
Pages di elaborare il sito).

## Cosa sappiamo dell'avatar (ricerca del 2026-12-02)

- La **sincronizzazione** dell'avatar (sorgente "My Muse") è per design solo immagini statiche: il
  loader WebP del firmware rifiuta i file animati e limita le immagini a
  512 KiB (issue upstream #514).
- Le **animazioni dell'avatar** sono una funzionalità upstream separata
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, caricata dopo la sincronizzazione dell'avatar): la
  scheda riproduce clip convertite dell'avatar del telefono (inattivo, risveglio,
  al lavoro, sta creando qualcosa, in attesa, level-up) tramite
  `esp32/tools/muse/avatar_clips.py`. Le clip non coprono gli stati parlare,
  ascoltare, coccole, errore o spento.
- L'**avatar integrato** è un renderer pixel-art procedurale
  (`muse_pixel.c`) con un'animazione per ogni stato. `tools/muse/avatar.py` + `AVATAR_RECIPE.md` di upstream permettono a un Muse di ridisegnare quel
  renderer come un personaggio personalizzato, con anteprime GIF per animazione.

## Funzionalità

- **001, quadrante da orologio da tasca inattivo** (build del 2026-12-02, confermata sulla
  scheda lo stesso giorno): un orologio da tasca analogico prende il quadrante
  quando il gadget resta inattivo, disegnato da bordo a bordo (il dispositivo stesso
  è la cassa), numeri romani con IIII al 4, una lancetta dei secondi rossa. Alimenta il proprio orologio via SNTP (la build Wi-Fi non
  riceve mai l'ora del telefono), resta acceso mentre è attivo (la sospensione automatica
  è vietata), e funziona attenuato come uno screen saver. On/off, il
  ritardo di inattività e il livello di attenuazione sono Impostazioni → Display → Orologio da tasca
  sul gadget stesso. Sorgenti e note di applicazione in
  `features/pocket-watch-face/`, design e cronologia completa delle correzioni in
  `docs/pocket-watch-face.md`, abilitata da
  `config/sdkconfig.pocket-watch-fragment`.
- **002, reset delle sole impostazioni** (build del 2026-12-02): ogni
  impostazione del gadget torna al suo valore predefinito mentre l'abbinamento Muse, il token SDK,
  la rete Wi-Fi e il passcode sopravvivono, attivato dal pulsante
  Reset della pagina del flasher (Web Serial) o da `>settings.reset` sulla
  console USB. Design e ragionamento sulla lista di cosa conservare in
  `features/settings-reset/`.

  ![Quadrante da orologio da tasca inattivo nel simulatore SDK](assets/screenshot-pocket-watch.png)

- **Freddy, avatar pixel animato** (esperimento, 2026-12-02): il
  renderer procedurale ridisegnato come il cane di Fabio: pelo marrone chiaro, berretto nero,
  muso crema, bandana rossa, auricolari bianchi, coda che scodinzola. Il
  verdetto del proprietario: si legge come un avatar Muse con i colori di un cane, non
  come un cane, quindi **non** è il volto di nessuna build attuale; l'edizione
  clips lo conserva solo come renderer di riserva profondo per gli
  stati senza clip e senza ritratto sincronizzato. Conservato qui come
  testimonianza del tentativo: `avatar/muse_pixel_freddy.c`, anteprime in
  `avatar/previews/`.

  ![Animazione di Freddy inattivo](avatar/previews/idle.gif)

  ![Freddy in tutti e nove gli stati](avatar/previews/all-states.png)

  ![Freddy sulla pagina del quadrante nel simulatore SDK](assets/screenshot-freddy-face.png)

  (Foto del simulatore: l'orologio digitale sopra Freddy è disegnato dalla
  interfaccia home sempre attiva del simulatore; la build Wi-Fi 1.75C non ha un
  orologio simile, ed è per questo che esiste il quadrante da orologio da tasca.)

## Roadmap

- **Freddy's Arcade è un progetto di sviluppo** (dal
  2026-12-23): milestone, backlog e accordi di lavoro vivono
  in `docs/ROADMAP.md`. Release attuale 1.5.1, la release
  golden (2026-12-26).
- Confermare la riproduzione delle clip dell'edizione Freddy clips sulla 1.75C
  (in test da parte del proprietario ora; l'edizione Standard e le
  impostazioni dell'orologio da tasca sono confermate sulla scheda).
- Altre funzionalità oltre i flag di configurazione: questa repo è la loro casa.

## Struttura

- `firmware/` immagini app compilate
- `config/` frammenti sdkconfig (le vere differenze rispetto a upstream)
- `docs/` report di build e design delle funzionalità, inclusi
  `docs/GAMES-FIRMWARE.md`, il riferimento del firmware giochi, e
  `docs/ROADMAP.md`, la roadmap del progetto Freddy's Arcade
- `features/` moduli delle funzionalità e le loro modifiche all'SDK
- `avatar/` il renderer pixel di Freddy e le sue anteprime
- `games/` le cartucce di gioco Wasm (GYRE, Genius, Snow Globe)
- `games-fw/` il firmware giochi nativo dedicato (Freddy's Arcade)

SDK upstream: https://github.com/facebookincubator/muse-gadget-sdk

## Crediti

- Costruito sull'open source di Meta
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  (Apache-2.0). Le edizioni Muse qui sono patch di funzionalità
  sui suoi sorgenti; vedi il file NOTICE per l'attribuzione
  completa.
- La voce sul dispositivo del firmware giochi usa
  [sanoTTS](https://github.com/ampixa/sano) di Ampixa, e il suo
  display funziona sul componente LVGL (MIT).

**I contributori vengono accreditati, sempre.** Se contribuisci con una
funzionalità, una correzione, una traduzione o un resoconto dal campo, il tuo nome o
handle GitHub va in questa sezione e nelle note di release
della versione che pubblica il tuo lavoro. Il credito non è un favore
qui; fa parte dell'accordo.

## Progetti correlati

Dalla stessa casa:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  un sito directory dei progetti Muse, questo incluso.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  rituali di manutenzione, connettori e skill per i proprietari di Muse.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  playlist a percorso su Spotify, YouTube e Apple Music.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  61 skill di pensiero critico.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  un server MCP per la ricerca su YouTube basata sulle prove.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
