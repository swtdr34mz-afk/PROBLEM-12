# PROBLEM 12 – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.9
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 2.8
- The DAW shows the right version (it said 1.0.0 in every release). <!-- no-announce -->

## 2.7
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 2.6
- Turning a knob or automating it is smooth now: volume, pan, envelope amounts and the delays no longer move in small steps <!-- no-announce -->

## 2.5
- VCM: every voice's envelopes now run a shade quicker or slower in attack, decay and release too, as on real voice cards. Before, only the delay did. Chords breathe a little more; with VCM at 0 everything sounds as before

## 2.4
- Windows: much lower CPU load while knobs move or are automated with the window open, most of all on computers without a fast graphics card
- Resizing the window is smooth: the panel is only stretched while you drag and drawn sharp once it stands still
- The displays take less work to draw on every system

## 2.3
- MPC: the pages in the panel's new look: black and cyan, one lamp and real shadows, the new name; larger knobs and buttons spread over the whole screen
- MPC, fixed: on the ENV page the lower knobs were labelled as the low-pass envelope's whichever envelope was chosen

## 2.2
- A new look closer to the classic layout: section names in thin cyan outlines, wooden end cheeks, the modulation section beside the LFOs and the display in the middle, feedback in its own section before the delay
- One colour for everything that glows: buttons, LEDs and displays in cyan, with a new, softer reflection in the displays' glass
- One lamp up on the left for the whole panel: knobs, buttons, faders and displays all throw their shadows the same way, soft and no longer cut off, on a panel that takes the light with them
- A new name plate over the display: round pen-drawn letters and a broad 12

## 2.1
- The window opens smaller the first time: at most 70 % of the screen, so it fits inside a DAW's own frame; a size you have set yourself stays as it is <!-- no-announce -->

## 2.0
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.10
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.9
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.8.22
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 1.8.21
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.8.20
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.8.19
- Filter: the resonance gives out towards the very top, as an analogue filter's does - no piercing whistle with the LPF and RESONANCE all the way up. Self-oscillation below 10 kHz plays as before. <!-- no-announce -->

## 1.8.18
- MPC: the pages now use the panel's own knobs and buttons, as on the VST3.

## 1.8.17
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 1.8.16
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 1.8.15
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.8.14
- Sound: more analogue across the board - the oscillators now drift slowly like real VCOs (a gentle wander every few seconds instead of a fast wobble), and a new output stage keeps big chords clean: a limiter rides the level instead of clipping, a little low-end weight, and shrill highs are tamed. Your patches keep their own character. <!-- no-announce -->
- VCM (voice cards) now on by default (60 %), so every voice has its own small character, as on the analogue original. <!-- no-announce -->

## 1.8.13
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 1.8.12
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.8.11
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.8.10
- SysEx import removed: this is an instrument of its own, not an emulator of the hardware. Programs you imported before stay with your own programs <!-- no-announce -->

