# HANDOFF – VORSPIEL

## Stand (22.12.2026, Branch `vs/first-version`, PR mit `test` + `hold`)
Erste komplette Version nach Vorbild des Korg prologue-16, Grundgerüst aus PROBLEM 10. Engine-, Programm- und Standard-Test
lokal grün (Linux), Adress-/UB-Sanitizer sauber.

- `dsp/Engine.*` Stimme, Voice Modes, Arp, zwei Timbres (je eigene Effekte) · `dsp/Multi.h` MULTI ENGINE ·
  `dsp/Fx.h` MOD, DELAY/REVERB, L.F. COMP · `dsp/Params.*` alle Parameter (IDs nach dem Release nie ändern)
- Oberfläche: `src/PluginEditor.cpp` (Knob, Lever, Btn, Seg, Vu, Oled mit 8 Edit-Seiten), Zeichnen in `src/ui/Look.cpp`
  – seit dem Umbau vom 22.12. komplett eigene Bauteile nach den Korg-Fotos (vorher sah es nach Sequential aus): Regler ohne Skala
  (`drawKnobBody`), Chromhebel, Tastenleisten (`drawKey`), rundes VU, cyanes Licht (Wunsch 22.12.), Regler von oben gesehen (keine Seite sichtbar), Barlow. Regler, Hebel, LEDs und Tasten sind 3D-gerendert (Blender Cycles, `tools/parts/render_parts.py`, `pip install bpy`,
  Bilder in `res/parts`, gezeichnet mit `drawPart`), nach zwei Fotos vom prologue; nichts davon wieder von Hand zeichnen, das wirkte wie Comic. Maßstab ist das Studiofoto vom prologue 16: Panel mattes Anthrazit (55,55,55), matte Kappen mit hellem Rand, EINE Lampe links oben (`LAMP`): alle Schatten fallen nach rechts unten
  (`drawKnobShadow`), weiße Hebelköpfe, mittelbraunes Holz. Keine Teile aus PROBLEM 10/REEVES
  zurückholen. Anordnung nach der Panel-Zeichnung im Owner's Manual,
  auf einem festen Raster (`Panel::build`: `COL` 87, Reihen 148, Fenster 1960 x 676): Bauteile immer mit `col(Sektion, Spalte)` setzen, nie frei.
- Bilder: `-DVORSPIEL_SNAPSHOT=ON`, `VorspielShot out.png scale seite [x y w h]` unter xvfb mit großem Bildschirm.

## Nach Handbuch gebaut
Bereiche, Schalterstellungen, Typenlisten, LFO-Bereiche (0,05–28 Hz / 0,5–2800 Hz), Voice Modes, 14 Akkorde, Routing.

## Geschätzt – braucht Aufnahmen vom echten Gerät
- INIT-Werte (stehen nicht im Handbuch) · Hüllkurvenzeiten (`ENV_ATT`, `ENV_DEC`) · Cutoff-Kurve, Resonanz, Drive-Stufen
- SHAPE: Dreieck = Faltung, Säge = zweiter Säge um halbe Periode versetzt (Annahme!) · VPM-Tabelle (`vpmType`)
- Effekt-Charaktere, L.F. COMP (Trennfrequenz 130 Hz, bis +14 dB)

## Offen vor dem ersten Release
1. Abnahme von Klang und Panel, danach `test` und `hold` weg, Label `mac`
2. Aufnahmen mit C0PYC4T (SOUND MATCH) einarbeiten
3. Unabhängiger Prüfer (Skill swtdr34mz-plugin-pruefer), pluginval/auval laufen in CI
4. Homepage: Manual (`tools/manuals/content.py`, danach TipsText.h/ManualText.h von dort), Karte, Icon-Farbe in
   `common/tools/icon/colours.txt` (#ff3a44, VRSPL)

## Gefunden nebenbei
PROBLEM 10 `Engine.cpp`: `os1.down(os2.down(..), os2.down(..))` – die Reihenfolge der beiden Argumente bestimmt der Compiler.
Mit g++ werden sie vertauscht (Aliasing). Hier behoben; andere Plugins mit derselben Zeile prüfen.

## Release 1.0 (22 Dec 2026)
- Look and sound approved; reviewed independently, its findings fixed (tooltip keys, KEY SYNC with VOICE SYNC, the display's two-way fields, a fresh plugin starts on INIT).
- The homepage card and manual are ready (homepage PR 292): merge it once the release has all its files.
- Open: recordings of a real prologue through C0PYC4T, to match the sound more closely.
- VOICE LIMIT (`voice_limit`, PROGRAM EDIT, page GLOBAL): kept with the project, never with a sound; it is the last parameter of the list, a new one goes behind it. The engine gets it every block (`setVoiceLimit`; tests: "voice limit").
