# orbis-ounce / orbis-ounce-mele Split Plan

Plan to split generic PS4 (Orbis) → Switch 2 (Ounce) runtime & toolchain code from
Mass Effect Legendary Edition-specific code, allowing new clean repositories with no
legacy build artifacts (`dist/*.nro`, `metadata/`, `out/`), local paths, or IPs.

## Target Repositories

- **`orbis-ounce`** (reusable SDK/runtime, GPL-3.0)
  - `runtime/switch/`, `runtime/bare/` (HLE threads, sync, audio, videoout, heap, savedata, crash report, `ooz`)
  - `runtime/tune_menu/` generic core & UI overlay (`tune_menu_core.*`, `tune_menu_bridge.*`, `t4660_tune_overlay.h`)
  - `renderer/base133/` + `third_party/` (`shader_recompiler`, `liverpool`, `vk_rasterizer`, `texture_cache`, `buffer_cache`, `tile_manager`, `t8_fps_hud.h`)
  - `tools/` generic toolchain (`ps4elf.py`, `reloc_image.py`, `nid_map.py`, `gen_*`, `audit_isa.py`, `rewrite_*`, `gate_nro.py`, `sw2_ftp`, `banco/`)
  - `build/noncorpus/` driven by a per-game manifest instead of hardcoded patches
- **`orbis-ounce-mele`** (game repository, depends on `orbis-ounce` as submodule)
  - `games/me1/` (`ue3_bp_shadow_prod*`, `ue3_native_depth_prod*`, `ue3_native_occl_prod*`, `me1_occl_no_wait_wrap.S`, `me1_system_settings_table.*`, `lift_fixed720_decode.h`, `lift_resolution_config.h`, `switch_icons_data.h` + SVG generator, binary patches & pins)
  - Future: `games/me2/`, `games/me3/`, `launcher/`

## Decoupling Phases

1. **Phase 1 (this branch — `refactor/o2o-phase1`):** Centralize `sdmc:/me1/` and `sdmc:/me1/ME1/` behind `o2o_config.h` (`O2O_DATA_ROOT`, `O2O_HOST_ROOT`, `O2O_RUNS_DIR`, `O2O_CACHE_DIR`) with zero behavior change.
2. **Phase 2:** Rename `me1_ooz_decompress` → `ooz_decompress`; move `switch_icons_data.h` behind a weak texture-replacement callback in `texture_cache.cpp`.
3. **Phase 3:** Move `ue3_*` and `me1_occl_no_wait` behind weak callbacks in `vk_rasterizer.cpp`, `liverpool.cpp`, `lift_videoout.c`, and `runtime_lift.c`.
4. **Phase 4:** Move game-specific binary patches out of `build/noncorpus/compose.py` into a game manifest and extract `orbis-ounce`.

## Public Release Checklist (Before Publishing)

- Do **not** carry over `dist/*.nro`, `metadata/`, `out/`, `tests/**/evidence/*.gz`, or `tests/**/evidence/*.bin`.
- Scrub personal paths (`C:\Users\...`) and local LAN IPs (`192.168.x.x`).
- Verify licensing/attribution for `data/aerolib.csv`, `third_party/`, and community Switch icon SVGs.
- Keep `me1-sw2` private as a historical research archive.
