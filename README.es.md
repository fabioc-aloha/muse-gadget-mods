![Muse Gadget Mods banner: Freddy, the Muse named after Fabio's dog, beside the project title](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**Leer en otros idiomas:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Trabajo de firmware personalizado para el gadget Muse casero de
Fabio: una placa Waveshare ESP32-S3-Touch-AMOLED-1.75C con el
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
de código abierto de Meta (Apache-2.0). El firmware de serie del
flasher web es solo de texto; este repositorio guarda nuestras
compilaciones y, de aquí en adelante, trabajo real de funciones
sobre el SDK.

Por dentro: firmware ESP-IDF v6 para una pantalla inteligente
AMOLED redonda de 466x466 con tacto capacitivo, un sensor de
movimiento QMI8658, un altavoz y un PMU AXP2101. Un gadget
asistente de voz con cara de reloj de bolsillo en reposo y
sincronización de avatar; una plataforma de apps WebAssembly
(Wasm) con cartuchos de juegos instalables; y Freddy's Arcade,
un firmware dedicado de juegos retro arcade con una bola de
nieve con física, un shooter circular estilo Gyruss (GYRE), un
juego de memoria estilo Simon (Genius) y una tragamonedas de
tres rodillos (Freddy Slots), todo LVGL nativo en ESP32-S3,
flasheado desde el navegador con ESP Web Tools.

> **Una nota sobre antropomorfizar la IA:** A la gente le preocupa,
> con razón, que los asistentes de IA finjan ser personas. Así que
> no hicimos este más humano. Lo perrizamos. El asistente de este
> gadget es Freddy, un perro: mueve la cola, sonríe, trae las
> respuestas. Buen chico, no una persona.

## Placa

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- Las imágenes de app se flashean en `0x20000` (ota_0, 4 MB). Los
  flasheos solo de app conservan el token del SDK, el Wi-Fi y el
  emparejamiento guardados en NVS.

## Compilaciones

Versiones actuales: Standard **2026.12.2.10**, edición Freddy
clips **2026.12.2.11** (ambas añaden el restablecimiento solo de
ajustes, más abajo), la edición Arcade **2026.12.23.1**
(2026-12-23: añade la capacidad de acelerómetro para apps,
función 004, para que el cartucho Snow Globe pueda sentir
sacudidas e inclinaciones. Ver `docs/BUILD-REPORT-ARCADE.md`), y
la edición Games **1.5.1** (2026-12-26: un firmware de juegos
dedicado, sin ninguna pila Muse: cuatro juegos nativos, una
página de Settings, una voz en el dispositivo que narra la
acción, y el salvapantallas del reloj de bolsillo. Fabio declaró
1.5.1 la versión dorada ese mismo día; ver `games-fw/`). Las
filas de noviembre son las compilaciones anteriores, solo de
configuración, conservadas como referencia.

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Edición Standard:** voz + cara de reloj de bolsillo en reposo (esfera sin caja, su propio reloj SNTP, atenuada mientras está visible, controles en Settings → Display → Pocket watch) + restablecimiento solo de ajustes, el avatar pixelado Muse de serie habitual, sin sincronización de avatar | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Edición Freddy clips:** todo lo de Standard, más sincronización de avatar (el retrato de Freddy para los estados de voz) y sus clips de animación reales incrustados (los seis estados, paquete compacto de 348 KB) con los parches del paquete integrado (autovinculación, reserva de memoria, reintento con bloqueo tras fallo), para que los clips se reproduzcan sin esperar la sincronización de avatar | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Edición Arcade (2026.12.23.1):** todo lo de Standard, más el sistema de apps WebAssembly (`CONFIG_MUSE_WASM_APPS`, intérprete WAMR) para que Muse pueda instalar juegos y apps que se abren desde el launcher del gadget, más las capacidades de app de altavoz (003) y acelerómetro (004); avatar pixelado de serie, sin sincronización de avatar | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Edición Games (1.5.1, dorada):** firmware de juegos dedicado, sin pila Muse, con una voz en el dispositivo: desde 1.1.0 una voz sanoTTS sintetizada en el chip narra la acción en cada juego (niveles de Settings Nano, Clear, Small; números compuestos en vivo). Arranca en el launcher de Freddy's Arcade, ahora una cuadrícula de mosaicos 2x2 paginada (desliza para más páginas, puntos de página, cada mosaico muestra la mejor puntuación o la banca del juego) con una página de Settings (sonido activado/desactivado, reposo de pantalla de 30 segundos a 5 minutos o desactivado, brillo, calidad de voz, volumen, retardo del reloj de bolsillo, hora del reloj, restablecimiento de puntuaciones), sobre cuatro juegos nativos: el Snow Globe (renderizado de escena trasladado fielmente del cartucho Wasm: cielo plano, formas de bordes duros, paleta del cartucho; QMI8658 a 125 Hz; la nieve cae siguiendo la gravedad real y se acumula como en una bola de verdad: sobre la cúpula pintada donde la gravedad la presiona, y sobre el cristal en todo el contorno de la circunferencia en todas las demás partes; solo una sacudida rápida la remueve, contada por las inversiones de dirección de la aceleración dinámica, de modo que dar la vuelta a la bola ya no la remueve; sintetizador de tonos ES8311, contador de fps en pantalla), GYRE (el shooter circular: arrastra para dirigir, toca o pulsa el botón superior para disparar) y Genius (el juego de memoria de mirar y repetir en el panel bitono del juguete brasileño), ambos trasladados fielmente de sus cartuchos Wasm con las mejores puntuaciones guardadas en NVS, y Freddy Slots (una tragamonedas de tres rodillos escrita para este firmware: toca o pulsa el botón superior para girar, los rodillos desaceleran y se detienen de izquierda a derecha, tres huesos pagan el jackpot de 100, cualquier pareja paga 2, la banca se guarda en NVS y se recarga gratis cuando se vacía); mantén pulsado el botón superior 1.5 s en cualquier juego para volver al launcher; desde 1.5.0 el reloj de bolsillo de las ediciones Muse cubre el launcher y el Snow Globe cuando está en reposo (atenuado al 30 por ciento, reposo vetado mientras está visible, su reloj sembrado en tiempo de compilación y corregido en Settings); gestión de energía AXP2101: la pantalla entra en reposo tras 2 minutos sin uso o con una pulsación corta del botón inferior, despierta con un toque o un botón, mantener el botón inferior 1.5 s apaga el dispositivo; misma tabla de particiones, solo imagen de app, no necesita token ni emparejamiento | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | De serie + llamadas de voz en vivo (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voz + sincronización de avatar (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

Ninguna imagen lleva un token del SDK integrado. Los comandos de
compilación completos, la verificación de configuración y las
instrucciones de flasheo están en `docs/`.

Flasheo (Windows, solo app):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flasheo con el flasher web

Ambas ediciones actuales se instalan desde el navegador, sin línea
de comandos:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Abre la página en Chrome o Edge en un ordenador. Web Serial no
   funciona en Safari, en Firefox de escritorio ni en iOS.
2. Conecta el gadget por USB.
3. Haz clic en el botón **Install** de la edición que quieras
   (Standard, o la edición Freddy clips) y elige el puerto serie
   del gadget. El diálogo de instalación muestra la versión de
   compilación; debería coincidir con la versión actual de arriba.
4. Cuando el instalador pregunte si quieres borrar el dispositivo,
   elige **no borrar**. El flasher escribe solo la imagen de app
   en 0x20000; el token del SDK, el Wi-Fi y el emparejamiento Muse
   viven en NVS y sobreviven a un flasheo solo de app. Borrar los
   elimina.
5. Cuando termine, desenchufa y deja que el gadget arranque. El
   reloj de bolsillo toma la cara tras el retardo de reposo
   (30 segundos por defecto); su encendido/apagado, retardo y
   nivel de atenuación son los controles del propio gadget en
   Settings → Display → Pocket watch.
6. La misma página tiene un botón **Reset settings to defaults**:
   se comunica con el gadget por USB y devuelve cada ajuste a su
   valor por defecto manteniendo el emparejamiento Muse, el token
   del SDK, el Wi-Fi y el código de acceso (función 002, necesita
   las compilaciones actuales).

**¿Primera vez, o gadget totalmente borrado?** Este flasher es un
actualizador: conserva el token del SDK que ya está en el gadget,
pero no puede poner uno ahí. Haz la configuración completa una
vez, primero:

1. Obtén un token del SDK en [gadgets.muse.ai](https://gadgets.muse.ai)
   (Account, luego SDK tokens).
2. Ejecuta el [flasher oficial de Muse](https://facebookincubator.github.io/muse-gadget-sdk/):
   flashea el firmware de serie y aprovisiona tu token.
3. Empareja el gadget en la app de Muse.
4. Vuelve a este flasher para la compilación personalizada y las
   actualizaciones futuras.

Cómo funciona: `flasher/index.html` carga ESP Web Tools y los
manifiestos (`flasher/manifest.json`, `flasher/manifest-clips.json`)
lo apuntan a los binarios de app en `firmware/` con desplazamiento
131072 (0x20000), `new_install_prompt_erase` configurado para que
el borrado sea una elección, nunca un valor por defecto. Las URL
del manifiesto y del firmware llevan la versión de la release como
cadena de consulta (`?v=2026.12.2.11`): los archivos de firmware
conservan los mismos nombres en cada release, y sin la etiqueta de
versión un navegador flashea sin problema la release anterior desde
su caché. GitHub Pages sirve la carpeta (`.nojekyll` en la raíz del
repositorio evita que Pages procese el sitio).

## Lo que sabemos del avatar (investigado el 2026-12-02)

- La **sincronización** de avatar (fuente "My Muse") es solo de
  imágenes fijas por diseño: el cargador WebP del firmware rechaza
  los archivos animados y limita las imágenes a 512 KiB (issue
  upstream #514).
- Las **animaciones de avatar** son una función upstream separada
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, cargada después de la
  sincronización de avatar): la placa reproduce clips convertidos
  del avatar del teléfono (reposo, despertar, trabajando, haciendo
  algo, esperando, subida de nivel) mediante
  `esp32/tools/muse/avatar_clips.py`. Los clips no cubren los
  estados hablando, escuchando, acariciando, error ni apagado.
- El **avatar integrado** es un renderizador pixel-art procedural
  (`muse_pixel.c`) con una animación para cada estado. El
  `tools/muse/avatar.py` + `AVATAR_RECIPE.md` de upstream permiten
  a un Muse redibujar ese renderizador como un personaje
  personalizado, con previsualizaciones GIF por animación.

## Funciones

- **001, cara de reloj de bolsillo en reposo** (compilada el
  2026-12-02, confirmada en la placa el mismo día): un reloj de
  bolsillo analógico toma la cara cuando el gadget queda en
  reposo, dibujado de borde a borde (el propio dispositivo es la
  caja), números romanos con IIII en el 4, una manecilla de
  segundos roja. Alimenta su propio reloj por SNTP (la compilación
  Wi-Fi nunca recibe la hora del teléfono), se mantiene encendido
  mientras está visible (el reposo automático está vetado), y se
  ejecuta atenuado como un salvapantallas. Encendido/apagado, el
  retardo de reposo y el nivel de atenuación son Settings →
  Display → Pocket watch en el propio gadget. Fuentes y notas de
  aplicación en `features/pocket-watch-face/`, diseño y el
  historial completo de correcciones en
  `docs/pocket-watch-face.md`, activado por
  `config/sdkconfig.pocket-watch-fragment`.
- **002, restablecimiento solo de ajustes** (compilada el
  2026-12-02): cada ajuste del gadget vuelve a su valor por
  defecto mientras el emparejamiento Muse, el token del SDK, la
  red Wi-Fi y el código de acceso sobreviven, activado por el
  botón Reset de la página del flasher (Web Serial) o por
  `>settings.reset` en la consola USB. Diseño y el razonamiento de
  la lista de conservación en `features/settings-reset/`.

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, avatar pixelado animado** (experimento, 2026-12-02):
  el renderizador procedural redibujado como el perro de Fabio:
  pelaje marrón claro, gorra negra, hocico crema, pañuelo rojo,
  auriculares blancos, cola que se mueve. El veredicto del dueño:
  se lee como un avatar de Muse con colores de perro, no como un
  perro, así que **no** es la cara de ninguna compilación actual;
  la edición clips lo conserva solo como el renderizador de
  respaldo profundo para los estados sin clip y sin retrato
  sincronizado. Se guarda aquí como registro del intento:
  `avatar/muse_pixel_freddy.c`, previsualizaciones en
  `avatar/previews/`.

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  (Foto del simulador: el reloj digital sobre Freddy lo dibuja la
  interfaz principal siempre visible del simulador; la compilación
  Wi-Fi de la 1.75C no tiene ese reloj, que es para lo que sirve
  la cara de reloj de bolsillo.)

## Hoja de ruta

- **Freddy's Arcade es un proyecto en desarrollo** (desde
  2026-12-23): hitos, backlog y acuerdos de trabajo viven en
  `docs/ROADMAP.md`. Versión actual 1.5.1, la versión dorada
  (2026-12-26).
- Confirmar la reproducción de clips de la edición Freddy clips en
  la 1.75C (en pruebas por el dueño ahora; la edición Standard y
  los ajustes del reloj de bolsillo están confirmados en la placa).
- Más funciones más allá de banderas de configuración: este
  repositorio es su hogar.

## Estructura

- `firmware/` imágenes de app compiladas
- `config/` fragmentos sdkconfig (los deltas reales frente a upstream)
- `docs/` informes de compilación y diseños de funciones, incluidos
  `docs/GAMES-FIRMWARE.md`, la referencia del firmware de juegos, y
  `docs/ROADMAP.md`, la hoja de ruta del proyecto Freddy's Arcade
- `features/` módulos de funciones y sus cambios al SDK
- `avatar/` el renderizador pixelado de Freddy y sus previsualizaciones
- `games/` los cartuchos de juegos Wasm (GYRE, Genius, Snow Globe)
- `games-fw/` el firmware de juegos nativo dedicado (Freddy's Arcade)

SDK upstream: https://github.com/facebookincubator/muse-gadget-sdk

## Créditos

- Construido sobre el
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  de código abierto de Meta (Apache-2.0). Las ediciones Muse de
  aquí son parches de funciones sobre sus fuentes; ver el archivo
  NOTICE para la atribución completa.
- La voz en el dispositivo del firmware de juegos usa
  [sanoTTS](https://github.com/ampixa/sano) de Ampixa, y su
  pantalla se ejecuta sobre el componente LVGL (MIT).

**Quienes contribuyen reciben crédito, siempre.** Si contribuyes
una función, una corrección, una traducción o un informe de campo,
tu nombre o tu usuario de GitHub va en esta sección y en las notas
de la release que incluya tu trabajo. El crédito no es un favor
aquí; es parte del trato.

## Proyectos relacionados

De la misma casa:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  un directorio web de proyectos Muse, este incluido.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  rituales de mantenimiento, conectores y skills para dueños de Muse.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  listas de reproducción con recorrido en Spotify, YouTube y Apple Music.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  61 skills de pensamiento crítico.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  un servidor MCP para investigación de YouTube basada en evidencia.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
