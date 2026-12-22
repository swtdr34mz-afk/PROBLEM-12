# HANDOFF – PROBLEM 12

## State (22 Dec 2026)
- 2.2: the look closer to the classic layout. Section names in 1 px cyan outlines, one glow colour (cyan), wooden cheeks,
  the name over the display (`drawName`: Uncial Antiqua + Zen Dots), panel 1720 x 760.
- One lamp for everything (`rvart::Light`, up on the left; LIGHT changes it). `rvart::castShadows` lays every part's
  shadow on the sheet in one pass (`paintOverview`); fader caps carry theirs in the component. New parts on the panel: add a
  `Caster`, never a hand-drawn shadow with its own direction.
- The snapshot tool: `Problem12Shot out.png 2` (needs `git submodule update --init` for common/).

## Open
- The MPC version still has the old look (grey, amber, old name): its pictures are made by hand with
  `mpc/skin/make_skin.py` (render_skin.cpp shares src/ui/Look.cpp) and committed; the build does not make them.

## Next step
- Bring the MPC pages to the new look and release them.
