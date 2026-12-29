![Muse Gadget Mods banner: Freddy, the Muse named after Fabio's dog, beside the project title](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**Leia em outros idiomas:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Trabalho de firmware personalizado para o gadget Muse caseiro do
Fabio: uma placa Waveshare ESP32-S3-Touch-AMOLED-1.75C executando
o [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
de código aberto da Meta (Apache-2.0). O firmware padrão do
flasher web é só de texto; este repositório guarda nossas builds
e, daqui para frente, trabalho real de recursos sobre o SDK.

Por dentro: firmware ESP-IDF v6 para uma tela inteligente AMOLED
redonda de 466x466 com toque capacitivo, um sensor de movimento
QMI8658, um alto-falante e um PMU AXP2101. Um gadget assistente
de voz com face de relógio de bolso em repouso e sincronização
de avatar; uma plataforma de apps WebAssembly (Wasm) com
cartuchos de jogos instaláveis; e o Freddy's Arcade, um firmware
dedicado de jogos retrô arcade com uma bola de neve com física,
um shooter circular estilo Gyruss (GYRE), um jogo de memória
estilo Simon (Genius) e uma máquina caça-níqueis de três rolos
(Freddy Slots), tudo LVGL nativo no ESP32-S3, gravado a partir do
navegador com ESP Web Tools.

> **Uma nota sobre antropomorfizar a IA:** As pessoas se preocupam,
> com razão, com assistentes de IA fingindo ser pessoas. Então não
> tornamos este mais humano. Nós o cachorrizamos. O assistente
> deste gadget é o Freddy, um cachorro: ele abana o rabo, sorri,
> busca as respostas. Bom garoto, não uma pessoa.

## Placa

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- As imagens de app são gravadas em `0x20000` (ota_0, 4 MB). As
  gravações só do app preservam o token do SDK, o Wi-Fi e o
  pareamento armazenados na NVS.

## Builds

Versões atuais: Standard **2026.12.2.10**, edição Freddy clips
**2026.12.2.11** (ambas adicionam a redefinição só das
configurações, abaixo), a edição Arcade **2026.12.23.1**
(2026-12-23: adiciona a capacidade de acelerômetro para apps,
recurso 004, para que o cartucho Snow Globe possa sentir
sacudidas e inclinações. Ver `docs/BUILD-REPORT-ARCADE.md`), e a
edição Games **1.5.1** (2026-12-26: um firmware de jogos
dedicado, sem nenhuma pilha Muse: quatro jogos nativos, uma
página de Settings, uma voz no dispositivo que narra a ação, e o
protetor de tela do relógio de bolso. O Fabio declarou a 1.5.1 a
versão dourada no mesmo dia; ver `games-fw/`). As linhas de
novembro são as builds anteriores, só de configuração, mantidas
como referência.

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Edição Standard:** voz + face de relógio de bolso em repouso (mostrador sem caixa, relógio SNTP próprio, esmaecida enquanto visível, controles em Settings → Display → Pocket watch) + redefinição só das configurações, o avatar pixelado Muse padrão habitual, sem sincronização de avatar | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Edição Freddy clips:** tudo da Standard, mais sincronização de avatar (o retrato do Freddy para os estados de voz) e os clipes de animação reais dele embutidos (os seis estados, pacote enxuto de 348 KB) com os patches do pacote integrado (autovinculação, reserva de memória, nova tentativa com trava após falha), para que os clipes toquem sem esperar a sincronização de avatar | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Edição Arcade (2026.12.23.1):** tudo da Standard, mais o sistema de apps WebAssembly (`CONFIG_MUSE_WASM_APPS`, interpretador WAMR) para que o Muse possa instalar jogos e apps que abrem a partir do launcher do gadget, mais as capacidades de app de alto-falante (003) e acelerômetro (004); avatar pixelado padrão, sem sincronização de avatar | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Edição Games (1.5.1, dourada):** firmware de jogos dedicado, sem pilha Muse, com uma voz no dispositivo: desde a 1.1.0 uma voz sanoTTS sintetizada no chip narra a ação em cada jogo (níveis de Settings Nano, Clear, Small; números compostos ao vivo). Ele inicia no launcher do Freddy's Arcade, agora uma grade de blocos 2x2 paginada (deslize para mais páginas, pontos de página, cada bloco mostra a melhor pontuação ou a banca do jogo) com uma página de Settings (som ligado/desligado, repouso da tela de 30 segundos a 5 minutos ou desligado, brilho, qualidade de voz, volume, atraso do relógio de bolso, hora do relógio, redefinição de pontuações), sobre quatro jogos nativos: o Snow Globe (renderização de cena portada fielmente do cartucho Wasm: céu plano, formas de bordas duras, paleta do cartucho; QMI8658 a 125 Hz; a neve cai seguindo a gravidade real e se acumula como numa bola de verdade: sobre a cúpula pintada onde a gravidade a pressiona, e sobre o vidro ao redor de toda a circunferência em todos os outros lugares; só uma sacudida rápida a agita, contada pelas inversões de direção da aceleração dinâmica, de modo que virar a bola de cabeça para baixo não a agita mais; sintetizador de tons ES8311, contador de fps na tela), GYRE (o shooter circular: arraste para pilotar, toque ou pressione o botão superior para atirar) e Genius (o jogo de memória de observar e repetir no painel bicolor do brinquedo brasileiro), ambos portados fielmente dos seus cartuchos Wasm com as melhores pontuações guardadas na NVS, e Freddy Slots (uma máquina caça-níqueis de três rolos escrita para este firmware: toque ou pressione o botão superior para girar, os rolos desaceleram e param da esquerda para a direita, três ossos pagam o jackpot de 100, qualquer par paga 2, a banca é guardada na NVS e é recarregada de graça quando esvazia); segure o botão superior por 1.5 s em qualquer jogo para voltar ao launcher; desde a 1.5.0 o relógio de bolso das edições Muse cobre o launcher e o Snow Globe quando em repouso (esmaecido a 30 por cento, repouso vetado enquanto visível, seu relógio semeado em tempo de compilação e corrigido nas Settings); gerenciamento de energia AXP2101: a tela entra em repouso após 2 minutos ociosa ou com um toque curto no botão inferior, acorda com um toque ou botão, segurar o botão inferior por 1.5 s desliga; mesma tabela de partições, só a imagem do app, não precisa de token nem pareamento | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Padrão + chamadas de voz ao vivo (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voz + sincronização de avatar (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

Nenhuma imagem traz um token do SDK embutido. Os comandos
completos de compilação, a verificação de configuração e as
instruções de gravação estão em `docs/`.

Gravação (Windows, só o app):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Gravação com o flasher web

Ambas as edições atuais se instalam a partir do navegador, sem
linha de comando:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Abra a página no Chrome ou Edge em um computador. O Web Serial
   não funciona no Safari, no Firefox de desktop nem no iOS.
2. Conecte o gadget por USB.
3. Clique no botão **Install** da edição que você quer (Standard,
   ou a edição Freddy clips) e escolha a porta serial do gadget.
   A caixa de diálogo de instalação mostra a versão da build;
   ela deve corresponder à versão atual acima.
4. Quando o instalador perguntar sobre apagar o dispositivo,
   escolha **não apagar**. O flasher grava só a imagem do app em
   0x20000; o token do SDK, o Wi-Fi e o pareamento Muse vivem na
   NVS e sobrevivem a uma gravação só do app. Apagar os elimina.
5. Quando terminar, desconecte e deixe o gadget iniciar. O relógio
   de bolso assume a face após o atraso de repouso (30 segundos
   por padrão); ligar/desligar, atraso e nível de esmaecimento
   são os controles do próprio gadget em Settings → Display →
   Pocket watch.
6. A mesma página tem um botão **Reset settings to defaults**: ele
   se comunica com o gadget por USB e devolve cada configuração
   ao seu padrão mantendo o pareamento Muse, o token do SDK, o
   Wi-Fi e o código de acesso (recurso 002, precisa das builds
   atuais).

**Primeira vez, ou gadget totalmente apagado?** Este flasher é um
atualizador: ele preserva o token do SDK que já está no gadget,
mas não consegue colocar um lá. Faça a configuração completa uma
vez, primeiro:

1. Obtenha um token do SDK em [gadgets.muse.ai](https://gadgets.muse.ai)
   (Account, depois SDK tokens).
2. Execute o [flasher oficial do Muse](https://facebookincubator.github.io/muse-gadget-sdk/):
   ele grava o firmware padrão e provisiona o seu token.
3. Pareie o gadget no app do Muse.
4. Volte a este flasher para a build personalizada e as
   atualizações futuras.

Como funciona: `flasher/index.html` carrega o ESP Web Tools e os
manifestos (`flasher/manifest.json`, `flasher/manifest-clips.json`)
o apontam para os binários de app em `firmware/` com deslocamento
131072 (0x20000), `new_install_prompt_erase` configurado para que
apagar seja uma escolha, nunca um padrão. As URLs do manifesto e
do firmware levam a versão da release como string de consulta
(`?v=2026.12.2.11`): os arquivos de firmware mantêm os mesmos
nomes em cada release, e sem a etiqueta de versão um navegador
grava sem problema a release anterior a partir do seu cache. O
GitHub Pages serve a pasta (`.nojekyll` na raiz do repositório
impede que o Pages processe o site).

## O que sabemos sobre o avatar (pesquisado em 2026-12-02)

- A **sincronização** de avatar (fonte "My Muse") é só de imagens
  estáticas por design: o carregador WebP do firmware rejeita
  arquivos animados e limita as imagens a 512 KiB (issue upstream
  #514).
- As **animações de avatar** são um recurso upstream separado
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, carregado depois da
  sincronização de avatar): a placa reproduz clipes convertidos do
  avatar do telefone (repouso, acordando, trabalhando, fazendo
  algo, esperando, subida de nível) via
  `esp32/tools/muse/avatar_clips.py`. Os clipes não cobrem os
  estados falando, ouvindo, fazendo carinho, erro nem desligado.
- O **avatar integrado** é um renderizador pixel-art procedural
  (`muse_pixel.c`) com uma animação para cada estado. O
  `tools/muse/avatar.py` + `AVATAR_RECIPE.md` upstream permitem
  que um Muse redesenhe esse renderizador como um personagem
  personalizado, com pré-visualizações GIF por animação.

## Recursos

- **001, face de relógio de bolso em repouso** (construída em
  2026-12-02, confirmada na placa no mesmo dia): um relógio de
  bolso analógico assume a face quando o gadget fica em repouso,
  desenhado de borda a borda (o próprio dispositivo é a caixa),
  algarismos romanos com IIII no 4, um ponteiro de segundos
  vermelho. Ele alimenta o próprio relógio por SNTP (a build Wi-Fi
  nunca recebe a hora do telefone), fica aceso enquanto visível
  (o repouso automático é vetado), e roda esmaecido como um
  protetor de tela. Ligar/desligar, o atraso de repouso e o nível
  de esmaecimento são Settings → Display → Pocket watch no próprio
  gadget. Fontes e notas de aplicação em
  `features/pocket-watch-face/`, design e o histórico completo de
  correções em `docs/pocket-watch-face.md`, ativado por
  `config/sdkconfig.pocket-watch-fragment`.
- **002, redefinição só das configurações** (construída em
  2026-12-02): cada configuração do gadget de volta ao seu padrão
  enquanto o pareamento Muse, o token do SDK, a rede Wi-Fi e o
  código de acesso sobrevivem, acionada pelo botão Reset da página
  do flasher (Web Serial) ou por `>settings.reset` no console USB.
  Design e o raciocínio da lista de preservação em
  `features/settings-reset/`.

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, avatar pixelado animado** (experimento, 2026-12-02):
  o renderizador procedural redesenhado como o cachorro do Fabio:
  pelo castanho claro, boné preto, focinho creme, bandana
  vermelha, fones brancos, rabo abanando. O veredito do dono: ele
  se lê como um avatar de Muse com cores de cachorro, não como
  um cachorro, então **não** é a face de nenhuma build atual; a
  edição clips o mantém só como o renderizador de reserva
  profundo para os estados sem clipe e sem retrato sincronizado.
  Guardado aqui como o registro da tentativa:
  `avatar/muse_pixel_freddy.c`, pré-visualizações em
  `avatar/previews/`.

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  (Foto do simulador: o relógio digital acima do Freddy é desenhado
  pela interface principal sempre visível do simulador; a build
  Wi-Fi da 1.75C não tem esse relógio, que é para o que serve a
  face de relógio de bolso.)

## Roteiro

- **O Freddy's Arcade é um projeto em desenvolvimento** (desde
  2026-12-23): marcos, backlog e acordos de trabalho vivem em
  `docs/ROADMAP.md`. Versão atual 1.5.1, a versão dourada
  (2026-12-26).
- Confirmar a reprodução de clipes da edição Freddy clips na 1.75C
  (em teste pelo dono agora; a edição Standard e as configurações
  do relógio de bolso estão confirmadas na placa).
- Mais recursos além de flags de configuração: este repositório é
  a casa deles.

## Estrutura

- `firmware/` imagens de app compiladas
- `config/` fragmentos sdkconfig (os deltas reais em relação ao upstream)
- `docs/` relatórios de build e designs de recursos, incluindo
  `docs/GAMES-FIRMWARE.md`, a referência do firmware de jogos, e
  `docs/ROADMAP.md`, o roteiro do projeto Freddy's Arcade
- `features/` módulos de recursos e suas mudanças no SDK
- `avatar/` o renderizador pixelado do Freddy e suas pré-visualizações
- `games/` os cartuchos de jogos Wasm (GYRE, Genius, Snow Globe)
- `games-fw/` o firmware de jogos nativo dedicado (Freddy's Arcade)

SDK upstream: https://github.com/facebookincubator/muse-gadget-sdk

## Créditos

- Construído sobre o
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  de código aberto da Meta (Apache-2.0). As edições Muse aqui são
  patches de recursos sobre as suas fontes; ver o arquivo NOTICE
  para a atribuição completa.
- A voz no dispositivo do firmware de jogos usa
  [sanoTTS](https://github.com/ampixa/sano) da Ampixa, e a sua tela
  roda sobre o componente LVGL (MIT).

**Quem contribui recebe crédito, sempre.** Se você contribuir um
recurso, uma correção, uma tradução ou um relatório de campo, o
seu nome ou usuário do GitHub vai nesta seção e nas notas da
release que incluir o seu trabalho. Crédito não é um favor aqui;
é parte do acordo.

## Projetos relacionados

Da mesma casa:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  um diretório web de projetos Muse, este incluído.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  rituais de manutenção, conectores e skills para donos de Muse.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  playlists de jornada no Spotify, YouTube e Apple Music.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  61 skills de pensamento crítico.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  um servidor MCP para pesquisa de YouTube baseada em evidências.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
