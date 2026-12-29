![Muse Gadget Mods banner: Freddy, the Muse named after Fabio's dog, beside the project title](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**अन्य भाषाओं में पढ़ें:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Fabio के DIY Muse gadget के लिए कस्टम फ़र्मवेयर कार्य: एक Waveshare
ESP32-S3-Touch-AMOLED-1.75C बोर्ड, जो Meta के ओपन-सोर्स
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0) को चलाता है। स्टॉक वेब-फ़्लैशर फ़र्मवेयर केवल टेक्स्ट वाला
है; इस repo में हमारे builds हैं और, आगे चलकर, SDK के ऊपर असली
फ़ीचर कार्य होगा।

अंदर क्या है: गोल 466x466 AMOLED स्मार्ट डिस्प्ले, कैपेसिटिव टच,
QMI8658 मोशन सेंसर, स्पीकर और AXP2101 PMU के लिए ESP-IDF v6
फ़र्मवेयर। पॉकेट-वॉच idle face और अवतार सिंक वाला एक वॉइस-असिस्टेंट
gadget; इंस्टॉल किए जा सकने वाले गेम कार्ट्रिज वाला WebAssembly
(Wasm) ऐप प्लेटफ़ॉर्म; और Freddy's Arcade, एक समर्पित रेट्रो-आर्केड
गेम्स फ़र्मवेयर, जिसमें फ़िज़िक्स वाला स्नो ग्लोब, Gyruss-शैली का
सर्कुलर शूटर (GYRE), Simon-शैली का मेमोरी गेम (Genius) और तीन-रील
स्लॉट मशीन (Freddy Slots) है, सभी ESP32-S3 पर नेटिव LVGL में, और
ESP Web Tools के साथ ब्राउज़र से फ़्लैश किए जाते हैं।

> **AI के मानवीकरण पर एक टिप्पणी:** लोग, वाजिब तौर पर, चिंता करते हैं
> कि AI असिस्टेंट इंसान होने का दिखावा करते हैं। इसलिए हमने इसे और
> इंसानी नहीं बनाया। हमने इसे कुत्ते जैसा बना दिया (doggify)। इस
> gadget का असिस्टेंट Freddy है, एक कुत्ता: वह पूंछ हिलाता है, मुस्कुराता
> है, जवाब लाकर देता है। अच्छा लड़का, इंसान नहीं।

## Board

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- ऐप इमेज `0x20000` (ota_0, 4 MB) पर फ़्लैश होती हैं। केवल-ऐप फ़्लैश
  NVS में रखे SDK टोकन, Wi-Fi और पेयरिंग को सुरक्षित रखते हैं।

## Builds

