# PROBLEM 12 for the MPC

The PROBLEM 12 synth as a plugin for Akai MPC standalone hardware: the same engine as the PROBLEM 12 VST3, built with
Akai's MPC Plugin SDK. A bi-timbral hybrid polysynth in the spirit of the Sequential Prophet 12: four oscillators per voice (saw,
pulse, triangle, sine, twelve morphing wavetables, three noises) with FM, AM and sync, the character section, a tuned
feedback loop, a Curtis-style low-pass and a high-pass, four envelopes, four LFOs, sixteen mod slots, four delays per
voice, distortion, unison and the arpeggiator, STACK and SPLIT, 12 or 6 voices.

Unofficial: not made, endorsed or supported by Sequential.

## Installieren (kurz auf Deutsch)

1. MPC OS **3.10.1 oder neuer**. Auf der MPC: **Preferences → Enhancements (Beta) → Enable Enhancements** und
   **External Plugin Support** einschalten.
2. Den Ordner **`swtdr34mz - VST - PROBLEM 12`** (aus dem Download `PROBLEM12-MPC.zip`) auf einen USB-Stick, eine
   SD-Karte oder das interne Laufwerk der MPC kopieren, in einen Ordner namens **`VST2 Plugins`** ganz oben auf dem
   Laufwerk: `VST2 Plugins/swtdr34mz - VST - PROBLEM 12/`. Oder über den OpenMPC Installer.
3. Die MPC neu starten. PROBLEM 12 steht dann im Plugin-Browser unter **External Plugins**.

Die MPC XL, Live III (64 Bit) und die 32-Bit-Geräte (X, X SE, Live, Live II, One, One+, Key 61, Key 37) nehmen
denselben Ordner; jedes Gerät lädt seine eigene Datei darin.

## Die Seiten

Sechs Seiten, auf den Funktionstasten. **Einmal drücken: Layer A, nochmal drücken: Layer B** (unten links steht,
welcher Layer gerade zu sehen ist). Wie am Desktop-Modul haben die Bereiche mit vier gleichen Teilen **Select-Taster**:
die Regler zeigen das ausgewählte.

| Taste | Was drauf ist |
| --- | --- |
| **OSC** | Oszillator 1-4 auswählen (links, im Ring wie am P12); Shape, Shape Mod, Wave Left/Right, Pitch, Fine, Level, FM, AM, Glide, Sync, Key Follow, Wave Reset. Unten links Sub Octave, Slop und FM-Modus (Exp/Lin) |
| **FILTER** | CHARACTER (Girth, Air, Hack, Decimation, Drive), FEEDBACK, HIGH-PASS, LOW-PASS mit 4-Pole |
| **ENV** | die vier Hüllkurven auswählen (LPF, VCA, ENV 3, ENV 4): Delay, Attack, Decay, Sustain, Release, Repeat und was zur jeweiligen gehört |
| **LFO/DLY** | links LFO 1-4, rechts Delay 1-4, jeweils mit Select-Tastern |
| **MOD** | Display mit allen 16 Modulations-Slots; eine Slot-Nummer antippen, dann bearbeiten SOURCE, AMOUNT und DESTINATION rechts diesen Slot |
| **PLAY** | Arpeggiator, Unison/Glide mit Bend-Bereich; Program (Split/Stack, Splitpunkt, Layer-Lautstärke, Distortion, 6/12 Stimmen, Qualität, Hold) |

Unter jedem Regler steht sein Wert. Ein Knopf wird mit dem Finger hoch und runter gezogen oder mit seinem Q-Link
gedreht; zweimal tippen öffnet den großen Regler der MPC (bei einer Auswahl die Liste). Die Q-Links greifen auf den
Seiten mit Select-Tastern alle vier gleichzeitig (z. B. auf OSC: Shape Mod 1-4, Level 1-4, FM 1-4, Pitch 1-4).

Im **Program-Modus** (ohne Plugin-Seite) machen die Q-Links: 13-16 Cutoff, Resonance, Filter-Env, Key Amount;
9-12 Filter-Hüllkurve; 5-8 Amp-Hüllkurve; 1-4 Distortion, LFO 1 Menge, Unison Detune, Lautstärke (alles Layer A).

**QUALITY**: ECO ist voreingestellt und reicht auf der MPC; HIGH rechnet die Stimmen doppelt so fein, braucht aber
fast doppelt so viel Rechenzeit. Auf den 32-Bit-MPCs sind 6 Stimmen voreingestellt.

Die Programme: die 20 Werks-Sounds der VST3 (Programm-Wechsel auf der MPC). Das Tempo kommt von der MPC.

## Licence

MPL-2.0. Fonts: Fira Sans and Anonymous Pro, SIL Open Font License.