## 1.8.9
- Smoother filter knobs (two smoothing stages, so DAW automation and the knob's steps glide without stairs); Drive gets louder evenly instead of dropping at the top, with anti-aliasing (ADAA) when driven hard <!-- no-announce -->

## 1.8.8
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 1.8.7
- UNISON: playing fast with overlapping keys no longer strikes extra notes when a key is let go <!-- no-announce -->

## 1.8.6
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 1.8.5
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 1.8.4
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 1.8.3
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 1.8.2
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 1.8.1
- Fix: SysEx import/export now maps Prophet 12 modulation destinations correctly (from Air on they were off by one slot)

## 1.8.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - Analog Heaven (pad), Brass Section 12 (poly) and Tectonic FM Bass (bass). PROBLEM 12 is an instrument to learn, not a preset dispenser
- Already had PROBLEM 12? Your own programs stay right where they are, and the old factory programs are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 1.7.2
- Fix: knobs and caps are fully solid - nothing shows through them anymore.

## 1.7.1
- MPE: switch it on in the program menu - each note its own pitch bend (48 semitones), pressure and slide (CC 74); saved with the project

## 1.7.0
- New: VCM (CHARACTER > DRIVE page, also on the phone): every voice gets its own small, fixed character - its oscillators a few cents off, its filter a little brighter or darker, its envelopes a shade quicker or slower - like a real instrument built from voice cards. 0 = off, so existing sounds stay as they are.
- The ? now sits right beside PHONE, and Section zoom can be switched on or off there (off by default).

## 1.6.12
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 1.6.11
<<<<<<< HEAD

## 1.6.10
=======
- Tests: the click test also moves the drives and the distortion. <!-- no-announce -->
>>>>>>> d8ec655 (The click test moves the drives and the distortion too (no click found))
- Fix: no more clicks when a voice delay's AMOUNT jumps (a fast turn or automation, most of all turning it down): it glides over 10 ms now.
- Tests: a click test (wave, the delay in and out, its mode, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 1.6.9
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 1.6.8
- Fix: a note-on that simply comes twice (with one note-off) no longer leaves the note hanging. <!-- no-announce -->

## 1.6.7
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 1.6.6
- Fix: no more hanging notes when you change the program while holding keys (e.g. to a program with the arpeggiator or unison on, or back). Letting go of the keys now always ends the notes.

## 1.6.5
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 1.6.4
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 1.6.2
- Lower row laid out anew: Oscillators and Delay on one shared grid with more room between the knobs, Character and Feedback stacked in one column, everything centred in its frame.
- Low-pass filter: Key Amount moved up beside Resonance, 4 Pole and Repeat as small buttons; nothing touches any more.
- The SWTDR34MZ tag now sits centred under the delays.

## 1.6.1
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 1.6.0
- The look in line with REEVES, TREEGONE and PROBLEM 6: knobs and buttons rendered with real light and shadow, each one a little different, on a deep black panel.
- Amber section frames, red button lights and LEDs, end cheeks of dark anodised aluminium; the amber display stays.
- New: LIGHT (top, next to PHONE) - a lamp over the panel: scenes (studio, daylight, evening, stage, night), its place, warm or cool, soft or hard. Remembered for every instance.
- New: GRAPHICS HQ - lit: the finest picture; off: lighter, for slower computers.
- Gentle signs of use on the panel between the controls; the black sheet itself stays clean.

## 1.5.0
- New: PROBLEM 12 has a panel of its own. Graphite aluminium, amber section names, LEDs and display, knobs with turned aluminium tops, black anodised end cheeks. The old desktop-module view is gone; everything is on one panel.
- New on the panel: Wave Left and Wave Right for each oscillator, each delay's filter, high-pass switch and pan, arp repeats, tap tempo, split point, bend down, Panic and Copy A > B.
- A click on a section's name zooms that section.
- Your sounds, projects and automation stay as they are.

## 1.4.3
- The help button no longer covers the PHONE button in the Faders & Knobs view.

## 1.4.2
<!-- no-announce -->
- Programs imported from a .syx without a name are now saved as PROBLEM 12 import.

## 1.4.1
<!-- no-announce -->
- Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 1.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 1.3.1
- Fixed: Prophet 12 .syx files came in empty. The Prophet 12 keeps a program's values grouped by kind, not in its NRPN order; PROBLEM 12 now reads (and writes) that layout, checked against all 396 factory programs. Names, split/stack, oscillators, filters, envelopes, LFOs, delays, mod slots, unison and arp now come across.
- The Prophet 12 desktop module's own dumps are read too.
- If you imported a .syx with 1.3.0, delete that folder (WRITE > Folder) and import the file again.

## 1.3.0
- New: Prophet 12 SysEx. WRITE > Import... now also takes .syx files (a single program, a bank or all banks, also inside a .zip): every program comes in as a program of your own, a bank in a folder named after the file.
- New: WRITE > Export .syx writes the current program as a Prophet 12 edit buffer dump, to send to the hardware.
- Both layers, split / stack, the mod matrix, LFOs, delays, arp and the name come across; FM, AM and the LFO rate use half the hardware's steps.

## 1.2.0
New: your own phone page. Tap EDIT on the phone to choose what is on it - hide controls, add any other control of PROBLEM 12, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 1.1.0
New: PHONE REMOTE. Click PHONE on the panel, switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets big knobs for the filter, the envelopes and the character, Arp / Unison / Glide, Hold, Panic and the program buttons - nothing to install. Every PROBLEM 12 in a project has its own code. Windows may ask once about network access: allow it for private networks.

## 1.0.2
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 1.0.1
- Fixed: closing or removing PROBLEM 12 could crash the host on Windows (reported in Nuendo 15). The rendered knobs were kept in memory that Windows frees while the DAW unloads the plug-in; they now go with the editor, like the fonts.

## 1.0.0
The first PROBLEM 12: a 12-voice bi-timbral hybrid synth in the manner of the Prophet 12 desktop module.
- Four oscillators per voice: sawtooth, pulse, triangle and sine (SHAPE MOD shapes each), twelve wavetables that morph toward WAVE LEFT and WAVE RIGHT, red, white and violet noise. FM (exponential or DX-style linear), AM and hard sync in the oscillators' ring, a sine sub octave, slop, glide per oscillator.
- CHARACTER: Girth, Air, Hack, Decimation, Drive. A tuned FEEDBACK loop that follows the keys.
- A Curtis-style low-pass (4-pole, self-oscillating, or 2-pole), a resonant high-pass, the VCA, four delays per voice, distortion per layer.
- Four envelopes with REPEAT, four LFOs (eight shapes, phase, slew, sync), sixteen mod slots (the oscillators as sources at audio rate), unison, glide, the arpeggiator, STACK and SPLIT.
- The desktop module's panel: select a section, its parameters come to the display, the four soft knobs edit them; the display draws the waveform, the filter curves, the envelopes, the delays, the LFOs and the mod matrix. Right-click any knob or value for MIDI learn. CC 74 moves the cutoff around the knob.
- FADERS & KNOBS VIEW (the dark button at the top right): a second panel in the manner of the Prophet 12 keyboard, every parameter that matters in a DAW on a knob or fader of its own: all four oscillators and delays at once, the envelopes on faders, LFO, ENVELOPE 3/4 and the mod slot chosen with a button. Its display shows what you touched last; a click on a knob with a list opens the list.
- Photorealistic knobs and fader caps: rendered pixel by pixel as solid black plastic, seen a little from in front, lit by the lamp; no two quite alike.
- 20 factory programs.
- VST3 for Windows, the Mac and Linux, AU, LV2, a standalone app on the Mac and Linux, and the MPC.