वर्तमान रिलीज़: Standard **2026.12.2.10**, Freddy
clips edition **2026.12.2.11** (दोनों में नीचे वाला settings-only
reset शामिल है), Arcade edition **2026.12.23.1** (2026-12-23: ऐप्स
के लिए एक्सेलेरोमीटर क्षमता जोड़ता है, feature 004, ताकि Snow Globe
कार्ट्रिज झटके और झुकाव महसूस कर सके। देखें
`docs/BUILD-REPORT-ARCADE.md`), और Games edition
**1.5.1** (2026-12-26: एक समर्पित गेम्स फ़र्मवेयर जिसमें कोई
Muse स्टैक बिल्कुल नहीं है: चार नेटिव गेम, एक Settings पेज,
डिवाइस पर ही बनी आवाज़ जो हर एक्शन बोलती है, और पॉकेट वॉच
स्क्रीन सेवर। Fabio ने उसी दिन 1.5.1 को golden रिलीज़ घोषित किया;
देखें `games-fw/`)। November वाली पंक्तियाँ शुरुआती config-only builds
हैं, संदर्भ के लिए रखी गई हैं।

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard edition:** वॉइस + पॉकेट वॉच idle face (केस-रहित डायल, अपनी SNTP घड़ी, चालू रहने पर मंद रोशनी, नियंत्रण Settings → Display → Pocket watch में) + settings-only reset, नियमित स्टॉक Muse पिक्सेल अवतार, अवतार सिंक नहीं | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy clips edition:** Standard की हर चीज़, साथ में अवतार सिंक (वॉइस स्थितियों के लिए Freddy का पोर्ट्रेट) और उसके असली एनिमेशन क्लिप embedded (सभी छह स्थितियाँ, पतला 348 KB पैक), built-in-pack patches (self-bind, memory reserve, failure-latch retry) के साथ, ताकि क्लिप अवतार सिंक की प्रतीक्षा किए बिना चलें | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Arcade edition (2026.12.23.1):** Standard की हर चीज़, साथ में WebAssembly ऐप्स सिस्टम (`CONFIG_MUSE_WASM_APPS`, WAMR interpreter), ताकि Muse ऐसे गेम और ऐप इंस्टॉल कर सके जो gadget के लॉन्चर से खुलते हैं, साथ में स्पीकर (003) और एक्सेलेरोमीटर (004) ऐप क्षमताएँ; स्टॉक पिक्सेल अवतार, अवतार सिंक नहीं | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Games edition (1.5.1, golden):** समर्पित गेम्स फ़र्मवेयर, कोई Muse स्टैक नहीं, डिवाइस पर ही बनी आवाज़ के साथ: 1.1.0 से चिप पर संश्लेषित sanoTTS आवाज़ हर गेम में एक्शन बोलती है (Settings tiers Nano, Clear, Small; संख्याएँ लाइव बनाई जाती हैं)। यह Freddy's Arcade लॉन्चर में बूट होता है, जो अब पेज वाला 2x2 टाइल ग्रिड है (और पेजों के लिए स्वाइप, पेज डॉट, हर टाइल पर गेम का सर्वश्रेष्ठ स्कोर या बैंक दिखता है), एक Settings पेज के साथ (ध्वनि on/off, स्क्रीन स्लीप 30 sec से 5 min या off, ब्राइटनेस, आवाज़ की गुणवत्ता, वॉल्यूम, पॉकेट वॉच विलंब, घड़ी का समय, स्कोर reset), चार नेटिव गेमों के ऊपर: Snow Globe (दृश्य रेंडरिंग Wasm कार्ट्रिज से ईमानदारी से पोर्ट की गई: सपाट आकाश, तीखे किनारों वाली आकृतियाँ, कार्ट्रिज पैलेट; QMI8658 125 Hz पर; बर्फ़ असली गुरुत्व के साथ गिरती है और असली ग्लोब की तरह जमा होती है: पेंट किए गुप्पे पर जहाँ गुरुत्व उसे दबाता है, और बाकी हर जगह परिधि के चारों ओर कांच पर; केवल तेज़ झटका ही उसे हिलाता है, जो dynamic acceleration के दिशा-उलटाव से गिना जाता है, इसलिए ग्लोब को उल्टा करने से अब वह नहीं हिलता; ES8311 टोन synth, स्क्रीन पर fps काउंटर), GYRE (सर्कुलर शूटर: चलाने के लिए ड्रैग, फ़ायर के लिए टैप या ऊपरी बटन) और Genius (ब्राज़ीलियाई खिलौने के दो-रंग पैनल में देखो-और-दोहराओ मेमोरी गेम), दोनों अपने Wasm कार्ट्रिज से ईमानदारी से पोर्ट किए गए, सर्वश्रेष्ठ स्कोर NVS में रखे, और Freddy Slots (इस फ़र्मवेयर के लिए लिखी तीन-रील स्लॉट मशीन: स्पिन के लिए टैप या ऊपरी बटन, रील धीरे-धीरे रुकते हैं बाएँ से दाएँ, तीन हड्डियाँ 100 jackpot देती हैं, कोई भी जोड़ी 2 देती है, बैंक NVS में रहता है और खाली होने पर मुफ़्त फिर भर जाता है); किसी भी गेम में ऊपरी बटन 1.5 s दबाए रखने से लॉन्चर पर वापसी; 1.5.0 से Muse editions की पॉकेट वॉच idle होने पर लॉन्चर और Snow Globe को ढकती है (30 percent तक मंद, चालू रहने पर sleep रुका रहता है, उसकी घड़ी build समय पर सेट होती है और Settings में ठीक की जाती है); AXP2101 पावर प्रबंधन: 2 idle मिनटों के बाद या निचले बटन के छोटे दबाव पर स्क्रीन सो जाती है, टैप या बटन से जागती है, निचले बटन को 1.5 s दबाए रखने से पावर off; वही partition table, केवल ऐप इमेज, किसी टोकन या पेयरिंग की ज़रूरत नहीं | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + लाइव वॉइस कॉल (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voice + अवतार सिंक (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

