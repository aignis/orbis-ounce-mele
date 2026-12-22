# ME2 Switch 2 NRO boot plan

## Scope and build shape

Build a separate ME2 profile/NRO from `orbis-ounce` runtime plus `orbis-ounce-mele` generated ME2 lift inputs. Do not change the default ME1 profile. ME1’s `games/me1/build-config.json` is package metadata and selects 466 corpus objects, the ME1 patch manifest, and ME1-specific tune/runtime/renderer sources; `build_nro.py` builds from immutable `integration/me1` and seals inputs. A ME2 build therefore needs a separate config/profile and generated input set, rather than relabeling the ME1 build. The checked-in ME1 config declares `ME1/LTCG-BioGame.elf`, data under `ME1/BioGame`, and SD layout `/me1/ME1/`.

## Exact runtime assumptions to parameterize/gate

| File:line | ME1 assumption | ME2 profile action |
|---|---|---|
| `runtime/switch/source/o2o_config.h:8,16,20` | SD roots `sdmc:/me1/`, `ME1/`, and no-slash variant | Profile-owned root and game folder (`sdmc:/me2/`, `ME2/`) |
| `runtime/switch/source/lift_guest_arena.h:8,11` | 3584 MiB arena and fixed `LIFT_TLS_OFF=0x02FEF000` | Keep arena pending capacity check; TLS must use profile table (guest TCB base may remain a separate host TCB) |
| `runtime/switch/source/lift_guest_arena.c:113-130` | init threads with one TLS offset, argv `/app0/ME1/LTCG-BioGame.elf`, TCB self pointers | Set executable `/app0/ME2/LTCG-BioGame.elf`; initialize all ME2 guest TLS modules and exact module TLS offsets/sizes |
| `runtime/switch/source/runtime_lift.c:6,19-22` | ME1-specific startup comments and paths | Replace comments/docs along with profile wiring; functional paths below are authoritative |
| `runtime/switch/source/runtime_lift.c:183,500-524` | link-time `_fn_0x80` entry and guest prologue target | Resolve generated ME2 `fn_0x80` symbol / guest entry profile; assert matching generated corpus symbol |
| `runtime/switch/source/runtime_lift.c:706` | image read `sdmc:/me1/guest_image.bin` | `sdmc:/me2/guest_image.bin`; reject wrong size/hash before execution |
| `runtime/switch/source/runtime_lift.c:632` | optional marker `sdmc:/switch/me1-walk.enable` | Gate ME1 diagnostic marker by profile or rename to game-neutral |
| `runtime/switch/source/lift_nro_io.c:7,1027-29` | ME1 data-root mapping and path smoke-check | Build VFS host root from profile; test ME2 root and guest image |
| `runtime/switch/source/lift_dispatch.c:363` | hardcoded guest read at `0x259ab00` for guard diagnostic | Verify this is ME1-only; disable or express as profile optional guard probe |
| `runtime/switch/source/lift_dispatch.c:204-206,278-340` | ME1 import/name tables and optional ME1_AUDIO dispatch | Use ME2 generated import table and HLE routing; disable game-specific hooks by profile |
| `runtime/switch/source/sw_libc_shims125.c` (multiple; import dispatch) and `runtime/switch/source/lift_hle_io.c:615-785` | ME1-focused HLE, including audio paths guarded by `ME1_AUDIO` | Confirm all ME2 imports have correct providers/semantics; don’t infer correctness from link resolution |

The runtime has many ME1 names for shared scheduler, diagnostics, and compatibility APIs; those names alone are not all boot blockers. Audit/gate address-specific hooks and assumptions before enabling game code. The supplied ME2 lift reports process parameter base `0x2600000` (same as ME1 expectation), entry `0x80`, and modules: `{1,0x2600060,0,0x20,8,0x20}`, `{2,0x27d4020,0,0x40,8,0x60}`, `{3,0x2a18020,0x180,0x480,0x10,0x4e0}`. Its `guest_image.bin` is 44,175,360 bytes (0x02a18000). ME1 runtime currently uses a single host TLS offset; do not mistake it for guest module TLS layout.

## Minimal profile interface

Use one immutable descriptor passed to runtime init (default descriptor remains ME1):

```c
typedef struct {
    const char *profile_id, *sd_root, *game_dir, *guest_elf;
    uint64_t image_size, process_param, entry_guest_va;
    const LiftTlsModule *tls; size_t tls_count;
    bool enable_game_hooks; /* ME2 false until individually ported */
} LiftGameProfile;
```

Prefer descriptor fields over scattered macros. If current build constraints require macros, define `LIFT_PROFILE_ME2` and map `O2O_DATA_ROOT`, `O2O_HOST_ROOT`, image path, argv ELF, `LIFT_ENTRY_GUEST_VA`, process-param, and TLS table from that selection. Generate/select corpus/import data in the build manifest; don’t compile ME1 patches/runtime hooks into the ME2 target.

## First-boot verification sequence

1. Minimal profile build with renderer/game patches and ME1 address hooks off; include only generated ME2 corpus, common runtime, import tables, and required providers. Record inputs/build manifest and output hash.
2. Run `scripts/check_nro.py` on the produced NRO; retain report and confirm program metadata, segment bounds, entry references, and no malformed/overlapping ranges.
3. Copy ME2 dump folder as-is to `sdmc:/me2/ME2/`; put exactly the 44,175,360-byte image at `sdmc:/me2/guest_image.bin`. Confirm the adjacent ME1 tree is untouched. ME1 dump has `ME1/BioGame` and `ME1/LTCG-BioGame.elf`; ME2’s sibling tree likewise contains `ME2/BioGame` and `ME2/LTCG-BioGame.elf` (same names under a distinct root).
4. Run `tools/me2_boot_probe.py <nro>` through hosrun/qemu using the expected SD fixture; retain complete first-run stdout/stderr. Probe must report correct profile/image, arena loaded, TLS/process-param initialized, and entry transfer. Treat crash/early exit as failure; the first guest log is the acceptance artifact. Then repeat on Switch 2 hardware.

## Risks / blockers

1. **TLS/entry correctness:** ME2 has three TLS modules, including libc TLS template at module 3. Mapping only ME1’s fixed TLS base or using wrong generated symbol can crash before useful guest logs despite image loading.
2. **Ajm/audio and 24 ME2-only imports:** `me2-boot-dependencies.md` counts 24 imports (10 Ajm, 2 AudioOut, 2 Fios2, 5 libc, 5 libkernel). HLE report resolution is not semantic coverage. `sw_libc_shims125.c` / `lift_hle_io.c` need explicit routing and behavior checks; Ajm/audio can block boot if init is eager or stall later startup.
3. **ME1-only address hooks and memory assumptions:** guard probe at `0x259ab00`, fixed TLS, ME1 import tables/patches and path roots can corrupt or misroute ME2. Disable game-specific hooks until catalogued; verify guest image bounds and module TLS ranges against the 3584 MiB arena.

Separate concern: `me2-boot-dependencies.md` flags 33 unresolved symbols (34 relocations), distinct from those 24 imports. Determine relocation/eager binding behavior before claiming NRO initialization can reach `_start`.
