# Agean Breeze

Stereo VST3 modulasjonspedal for gitar: en 2-trinns optisk phaser («Ripple») og en BBD chorus/vibrato («WaterFall»), pluss en 3x-fotbryter som spinner WaterFall opp som en rotary-høyttaler. Håndmalt akvarell-kabinett i havturkis, korall og gull.

## Panelet

**Øverst:**
- INPUT (±12 dB), MIX (tørt/effekt) og SPREAD (hvor langt venstre og høyre sveip går fra hverandre).
- Presetskiltet: pilene blar, og et klikk på navnet åpner listen.
- Tempo-bryterne: «ripple tempo» og «fall tempo» (free / sync).
- ORDER: R>W eller W>R.

**Ripple (phaser):** SPEED 0,1–8 Hz. To allpass-trinn sveipet gjennom en «lampe og fotocelle», som lyser opp raskt og slipper sakte. Det gir det skjeve, pulserende sveipet fra optiske phasere.

**WaterFall (chorus/vibrato):**
- SPEED 0,1–10 Hz og DEPTH.
- C/V-bryter: C er chorus (halvt tørt, halvt effekt), V er vibrato (bare effekt, ren tonehøydewobling).
- -/+ -bryter: klassisk (-) eller dyp og «sjøsyk» (+).
- BBD-delayet har lavpass rundt 7 kHz og litt metning, som en analog bucket-brigade.

**Fotbryterne:**
- **ripple** (gult lys): phaser av/på.
- **3x** (magenta lys): tredobler WaterFall-farten. Den spinner opp på ca. 150 ms og ned på ca. 300 ms, som en rotor.
- **waterfall** (blått lys): chorus/vibrato av/på.

Lysene pulserer svakt i takt med sveipet sitt.

**Tempo sync:** når sync er på, velger SPEED-knappen en notelengde (4/1 til 1/32) i stedet for Hz. Sveipet låses til takten i Cubase når transporten går.

## Presets

| # | Navn |
|---|---|
| 01 | Agean Default (klassisk chorus) |
| 02 | Sunset Phase (2-trinns phaser) |
| 03 | Athens Rotary (vibrato + 3x, 6,3 Hz) |
| 04 | Hendrix Tide (dyp uni-vibe) |
| 05 | Warped Vinyl (tape-wobble) |
| 06 | Mediterranean Shimmer (phaser + dyp chorus) |
| 07 | Ring-Mod Waterfall (vibrato + 3x, 25,5 Hz) |
| 08 | Subtle Doubler (bredde uten wobble) |

## Bygge på Windows med GitHub Actions

1. Last opp hele mappen til et GitHub-repo (husk mappene `.github/workflows` og `Resources/Fonts`).
2. Gå til **Actions**. Bygget starter av seg selv.
3. Last ned **AgeanBreeze-Windows** når den er grønn.
4. Kopier `Agean Breeze.vst3` til `C:\Program Files\Common Files\VST3`, og kjør Rescan i Cubase.

## Skrifttyper

Tittelen bruker Kaushan Script og etikettene Patrick Hand. Begge har SIL Open Font License (lisensfilene ligger i `Resources/Fonts`) og er bygget inn i pluginen.

## Endre ting selv

- Presetene står i `Source/Presets.h`.
- Maleriet lages av koden i `Source/GUI/Painting.cpp`.
