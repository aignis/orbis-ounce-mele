# orbis-ounce-mele

**Mass Effect Legendary Edition** game-specific layer for [**orbis-ounce**](https://github.com/aignis/orbis-ounce) (PS4/Orbis → Switch 2/Ounce static-recompilation runtime and Vulkan/PM4 renderer).

> **Disclaimer:** This repository contains **no** proprietary game files, firmware, SDK binaries, game screenshots, or cryptographic keys. You must provide your own legally dumped copy of Mass Effect Legendary Edition.

## Supported Games & Versions

| Title | Region / Content ID | Tested Version | Executable | Status |
| --- | --- | --- | --- | --- |
| **Mass Effect 1** | US (`UP0006-CUSA19500_00-METR000000000000`) | `A0100-V0100` (v1.00) | `ME1/LTCG-BioGame.elf` (`45.8 MB`) | **Playable** (docked & handheld) |
| **LE Launcher** | US (`CUSA19500`) | `A0100-V0100` | `eboot.bin` (`9.4 MB`) | In progress (paused; renders intro, Scaleform mesh alloc loop open) |
| **Mass Effect 2** | US (`CUSA19500`) | — | — | Not started |
| **Mass Effect 3** | US (`CUSA19500`) | — | — | Not started |

> Other regions/updates have **not** been tested yet; binary patches in [`games/me1/patches/me1-compose-patches.json`](games/me1/patches/me1-compose-patches.json) verify exact expected instruction bytes and will fail closed on mismatched executables.

## Performance & Feature Highlights (ME1)

- **60 FPS target at native `1920×1080` docked** in light/menu scenes (measured `59.9–60.0 FPS`, `16.7 ms` frame time, `GPU ~10.8–11.1 ms`, `CP ~0.6–1.3 ms` in Options/menu scenes).
- **Native Automatic Dynamic Resolution (`Original` docked preset)** with race-free host frame-time feeding (`docs/dynres-native-controller.md`): scales down smoothly under heavy GPU load (observed down to `~604p` at `17.3 ms` frame time) while keeping **full-screen output** (fixed destination copy viewport bug).
- **No-overclock policy (`APM=0`):** runs strictly at stock Switch 2 clocks (never touches APM).
- **Presets (`Original`, `Performance`/`Ligero`, `Portable`/`Portátil`):** switch live from the in-game overlay with consistent config persistence (`tune-hot.cfg`).
- **4× supersampled anti-aliased Switch button icons (`A=Cross`):** all 23 Orbis BC3/DXT5 controller icons are swapped **at runtime** via `o2o_replace_texture_in_place` — zero modifications to game archives on SD.
- **Automatic language detection:** reads Switch 2 system language with manual override (`Auto`/`EN`/`ES`/`FR`) in the tune menu; UI renders in Spanish for Spanish locales and English otherwise.
- **Clean `Quit Game` exit:** drains lifted threads cleanly before returning to Horizon OS / hbmenu.

## Tune Menu & Screenshots

- Open / close the live Tune Menu overlay in game: **`L3 + R3`**
- Toggle HUD-only (FPS / frame time / resolution / preset / `APM=0`): **`L + R + Plus`**

> *Screenshot placeholder:* This repository avoids committing copyrighted game captures. To add a local capture for your own docs/fork, place it at `docs/screenshots/tunemenu.png` and link it here.

## Quick Start — Windows Wizard

Double-click [`build_me1.bat`](build_me1.bat) (or run `python build_me1.py`).

The wizard automatically loads [`VERSION`](VERSION) (`0.2.2`), [`games/me1/build-config.json`](games/me1/build-config.json), and the generic UI in `deps/orbis-ounce/tools/o2o_wizard.py`:

1. **Select your MELE dump root** (e.g. `<dump>/` containing `ME1/LTCG-BioGame.elf` and `sce_sys/icon0.png`) — or click **`Elegir .elf…`** and select `ME1/LTCG-BioGame.elf` directly (the wizard climbs back to the dump root automatically).
2. **Logo preview** extracts `sce_sys/icon0.png` immediately and resizes it to `256×256` (`Pillow` recommended for preview/resizing).
3. **Toolchain check** verifies `devkitA64`, `elf2nro`, `nacptool`, and `PS4Recomp` (Windows or WSL).
4. **NACP metadata** is generated with `title`, `author: aignis`, and `version` from [`VERSION`](VERSION).
5. **SD copy instructions** are printed at the end.

### SD Card Layout (Switch 2)

```text
sdmc:/
├── switch/
│   └── O2O-ME1-v0.2.2.nro       # Generated NRO
└── me1/
    ├── ME1/                     # Copy from <dump>/ME1/ (BioGame/..., etc.)
    ├── tune-hot.cfg             # Created by Tune Menu (delete if upgrading from old presets)
    ├── lang.cfg                 # Optional manual language override
    └── runs/                    # Runtime telemetry & crash logs
```

> **Do NOT copy** `ME2/`, `ME3/`, or the root `eboot.bin` (LE Launcher) to `sdmc:/me1/`.

## Repository Structure

```text
orbis-ounce-mele/
├── VERSION                          # Single source of truth for NRO version (0.2.2)
├── build_me1.bat                    # Double-click Windows launcher for the wizard
├── build_me1.py                     # Python launcher forwarding to deps/orbis-ounce
├── deps/
│   └── orbis-ounce/                 # Git submodule: generic Orbis → Ounce runtime & tools
├── docs/
│   ├── dynres-native-controller.md  # RE notes on native DynRes & APM=0 policy
│   └── orbis-ounce-split.md         # Split architecture notes
└── games/
    └── me1/
        ├── build-config.json        # Profile, dump checks, SD guide & source layout
        ├── extract_icon.py          # Extracts 256×256 icon from user's dump
        ├── patches/
        │   └── me1-compose-patches.json  # Declarative ELF binary patches
        ├── renderer/                # UE3 shadow/depth/R32 passes & Switch icon data
        ├── runtime/                 # ME1-specific wraps & UE3 runtime helpers
        ├── tools/                   # ue3_pkg.py, native_pass replay & me1_tanda_ctl
        └── tune_menu/               # ME1 settings table, presets, hooks & host tests
```

## Building from Source

```bash
git clone --recursive https://github.com/aignis/orbis-ounce-mele.git
```

Or if already cloned:

```bash
git submodule update --init --recursive
```

To link a full playable `.nro`, you must also supply locally:
- **`corpus/`** — the 466 lifted `code_*.o` objects generated from your own legal `ME1/LTCG-BioGame.elf` using `PS4Recomp` + `scripts/assemble-lift.ps1`.
- **`providers/`** — the 3 static archives (`libouncevk.a`, `libguest_profiler_switch.a`, `libgcc.a`).

## Known Issues & Pending Improvements

- **Wizard end-to-end build:** `build_me1.bat` currently automates steps 1–4 (dump validation, logo extraction, toolchain check, `.nacp` generation) and outputs exact SD copy steps; invoking `PS4Recomp` corpus generation and `build/build_nro.py` directly from the GUI button is planned.
- **LE Launcher:** paused; video intro renders (`BWLogo1.bik`, 413 frames verified), but Scaleform hits an oversized `MeshCache::allocBuffer` request before reaching the interactive menu.
- **ME2 & ME3:** not yet started.
- **hbmenu author display:** `author: "aignis"` is written to all 16 NACP slots and verified by `check_nro.py`, though some hbmenu builds may still display `"unknown author"` depending on cache/reader version.
- **Provenance JSONs:** historical build logs/pin JSONs inside `deps/orbis-ounce/build/noncorpus/` retain old build-machine path strings (`/home/icasula/...`) as provenance records (not credentials).

## Reporting Bugs & Logs

When reporting an issue, please attach **only non-proprietary diagnostic data**:

1. **NRO metadata:** version (e.g. `v0.2.2`), `build_id`, SHA-256, and `orbis-ounce-mele` + `deps/orbis-ounce` commit SHAs.
2. **Runtime logs from your SD card:**
   - `sdmc:/me1/runs/<build_id>/<run_id>/` (especially `t8-telemetry.log` and the final lines before any crash/hang).
   - `sdmc:/me1/tune-hot.cfg` and `sdmc:/me1/lang.cfg` (if present).
3. **Environment & repro:** docked vs handheld, selected preset (`Original` / `Performance` / `Portable`), scene/location, language, and exact steps to reproduce.

> **Never upload** game archives (`*.xxx`, `*.pcc`, `*.bik`), `LTCG-BioGame.elf`, `eboot.bin`, `corpus` `.o` files, `savedata/`, or cryptographic keys.

## Contributing

1. **Engine / renderer / generic wizard changes** → contribute to [**orbis-ounce**](https://github.com/aignis/orbis-ounce).
2. **ME1 / MELE-specific code** (settings table, icons, patches, dump validation, ME2/ME3 bringup) → contribute here.
3. Run host verification before submitting a PR:
   ```bash
   # Tune menu core + ME1 hooks unit test (Linux / WSL)
   g++ -std=c++20 -O2 \
     -Ideps/orbis-ounce/runtime/tune_menu -Igames/me1/tune_menu \
     deps/orbis-ounce/runtime/tune_menu/tune_menu_core.cpp \
     deps/orbis-ounce/runtime/tune_menu/tune_menu_bridge.cpp \
     games/me1/tune_menu/me1_system_settings_table.cpp \
     games/me1/tune_menu/me1_tune_hooks.cpp \
     games/me1/tune_menu/test_tune_menu_core.cpp \
     -o /tmp/test_tune_menu_core && /tmp/test_tune_menu_core
   ```
4. Never commit game files, screenshots containing copyrighted assets, local IPs, or personal paths.

## License

Licensed under **GPL-3.0** — see [LICENSE](LICENSE).
