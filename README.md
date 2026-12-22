# Burnout3-Vita-Portlibs

The companion repo of **Burnout3-Native-Vita** (the native PS Vita port of Burnout 3: Takedown). You do not need to
download it yourself: `build_from_iso.bat` in Burnout3-Native-Vita fetches this repo and
uses it only if its files have the content hash pinned in Burnout3-Native-Vita's `tools/release/toolchain.json`
(`portlibs.tree_sha256`). To build offline, pass a copy of this folder (or its zip) to the build with
`--portlibs-dir <folder or zip>`.

## What it holds

The hand-written port files that mirror the game's own code, and are therefore kept apart from the MIT-licensed port
in Burnout3-Native-Vita. Each file is at its path in the port's source tree; the build overlays them onto it.

| Path | What |
|---|---|
| `src/libs/` | the RenderWare, RenderWare Audio, Sony (SCE) and Logitech library code the game's executable links, as C written from that code (merged into the regenerated units by their `// 0xADDR` markers) |
| `src/native/native_hot/` | hot game functions written as native C++ (the release build compiles them) |
| `include/gtmath/` | the GtMath headers the regenerated code and the port include |
| `src/native/native_render.cpp`, `src/native/native_render_tdlite.cpp` | lighter versions of two generated render units |
| `src/native/vu0_spec323.h` | a hand version of one VU0 microprogram's specialisation |
| `src/b3replay/globe.h` | the World Tour globe's header |
| `config/arena_sites.tsv` | the native-mode memory arena sites used when regenerating the code |

`PORTLIBS.sha256` lists every file with its sha256; the tree hash pinned by Burnout3-Native-Vita is the sha256 of
that list. `PORTLIBS_VERSION` names the version, the file count and the tree hash. To check a copy by hand, with
Burnout3-Native-Vita beside it:

```
python -I Burnout3-Native-Vita/tools/release/portlibs.py verify Burnout3-Vita-Portlibs --expect <tree_sha256>
```

## Licence

These files are derived from the game's code and its linked libraries. They belong to the owners of that code, are
**not** offered under the MIT licence of Burnout3-Native-Vita, and are published only so that owners of the game can
build the port from their own disc. They contain no game data. Burnout 3: Takedown is a trademark of Electronic Arts;
this project is not affiliated with or endorsed by Electronic Arts or Criterion Games.
