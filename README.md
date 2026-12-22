# orbis-ounce-mele

**Mass Effect Legendary Edition (ME1)** game-specific layer for [**orbis-ounce**](https://github.com/aignis/orbis-ounce) (PS4/Orbis → Switch 2/Ounce static-recompilation runtime and Vulkan/PM4 renderer).

> **Disclaimer:** This repository contains **no** proprietary game files, firmware, SDK binaries, or cryptographic keys. You must provide your own legally dumped copy of Mass Effect Legendary Edition.

## Structure

```text
orbis-ounce-mele/
├── deps/
│   └── orbis-ounce/       # Git submodule: generic Orbis → Ounce runtime & renderer
├── docs/
│   ├── dynres-native-controller.md
│   └── orbis-ounce-split.md
└── games/
    └── me1/
        ├── renderer/      # UE3/ME1 render passes, shadow state & Switch SVG button icons
        ├── runtime/       # ME1-specific wraps, UE3 shadow/depth/occlusion helpers
        ├── tools/         # ue3_pkg.py, native_pass replay & me1_tanda_ctl
        └── tune_menu/     # ME1 settings table, presets, auto-DynRes feed & host tests
```

## Highlights

- **Native auto dynamic resolution (`Original` docked preset)** with race-free host frame-time feeding (`docs/dynres-native-controller.md`).
- **Switch button icons (A=Cross)** with 4×-supersampled anti-aliased Orbis BC3/DXT5 textures injected at runtime via `o2o_replace_texture_in_place` (zero modification to game archives on SD).
- **Language auto-detection** from Switch system settings (`EN`/`ES`/`FR` overrideable from the live tune menu).
- **Clean `Quit Game` exit** draining lifted threads before exiting Horizon OS.

## Getting Started

```bash
git clone --recursive https://github.com/aignis/orbis-ounce-mele.git
```

Or if already cloned:

```bash
git submodule update --init --recursive
```

## Status

Clean split from `me1-sw2` (`refactor/o2o-phase1`, commit `0607fdb45`):
- `deps/orbis-ounce` points to the public `orbis-ounce` submodule (`main`, Phase 4).
- Game-specific files are consolidated under `games/me1/`.
- `games/me1/tune_menu/me1_tune_hooks.cpp` implements `o2o_tune_get_game_hooks()` (verified with `test_tune_menu_core: ALL PASSED`).
- `games/me1/patches/me1-compose-patches.json` holds the declarative ELF patches for `compose.py --patches`.

## License

Licensed under **GPL-3.0** — see [LICENSE](LICENSE).
