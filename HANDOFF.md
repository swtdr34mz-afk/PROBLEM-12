# HANDOFF – PROBLEM 12

## State (23 Dec 2026)
- 2.2: the look closer to the classic layout. Section names in 1 px cyan outlines, one glow colour (cyan), wooden cheeks,
  the name over the display (`drawName`: Uncial Antiqua + Zen Dots), panel 1720 x 760.
- One lamp for everything (`rvart::Light`, up on the left; LIGHT changes it). `rvart::castShadows` lays every part's
  shadow on the sheet in one pass (`paintOverview`); fader caps carry theirs in the component. New parts on the panel: add a
  `Caster`, never a hand-drawn shadow with its own direction.
- The snapshot tool: `Problem12Shot out.png 2` (needs `git submodule update --init` for common/).

- The MPC pages share the look (22 Dec 2026). After a change to them or to src/ui: build mpc/skin (its CMakeLists says how), run
  p12_skin_render and make_skin.py, commit mpc/plugin/skins; `preview_*.png` of the render folder shows each page.

- 2.4 (CPU load): Windows draws the window in software (`Problem12Editor::parentHierarchyChanged`), so kept pictures are made
  with `rvart::picture`; a new size is rendered after 180 ms of rest (`Panel::settled`). When measuring a window, put the
  editor in an opaque parent: a bare one counts as transparent and Windows then redraws all of it, every time.

## Open
- A user reported massive CPU load "since the newest update" (23 Dec). Not reproduced: the sound and 2.1 -> 2.3 measured no
  worse. System, DAW and versions still to be asked. The MPC pages have not been seen on a real MPC yet.

## Next step
- Listen for feedback on the new look.
- The version the DAW shows comes from `VERSION` (CMakeLists.txt reads it before `project()`).
