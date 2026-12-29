![Bannière Muse Gadget Mods : Freddy, le Muse nommé d'après le chien de Fabio, à côté du titre du projet](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**Lire dans d'autres langues :** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Travail de firmware personnalisé pour le gadget Muse DIY de Fabio :
une carte Waveshare ESP32-S3-Touch-AMOLED-1.75C faisant tourner le
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
open source de Meta (Apache-2.0). Le firmware d'origine du flasher
web est uniquement textuel ; ce dépôt contient nos builds et, à
l'avenir, du vrai travail de fonctionnalités par-dessus le SDK.

À l'intérieur : un firmware ESP-IDF v6 pour un écran intelligent
AMOLED rond de 466x466 avec tactile capacitif, un capteur de
mouvement QMI8658, un haut-parleur et un PMU AXP2101. Un gadget
assistant vocal avec un cadran de veille en montre de poche et la
synchronisation d'avatar ; une plateforme d'applications WebAssembly
(Wasm) avec des cartouches de jeux installables ; et Freddy's
Arcade, un firmware de jeux rétro-arcade dédié avec un globe de
neige physique, un shooter circulaire dans le style de Gyruss
(GYRE), un jeu de mémoire dans le style de Simon (Genius) et une
machine à sous à trois rouleaux (Freddy Slots), le tout en LVGL
natif sur ESP32-S3, flashé depuis le navigateur avec ESP Web Tools.

> **Une remarque sur l'anthropomorphisation de l'IA :** on
> s'inquiète, à juste titre, que les assistants IA prétendent être
> des personnes. Alors nous n'avons pas rendu celui-ci plus humain.
> Nous l'avons caninisé. L'assistant de ce gadget est Freddy, un
> chien : il remue la queue, il sourit, il rapporte des réponses.
> Bon chien, pas une personne.

## Board

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain : ESP-IDF v6.0.3, cible esp32s3
- Les images d'application se flashent à `0x20000` (ota_0, 4 Mo).
  Les flashs application seule préservent le jeton SDK, le Wi-Fi
  et l'appairage stockés en NVS.

## Builds

Versions actuelles : Standard **2026.12.2.10**, édition Freddy
clips **2026.12.2.11** (toutes deux ajoutent la réinitialisation
des seuls réglages, ci-dessous), l'édition Arcade **2026.12.23.1**
(2026-12-23 : ajoute la capacité accéléromètre pour les
applications, fonctionnalité 004, pour que la cartouche Snow Globe
ressente secousses et inclinaisons. Voir
`docs/BUILD-REPORT-ARCADE.md`), et l'édition Games
**1.5.1** (2026-12-26 : un firmware de jeux dédié sans aucune pile
Muse : quatre jeux natifs, une page Settings, une voix sur
l'appareil qui commente l'action, et l'économiseur d'écran montre
de poche. Fabio a déclaré 1.5.1 version dorée le jour même ; voir
`games-fw/`). Les lignes de novembre sont les builds antérieurs,
uniquement de configuration, conservés pour référence.

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Édition Standard :** voix + cadran de veille en montre de poche (cadran sans boîtier, sa propre horloge SNTP, atténué pendant l'affichage, contrôles dans Settings → Display → Pocket watch) + réinitialisation des seuls réglages, l'avatar pixel Muse d'origine, pas de synchronisation d'avatar | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Édition Freddy clips :** tout ce que contient Standard, plus la synchronisation d'avatar (le portrait de Freddy pour les états vocaux) et ses vrais clips d'animation embarqués (les six états, pack compact de 348 Ko) avec les correctifs du pack intégré (self-bind, réserve mémoire, nouvelle tentative après échec verrouillé), pour que les clips jouent sans attendre la synchronisation d'avatar | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Édition Arcade (2026.12.23.1) :** tout ce que contient Standard, plus le système d'applications WebAssembly (`CONFIG_MUSE_WASM_APPS`, interpréteur WAMR) pour que Muse installe des jeux et des applications qui s'ouvrent depuis le lanceur du gadget, plus les capacités d'application haut-parleur (003) et accéléromètre (004) ; avatar pixel d'origine, pas de synchronisation d'avatar | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Édition Games (1.5.1, dorée) :** firmware de jeux dédié, aucune pile Muse, avec une voix sur l'appareil : depuis 1.1.0, une voix sanoTTS synthétisée sur la puce commente l'action dans chaque jeu (niveaux Settings Nano, Clear, Small ; nombres composés en direct). Elle démarre dans le lanceur Freddy's Arcade, désormais une grille de tuiles 2x2 paginée (balayer pour plus de pages, points de page, chaque tuile affiche le meilleur score ou la banque du jeu) avec une page Settings (son activé/désactivé, veille de l'écran de 30 s à 5 min ou désactivée, luminosité, qualité de voix, volume, délai de la montre de poche, heure, réinitialisation des scores), au-dessus de quatre jeux natifs : le Snow Globe (rendu de scène porté fidèlement depuis la cartouche Wasm : ciel plat, formes aux bords nets, palette de la cartouche ; QMI8658 à 125 Hz ; la neige tombe selon la gravité réelle et s'accumule comme dans un vrai globe : sur le dôme peint là où la gravité la presse, et sur le verre tout autour de la circonférence partout ailleurs ; seule une secousse rapide la remue, comptée par les inversions de direction de l'accélération dynamique, si bien que retourner le globe ne remue plus ; synthèse tonale ES8311, compteur fps à l'écran), GYRE (le shooter circulaire : glisser pour piloter, toucher ou bouton du haut pour tirer) et Genius (le jeu de mémoire à regarder et répéter, dans le panneau bicolore du jouet brésilien), tous deux portés fidèlement depuis leurs cartouches Wasm avec les meilleurs scores gardés en NVS, et Freddy Slots (une machine à sous à trois rouleaux écrite pour ce firmware : toucher ou bouton du haut pour lancer, les rouleaux ralentissent et s'arrêtent de gauche à droite, trois os paient le jackpot de 100, toute paire paie 2, la banque est gardée en NVS et se remplit gratuitement quand elle est vide) ; maintenir le bouton du haut 1,5 s dans n'importe quel jeu pour revenir au lanceur ; depuis 1.5.0, la montre de poche des éditions Muse couvre le lanceur et le Snow Globe au repos (atténuée à 30 pour cent, veille bloquée tant qu'elle est affichée, son horloge initialisée au moment du build et corrigée dans Settings) ; gestion d'alimentation AXP2101 : l'écran s'endort après 2 minutes d'inactivité ou sur une courte pression du bouton du bas, se réveille par un toucher ou un bouton, un maintien de 1,5 s du bouton du bas éteint l'appareil ; même table de partitions, image d'application seule, aucun jeton ni appairage requis | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + appels vocaux en direct (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voice + avatar sync (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

Aucun jeton SDK n'est intégré à l'une ou l'autre image. Les
commandes de build complètes, la vérification de configuration et
les instructions de flash sont dans `docs/`.

Flash (Windows, application seule) :

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flashage avec le flasher web

Les deux éditions actuelles s'installent depuis le navigateur,
sans ligne de commande :

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Ouvrez la page dans Chrome ou Edge sur un ordinateur. Web
   Serial ne fonctionne pas dans Safari, Firefox sur ordinateur,
   ni sur iOS.
2. Connectez le gadget par USB.
3. Cliquez sur le bouton **Install** de l'édition voulue (Standard,
   ou l'édition Freddy clips) et choisissez le port série du
   gadget. La boîte de dialogue d'installation affiche la version
   du build ; elle doit correspondre à la version actuelle
   ci-dessus.
4. Quand l'installateur demande s'il faut effacer l'appareil,
   choisissez **ne pas effacer**. Le flasher n'écrit que l'image
   d'application à 0x20000 ; le jeton SDK, le Wi-Fi et l'appairage
   Muse vivent en NVS et survivent à un flash application seule.
   L'effacement les supprime.
5. Quand c'est terminé, débranchez et laissez le gadget démarrer.
   La montre de poche prend l'écran après le délai d'inactivité
   (30 secondes par défaut) ; ses contrôles d'activation, de délai
   et de niveau d'atténuation sont ceux du gadget lui-même, dans
   Settings → Display → Pocket watch.
6. La même page a un bouton **Reset settings to defaults** : il
   parle au gadget par USB et remet chaque réglage à sa valeur par
   défaut tout en conservant l'appairage Muse, le jeton SDK, le
   Wi-Fi et le code d'accès (fonctionnalité 002, nécessite les
   builds actuels).

**Première fois, ou gadget entièrement effacé ?** Ce flasher est
un outil de mise à jour : il préserve le jeton SDK déjà présent
sur le gadget, mais ne peut pas en mettre un. Faites d'abord
l'installation complète, une fois :

1. Obtenez un jeton SDK sur [gadgets.muse.ai](https://gadgets.muse.ai)
   (Account, puis SDK tokens).
2. Lancez le [flasher Muse officiel](https://facebookincubator.github.io/muse-gadget-sdk/) :
   il flashe le firmware d'origine et provisionne votre jeton.
3. Appairez le gadget dans l'application Muse.
4. Revenez à ce flasher pour le build personnalisé et les mises à
   jour futures.

Comment ça marche : `flasher/index.html` charge ESP Web Tools et
les manifestes (`flasher/manifest.json`, `flasher/manifest-clips.json`)
le dirigent vers les binaires d'application dans `firmware/` avec
l'offset 131072 (0x20000), `new_install_prompt_erase` réglé pour
que l'effacement soit un choix, jamais un défaut. Les URL des
manifestes et des firmwares portent la version de la release en
chaîne de requête (`?v=2026.12.2.11`) : les fichiers firmware
gardent les mêmes noms à chaque release, et sans l'étiquette de
version, un navigateur flashe volontiers la release précédente
depuis son cache. GitHub Pages sert le dossier (`.nojekyll` à la
racine du dépôt empêche Pages de traiter le site).

## Ce que nous savons de l'avatar (recherché le 2026-12-02)

- La **synchronisation** d'avatar (source « My Muse ») est par
  conception limitée aux images fixes : le chargeur WebP du
  firmware rejette les fichiers animés et plafonne les images à
  512 KiB (issue amont #514).
- Les **animations d'avatar** sont une fonctionnalité amont
  distincte (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, chargée après la
  synchronisation d'avatar) : la carte joue des clips convertis
  de l'avatar du téléphone (idle, waking, working, making
  something, waiting, level-up) via
  `esp32/tools/muse/avatar_clips.py`. Les clips ne couvrent pas
  les états parler, écouter, caresser, erreur ou éteint.
- L'**avatar intégré** est un moteur de rendu pixel art procédural
  (`muse_pixel.c`) avec une animation pour chaque état.
  `tools/muse/avatar.py` + `AVATAR_RECIPE.md` en amont permettent
  à un Muse de redessiner ce moteur en personnage personnalisé,
  avec des aperçus GIF par animation.

## Fonctionnalités

- **001, cadran de veille en montre de poche** (construit le
  2026-12-02, confirmé sur la carte le même jour) : une montre de
  poche analogique prend l'écran quand le gadget reste inactif,
  dessinée bord à bord (l'appareil lui-même est le boîtier),
  chiffres romains avec IIII à la place du 4, une aiguille des
  secondes rouge. Elle alimente sa propre horloge par SNTP (le
  build Wi-Fi ne reçoit jamais l'heure du téléphone), reste
  allumée tant qu'elle est affichée (la veille automatique est
  bloquée) et fonctionne atténuée comme un économiseur d'écran.
  Activation, délai d'inactivité et niveau d'atténuation sont
  dans Settings → Display → Pocket watch sur le gadget lui-même.
  Sources et notes d'application dans `features/pocket-watch-face/`,
  conception et historique complet des correctifs dans
  `docs/pocket-watch-face.md`, activé par
  `config/sdkconfig.pocket-watch-fragment`.
- **002, réinitialisation des seuls réglages** (construit le
  2026-12-02) : chaque réglage du gadget revient à sa valeur par
  défaut pendant que l'appairage Muse, le jeton SDK, le réseau
  Wi-Fi et le code d'accès survivent, déclenchée par le bouton
  Reset de la page du flasher (Web Serial) ou par
  `>settings.reset` sur la console USB. Conception et raisonnement
  de la liste de conservation dans `features/settings-reset/`.

  ![Cadran de veille en montre de poche dans le simulateur du SDK](assets/screenshot-pocket-watch.png)

- **Freddy, avatar pixel animé** (expérience, 2026-12-02) : le
  moteur de rendu procédural redessiné en chien de Fabio : pelage
  fauve, casquette noire, museau crème, bandana rouge, écouteurs
  blancs, queue qui remue. Le verdict du propriétaire : il se lit
  comme un avatar Muse aux couleurs de chien, pas comme un chien,
  donc il n'est **pas** le visage d'un build actuel ; l'édition
  clips le garde uniquement comme moteur de rendu de dernier
  recours pour les états sans clip ni portrait synchronisé.
  Conservé ici comme trace de la tentative :
  `avatar/muse_pixel_freddy.c`, aperçus dans `avatar/previews/`.

  ![Animation de repos de Freddy](avatar/previews/idle.gif)

  ![Freddy dans les neuf états](avatar/previews/all-states.png)

  ![Freddy sur la page du visage dans le simulateur du SDK](assets/screenshot-freddy-face.png)

  (Photo du simulateur : l'horloge numérique au-dessus de Freddy
  est dessinée par l'interface d'accueil toujours active du
  simulateur ; le build Wi-Fi 1.75C n'a pas d'horloge de ce type,
  et c'est exactement à cela que sert le cadran montre de poche.)

## Roadmap

- **Freddy's Arcade est un projet de développement** (depuis le
  2026-12-23) : les jalons, le backlog et les accords de travail
  vivent dans `docs/ROADMAP.md`. Version actuelle 1.5.1, la
  version dorée (2026-12-26).
- Confirmer la lecture des clips de l'édition Freddy clips sur la
  1.75C (en test par le propriétaire actuellement ; l'édition
  Standard et les réglages de la montre de poche sont confirmés
  sur la carte).
- Davantage de fonctionnalités au-delà des drapeaux de
  configuration : ce dépôt est leur maison.

## Layout

- `firmware/` images d'application construites
- `config/` fragments sdkconfig (les deltas réels par rapport à l'amont)
- `docs/` rapports de build et conceptions de fonctionnalités, dont
  `docs/GAMES-FIRMWARE.md`, la référence du firmware de jeux, et
  `docs/ROADMAP.md`, la roadmap du projet Freddy's Arcade
- `features/` modules de fonctionnalités et leurs changements au SDK
- `avatar/` le moteur de rendu pixel de Freddy et ses aperçus
- `games/` les cartouches de jeux Wasm (GYRE, Genius, Snow Globe)
- `games-fw/` le firmware de jeux natif dédié (Freddy's Arcade)

Upstream SDK : https://github.com/facebookincubator/muse-gadget-sdk

## Crédits

- Construit sur le
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  open source de Meta (Apache-2.0). Les éditions Muse ici sont
  des correctifs de fonctionnalités appliqués à ses sources ; voir
  le fichier NOTICE pour l'attribution complète.
- La voix sur l'appareil du firmware de jeux utilise
  [sanoTTS](https://github.com/ampixa/sano) d'Ampixa, et son
  écran fonctionne sur le composant LVGL (MIT).

**Les contributeurs sont toujours crédités.** Si vous contribuez
une fonctionnalité, un correctif, une traduction ou un rapport de
terrain, votre nom ou votre identifiant GitHub figure dans cette
section et dans les notes de version de la release qui livre votre
travail. Le crédit n'est pas une faveur ici ; il fait partie du
contrat.

## Projets liés

De la même maison :

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/) :
  un annuaire web de projets Muse, celui-ci inclus.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox) :
  rituels de maintenance, connecteurs et skills pour les
  propriétaires de Muse.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj) :
  des playlists voyage sur Spotify, YouTube et Apple Music.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse) :
  61 skills de pensée critique.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools) :
  un serveur MCP pour la recherche YouTube fondée sur les preuves.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
