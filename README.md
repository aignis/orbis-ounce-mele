<div align="center">

# 🚀 orbis-ounce-mele

**Mass Effect Legendary Edition (ME1) game layer for [orbis-ounce](https://github.com/aignis/orbis-ounce) — PS4 (Orbis) → Switch 2 (Ounce).**

<p>
  <img src="https://img.shields.io/badge/Game-ME1%20(CUSA19500)-0B5ED7?style=for-the-badge" alt="ME1 CUSA19500">
  <img src="https://img.shields.io/badge/Version-0.2.5-6F42C1?style=for-the-badge" alt="Version 0.2.5">
  <img src="https://img.shields.io/badge/Target-60%20FPS%20%40%201080p-2EA043?style=for-the-badge" alt="60 FPS 1080p">
  <img src="https://img.shields.io/badge/Clocks-APM%3D0%20(No%20OC)-0EA5E9?style=for-the-badge" alt="APM=0 No OC">
  <img src="https://img.shields.io/badge/License-GPL--3.0-2EA043?style=for-the-badge" alt="GPL-3.0">
</p>

<p>
  <a href="#-supported-games--versions">Supported Versions</a> •
  <a href="#-performance--highlights">Highlights</a> •
  <a href="#-quick-start-windows-wizard">Wizard</a> •
  <a href="#-sd-card-layout">SD Layout</a> •
  <a href="#-known-issues--roadmap">Known Issues</a> •
  <a href="#-reporting-bugs--logs">Bugs & Logs</a> •
  <a href="#-credits--open-source-attributions">Credits</a>
</p>

</div>

> [!IMPORTANT]
> **Legal Disclaimer:** This repository contains **no** proprietary game files, firmware, SDK binaries, or cryptographic keys. You must provide your own legally dumped copy of *Mass Effect Legendary Edition*.

---

## 🎮 Supported Games & Versions

| Title | Region / Content ID | Tested Version | Executable | Status |
| :--- | :--- | :--- | :--- | :--- |
| **Mass Effect 1** | US (`UP0006-CUSA19500_00-METR000000000000`) | `A0100-V0100` (v1.00) | `ME1/LTCG-BioGame.elf` (`45.8 MB`) | ![Playable](https://img.shields.io/badge/Status-Playable-2EA043?style=flat-square) Docked & handheld |
| **LE Launcher** | US (`CUSA19500`) | `A0100-V0100` | `eboot.bin` (`9.4 MB`) | ![In Progress](https://img.shields.io/badge/Status-Paused-D29922?style=flat-square) Intro renders; Scaleform loop open |
| **Mass Effect 2** | US (`CUSA19500`) | — | — | [Static assessment](docs/me2-compatibility.md) |
| **Mass Effect 3** | US (`CUSA19500`) | — | — | ![Planned](https://img.shields.io/badge/Status-Not%20Started-6E7681?style=flat-square) |

> [!NOTE]
> Other regions/updates have **not** been tested yet. Binary patches in [`games/me1/patches/me1-compose-patches.json`](games/me1/patches/me1-compose-patches.json) verify exact expected instruction bytes and **fail closed** on mismatched executables.

---

## ⚡ Performance & Highlights

- **60 FPS @ `1920×1080` docked** in light/menu scenes (measured `59.9–60.0 FPS`, `16.7 ms` frame time, `GPU ~10.8–11.1 ms`, `CP ~0.6–1.3 ms` in Options/menu scenes).
- **Native Automatic Dynamic Resolution (`Original` preset)** with race-free host frame-time feeding ([`docs/dynres-native-controller.md`](docs/dynres-native-controller.md)) — scales down smoothly under GPU load (observed down to `~604p` at `17.3 ms`) while keeping **full-screen output**.
- **Stock clocks only (`APM=0`)** — zero overclocking or APM overrides.
- **Live presets (`Original`, `Performance`/`Ligero`, `Portable`/`Portátil`)** with consistent `tune-hot.cfg` persistence.
- **4× supersampled anti-aliased Switch button icons (`A=Cross`)** — all 23 Orbis BC3/DXT5 controller icons are swapped **at runtime** via `o2o_replace_texture_in_place` (zero changes to game archives on SD).
- **Automatic language detection** from Switch 2 system settings with manual override (`Auto` / `EN` / `ES` / `FR`); Tune Menu UI renders in Spanish for Spanish locales and English otherwise.
- **Clean `Quit Game` exit** — drains lifted threads cleanly before returning to Horizon OS / hbmenu.

---

## 🎛️ Tune Menu & Screenshots

- Open / close the live Tune Menu overlay: **`L3 + R3`**
- Cycle minimal, debug and hidden HUD: **`L + R + Plus`**

| Options Menu · 59.9 FPS @ 1080p · Switch Icons (`A=Cross`) | Clean `Quit Game` Dialog · 60.0 FPS · `APM=0` |
| :---: | :---: |
| ![ME1 Options menu with HUD and Switch icons](docs/screenshots/me1-options-hud-switch-icons.jpg) | ![ME1 Quit Game dialog at 60 FPS](docs/screenshots/me1-quit-dialog-60fps.jpg) |

> *Captured directly on Nintendo Switch 2 (`TUNEMENU12-CONTROL-ME1`, docked, `APM=0`). Note: `TUNEMENU13` / `O2O-CLEAN-ME1` upgrades these button icons with 4×-supersampled anti-aliasing.*

---

## 🪄 Quick Start (Windows Wizard)

Install Pillow in the Python environment running the wizard (`python -m pip install Pillow`). NRO generation requires a prepared WSL build directory and existing build inputs. A clean-clone build from the dump alone is still in development. Use `build_me1.bat --check-only --dump "PATH"` for a preflight check.

Double-click **[`build_me1.bat`](build_me1.bat)** (or run `python build_me1.py`).

It launches the English/Spanish wizard in `deps/orbis-ounce/tools/o2o_wizard.py` preconfigured with [`VERSION`](VERSION) (`0.2.5`) and [`games/me1/build-config.json`](games/me1/build-config.json):

1. **Select your MELE dump root** (or click **`Elegir .elf…`** and pick `ME1/LTCG-BioGame.elf` — the wizard climbs to the dump root automatically).
2. **Logo 256×256** is extracted immediately from `sce_sys/icon0.png` with a live preview.
3. **Toolchain check** verifies `devkitA64`, `elf2nro`, `nacptool`, and `PS4Recomp`.
4. **NACP metadata** is generated with `title`, `author: aignis`, and `version` from [`VERSION`](VERSION).
5. **Final verification** checks the new NRO, metadata and embedded 256x256 baseline JPEG before publishing the file and displaying the SD copy guide.

---

## 💾 SD Card Layout

```text
sdmc:/
├── switch/
│   └── O2O-ME1-v0.2.5.nro       # Generated NRO
└── me1/
    ├── ME1/                     # Copy from <dump>/ME1/ (BioGame/..., etc.)
    ├── tune-hot.cfg             # Created by Tune Menu (delete if upgrading from old presets)
    ├── lang.cfg                 # Optional manual language override
    └── runs/                    # Runtime telemetry & crash logs
```

> [!WARNING]
> **Do NOT copy** `ME2/`, `ME3/`, or the root `eboot.bin` (LE Launcher) to `sdmc:/me1/`.

---

## 🛠️ Building from Source

```bash
git clone --recursive https://github.com/aignis/orbis-ounce-mele.git
```

<details>
<summary><b>📂 Repository Structure & External Inputs</b></summary>

```text
orbis-ounce-mele/
├── VERSION                          # Single source of truth for NRO version (0.2.5)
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

To link a full playable `.nro`, provide locally:
- **`corpus/`** — 466 lifted `code_*.o` objects generated from your own legal `ME1/LTCG-BioGame.elf` using `PS4Recomp` + `scripts/assemble-lift.ps1`.
- **`providers/`** — 3 static archives (`libouncevk.a`, `libguest_profiler_switch.a`, `libgcc.a`).

</details>

---

## ⚠️ Known Issues & Roadmap

- **Wizard full corpus assembly:** `build_me1.bat` defaults to English (with a live `EN / ES` switch) and supports `--run-corpus` (`PS4Recomp`) and `--build-dir` (`build_nro.py` end-to-end link); assembling `code_*.s` → `.o` automatically via `assemble-lift.ps1` can be wired as a next step.
- **LE Launcher:** paused; `BWLogo1.bik` intro renders (413 frames verified), but Scaleform hits an oversized `MeshCache::allocBuffer` request before reaching the menu.
- **ME2:** [static compatibility assessment](docs/me2-compatibility.md) only. **ME3:** not started.
- **hbmenu author display:** `author: "aignis"` is written to all 16 NACP slots and passes `check_nro.py`, though some hbmenu builds may still display `"unknown author"`.
- **Provenance JSONs:** historical build logs/pin JSONs inside `deps/orbis-ounce/build/noncorpus/` keep old build-machine path strings (`/home/icasula/...`) as provenance records (not credentials).

---

## 🐛 Reporting Bugs & Logs

Please attach **only non-proprietary diagnostic data**:

1. **NRO metadata:** version (e.g. `v0.2.5`), `build_id`, SHA-256, and `orbis-ounce-mele` + `deps/orbis-ounce` commit SHAs.
2. **Runtime logs from SD:** `sdmc:/me1/runs/<build_id>/<run_id>/` (especially `t8-telemetry.log` and the final lines before a crash/hang), plus `tune-hot.cfg` and `lang.cfg` if present.
3. **Environment & repro:** docked vs handheld, preset, scene/location, language, and steps to reproduce.

> [!WARNING]
> **Never upload** game archives (`*.xxx`, `*.pcc`, `*.bik`), `LTCG-BioGame.elf`, `eboot.bin`, `corpus` `.o` files, `savedata/`, or cryptographic keys.

---

## 🤝 Contributing

- **Generic engine / renderer / wizard changes** → [**orbis-ounce**](https://github.com/aignis/orbis-ounce).
- **ME1 / MELE-specific changes** (settings table, icons, patches, dump checks, ME2/ME3 bringup) → **this repo**.

```bash
# Run host unit tests (Linux / WSL)
g++ -std=c++20 -O2 \
  -Ideps/orbis-ounce/runtime/tune_menu -Igames/me1/tune_menu \
  deps/orbis-ounce/runtime/tune_menu/tune_menu_core.cpp \
  deps/orbis-ounce/runtime/tune_menu/tune_menu_bridge.cpp \
  games/me1/tune_menu/me1_system_settings_table.cpp \
  games/me1/tune_menu/me1_tune_hooks.cpp \
  games/me1/tune_menu/test_tune_menu_core.cpp \
  -o /tmp/test_tune_menu_core && /tmp/test_tune_menu_core
```

---

## 🙏 Credits & Open-Source Attributions

| Project | Role in `orbis-ounce-mele` | License |
| :--- | :--- | :--- |
| [**orbis-ounce**](https://github.com/aignis/orbis-ounce) | Generic PS4 (Orbis) → Switch 2 (Ounce) runtime, Vulkan/PM4 renderer, menu core & wizard (`deps/orbis-ounce`). | GPL-3.0 |
| [**shadPS4**](https://github.com/shadps4-emu/shadPS4) | Shader recompiler & `video_core` renderer heritage (via `orbis-ounce`). | GPL-2.0+ |
| **PS4Recomp** | x86-64 → AArch64 static recompiler used to lift `ME1/LTCG-BioGame.elf`. | Upstream |
| [**ooz**](https://github.com/powzix/ooz) | Kraken / Oodle decompression decoder used for UE3 archives (via `orbis-ounce`). | GPL-3.0 |
| [**devkitPro / devkitA64 / libnx / libounce**](https://devkitpro.org/) | Switch 2 compiler toolchain, `elf2nro`, `nacptool`, and Horizon OS libraries. | GPL / ISC |
| **Switch Button Icons [Essential pack] (Community)** | Vector SVG source for the 4×-supersampled anti-aliased Switch controller button icons (`A=Cross`). | Community pack |
| [**Pillow**](https://python-pillow.org/) | Required JPEG conversion & live icon preview in `extract_icon.py` and the Windows wizard. | HPND |

---

## 📄 License

Licensed under **GPL-3.0** — see [LICENSE](LICENSE). Third-party components retain their respective original licenses.