किसी भी इमेज में कोई SDK टोकन baked नहीं है। पूर्ण build कमांड,
config सत्यापन और फ़्लैश निर्देश `docs/` में हैं।

Flash (Windows, app only):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flashing with the web flasher

दोनों वर्तमान editions ब्राउज़र से इंस्टॉल होते हैं, कमांड लाइन की
ज़रूरत नहीं:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. पेज को किसी कंप्यूटर पर Chrome या Edge में खोलें। Web Serial
   Safari, डेस्कटॉप Firefox या iOS पर काम नहीं करता।
2. gadget को USB से जोड़ें।
3. जो edition चाहिए (Standard, या Freddy clips edition) उसके
   **Install** बटन पर क्लिक करें और gadget का सीरियल पोर्ट चुनें।
   इंस्टॉल डायलॉग build संस्करण दिखाता है; वह ऊपर की वर्तमान
   रिलीज़ से मेल खाना चाहिए।
4. जब इंस्टॉलर डिवाइस मिटाने के बारे में पूछे, तो
   **do not erase** चुनें। फ़्लैशर 0x20000 पर केवल ऐप इमेज लिखता
   है; SDK टोकन, Wi-Fi और Muse पेयरिंग NVS में रहते हैं और
   केवल-ऐप फ़्लैश में बच जाते हैं। मिटाने से वे खत्म हो जाते हैं।
5. जब पूरा हो जाए, अनप्लग करें और gadget को बूट होने दें। पॉकेट
   वॉच idle विलंब के बाद face संभालती है (डिफ़ॉल्ट 30 सेकंड);
   उसका on/off, विलंब और मंद स्तर gadget के अपने
   Settings → Display → Pocket watch नियंत्रण हैं।
6. उसी पेज पर **Reset settings to defaults** बटन है: वह USB पर
   gadget से बात करता है और Muse पेयरिंग, SDK टोकन, Wi-Fi और
   पासकोड रखते हुए हर सेटिंग को उसके डिफ़ॉल्ट पर लौटाता है
   (feature 002, वर्तमान builds चाहिए)।

**पहली बार, या पूरी तरह मिटाया गया gadget?** यह फ़्लैशर एक updater
है: यह gadget पर पहले से मौजूद SDK टोकन को सुरक्षित रखता है, लेकिन
वहाँ एक टोकन डाल नहीं सकता। पहले एक बार पूर्ण सेटअप करें:

1. [gadgets.muse.ai](https://gadgets.muse.ai) पर SDK टोकन लें
   (Account, फिर SDK tokens)।
2. [आधिकारिक Muse flasher](https://facebookincubator.github.io/muse-gadget-sdk/)
   चलाएँ: यह स्टॉक फ़र्मवेयर फ़्लैश करता है और आपका टोकन
   provision करता है।
3. gadget को Muse ऐप में पेयर करें।
4. कस्टम build और आगे के updates के लिए इस फ़्लैशर पर लौटें।

यह कैसे काम करता है: `flasher/index.html` ESP Web Tools लोड करता
है और manifests (`flasher/manifest.json`, `flasher/manifest-clips.json`)
उसे `firmware/` में ऐप बाइनरी की ओर इंगित करते हैं, offset 131072
(0x20000) के साथ, `new_install_prompt_erase` इस तरह सेट कि मिटाना
एक विकल्प हो, कभी डिफ़ॉल्ट न हो। Manifest और firmware URL में
रिलीज़ संस्करण query string के रूप में होता है (`?v=2026.12.2.11`):
firmware फ़ाइलों के नाम हर रिलीज़ में वही रहते हैं, और संस्करण टैग
के बिना ब्राउज़र खुशी-खुशी अपने कैश से पिछली रिलीज़ फ़्लैश कर देता
है। GitHub Pages उस फ़ोल्डर को serve करता है (repo root पर
`.nojekyll` Pages को साइट को process करने से रोकता है)।

## What we know about the avatar (researched 2026-12-02)

- अवतार **sync** ("My Muse" source) डिज़ाइन से ही केवल stills वाला
  है: फ़र्मवेयर का WebP loader animated फ़ाइलों को अस्वीकार करता है
  और इमेजों को 512 KiB पर सीमित करता है (upstream issue #514)।
- **Avatar animations** एक अलग upstream feature है
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, अवतार सिंक के बाद लोड होता है):
  बोर्ड फ़ोन अवतार के converted क्लिप चलाता है (idle, waking,
  working, making something, waiting, level-up)
  `esp32/tools/muse/avatar_clips.py` के ज़रिए। क्लिप talking,
  listening, petting, error या off स्थितियों को कवर नहीं करते।
- **Built-in avatar** एक procedural पिक्सेल-आर्ट renderer है
  (`muse_pixel.c`) जिसमें हर स्थिति के लिए एनिमेशन है। Upstream के
  `tools/muse/avatar.py` + `AVATAR_RECIPE.md` किसी Muse को उस
  renderer को कस्टम कैरेक्टर के रूप में फिर से बनाने देते हैं, हर
  एनिमेशन के GIF previews के साथ।

## Features

- **001, pocket watch idle face** (2026-12-02 को बना, उसी दिन बोर्ड
  पर पुष्टि): जब gadget idle बैठता है, एक एनालॉग पॉकेट वॉच face
  संभालती है, किनारे से किनारे तक बनी (डिवाइस खुद ही केस है),
  4 पर IIII के साथ रोमन अंक, लाल सेकंड की सुई। यह SNTP से अपनी
  घड़ी चलाती है (Wi-Fi build को फ़ोन का समय कभी नहीं मिलता),
  चालू रहने तक जलती रहती है (auto-sleep रुका रहता है), और स्क्रीन
  सेवर की तरह मंद चलती है। On/off, idle विलंब और मंद स्तर gadget
  पर ही Settings → Display → Pocket watch हैं। Sources और apply
  नोट्स `features/pocket-watch-face/` में, design और पूर्ण fix
  इतिहास `docs/pocket-watch-face.md` में, सक्षम किया गया
  `config/sdkconfig.pocket-watch-fragment` द्वारा।
- **002, settings-only reset** (2026-12-02 को बना): हर gadget सेटिंग
  अपने डिफ़ॉल्ट पर, जबकि Muse पेयरिंग, SDK टोकन, Wi-Fi नेटवर्क
  और पासकोड बचते हैं, फ़्लैशर पेज के Reset बटन (Web Serial) से या
  USB कंसोल पर `>settings.reset` से ट्रिगर। Design और keep-list
  का तर्क `features/settings-reset/` में।

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, animated pixel avatar** (प्रयोग, 2026-12-02):
  procedural renderer Fabio के कुत्ते के रूप में फिर बनाया गया:
  tan फ़र, काली टोपी, क्रीम थूथन, लाल बंदाना, सफ़ेद earbuds,
  हिलती पूंछ। मालिक का फ़ैसला: यह कुत्ते के रंगों में Muse अवतार
  जैसा पढ़ा जाता है, कुत्ते जैसा नहीं, इसलिए यह किसी वर्तमान build
  का face **नहीं** है; clips edition इसे केवल उन स्थितियों के लिए
  गहरे fallback renderer के रूप में रखता है जिनमें न क्लिप है न
  सिंक किया पोर्ट्रेट। प्रयास के रिकॉर्ड के रूप में यहाँ रखा गया:
  `avatar/muse_pixel_freddy.c`, previews `avatar/previews/` में।

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  (Simulator shot: Freddy के ऊपर की डिजिटल घड़ी simulator के
  always-on home UI द्वारा बनाई जाती है; 1.75C Wi-Fi build में
  ऐसी कोई घड़ी नहीं है, पॉकेट वॉच face उसी के लिए है।)

## Roadmap

- **Freddy's Arcade एक विकास परियोजना है** (2026-12-23 से):
  milestones, backlog और कार्य समझौते `docs/ROADMAP.md` में हैं।
  वर्तमान रिलीज़ 1.5.1, golden रिलीज़ (2026-12-26)।
- 1.75C पर Freddy clips edition के क्लिप प्लेबैक की पुष्टि करें
  (अभी मालिक द्वारा परीक्षणाधीन; Standard edition और पॉकेट वॉच
  सेटिंग्स बोर्ड पर पुष्टि हो चुकी हैं)।
- Config flags से आगे और features: यह repo उनका घर है।

## Layout

- `firmware/` built app images
- `config/` sdkconfig fragments (upstream की तुलना में असली अंतर)
- `docs/` build रिपोर्ट और feature designs, जिनमें
  `docs/GAMES-FIRMWARE.md`, गेम्स फ़र्मवेयर संदर्भ, और
  `docs/ROADMAP.md`, Freddy's Arcade परियोजना रोडमैप
- `features/` feature modules और उनके SDK परिवर्तन
- `avatar/` Freddy पिक्सेल renderer और उसके previews
- `games/` Wasm गेम कार्ट्रिज (GYRE, Genius, Snow Globe)
- `games-fw/` समर्पित नेटिव गेम्स फ़र्मवेयर (Freddy's Arcade)

Upstream SDK: https://github.com/facebookincubator/muse-gadget-sdk

## Credits

- Meta के ओपन-सोर्स
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  (Apache-2.0) पर बना। यहाँ के Muse editions उसके sources के
  विरुद्ध feature patches हैं; पूर्ण श्रेय के लिए NOTICE फ़ाइल देखें।
- गेम्स फ़र्मवेयर की डिवाइस-पर आवाज़ Ampixa के
  [sanoTTS](https://github.com/ampixa/sano) का उपयोग करती है, और
  इसका डिस्प्ले LVGL component (MIT) पर चलता है।

**योगदानकर्ताओं को हमेशा श्रेय मिलता है।** यदि आप कोई feature,
fix, अनुवाद या field रिपोर्ट देते हैं, तो आपका नाम या GitHub
handle इस अनुभाग में और उस संस्करण के रिलीज़ नोट्स में जाता है
जिसमें आपका काम शामिल होता है। श्रेय यहाँ कोई एहसान नहीं है;
यह समझौते का हिस्सा है।

## Related projects

उसी घर से:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  Muse परियोजनाओं की वेबसाइट निर्देशिका, इसमें यह भी शामिल है।
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  Muse मालिकों के लिए रखरखाव रस्में, connectors और skills।
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  Spotify, YouTube और Apple Music पर journey playlists।
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  61 critical thinking skills।
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  साक्ष्य-प्रथम YouTube अनुसंधान के लिए MCP सर्वर।

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
