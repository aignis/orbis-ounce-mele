# ME2 → ME3 bring-up recipe

Use this as the order of work for a new title. Keep all generated lift/build/probe output under that title's `out/` tree. Recompute every image-specific address and size from the selected ELF; ME2 values below are examples, not ME3 defaults.

## 1. Diff imports before implementing HLE

From `orbis-ounce-mele` (PowerShell; substitute the actual dump paths):

```powershell
python tools/me_import_diff.py <ME1-SELF-or-ELF> <ME3-SELF-or-ELF> --json out/me3-import-diff.json
```

The parser expects the PS4 SELF layout used by ME1/ME2. Resolve each reported NID against `me1-sw2/data/aerolib.csv`; the CSV gives names, while the ELF metadata assigns libraries. `DT_SCE_IMPORT_LIB` is tag `0x61000015`. Do not confuse it with module tag `0x6100000f` or infer library from a C-looking function name. Track common/import-only sets and confirm IDs from the raw library records.

## 2. Lift and make AArch64 link inputs

Run the same PS4Recomp lift/export flow used for ME2, preserving `code_*_reg.c`, `guest_modules.c`, and the generated guest image in the title output. Convert lifted Mach-O assembly with the repository converter (`tools/macho_asm_to_elf.py`) and compile converted assembly for the Switch target:

```sh
python tools/macho_asm_to_elf.py <lifted-input> <converted-output>
clang.exe --target=aarch64-none-elf -march=armv8.5-a -c <converted.S> -o <converted.o>
```

Use the converter's actual input/output options for the checked-out revision (`-h`); do not silently substitute host-target objects. At final link, exclude macOS `trampoline_arm64.o` and `code_*_reg.c` compilation units: they are host/macOS glue, not Switch objects. Keep the generated `code_*` implementation objects. Preserve the final object response file/map so unresolved and duplicate symbols can be traced.

## 3. Add a profile and catalog entry

Create `games/me3/profile.json` and add a `me3` entry in `games/catalog.json` (`profile`, exact `elf_relpath`, status/notes). Derive profile fields from the exact selected `guest_image.bin` and process metadata. ME2 reference values:

```json
"guest_image": { "path": "guest_image.bin", "size": 44175360 },
"process_param": "0x2600000",
"entry_guest_va": "0x80"
```

ME2's image size is `0x02a18000`; verify byte count with `stat`/`Get-Item`, not a rounded segment size. Preserve **all three** `tls_modules[]` descriptors from the lift/profile. ME2 uses `{id:1,image_offset:0x2600060,init_size:0,total_size:0x20,alignment:8,tls_offset:0x20}`, `{id:2,image_offset:0x27d4020,init_size:0,total_size:0x40,alignment:8,tls_offset:0x60}`, and `{id:3,image_offset:0x2a18020,init_size:0x180,total_size:0x480,alignment:0x10,tls_offset:0x4e0}`. Ensure each worker TLS allocation reaches module 3's end (`0x4e0 + 0x480`), including alignment; a single ME1 TLS block is insufficient.

## 4. Wire guest calls and imports

Build the guest dispatch table from the real rows in every `code_*_reg.c`:

```c
recomp_register_fn(guest_va, fn_...);
```

The ME2 table is ~78,540 rows. Sort/deduplicate guest VAs and make `recomp_lookup_guest` perform the real lookup; never leave it as a zero-returning shim. If using open addressing, size/probe it for the actual load factor and probe limit (ME2 found a >16-slot probe requirement); test worst-case slots and lookup misses.

Route HLE imports by reading the imported names in `guest_modules.c` and mapping their guest call-site addresses to stable name offsets. Store offsets into a static string pool rather than runtime pointers, avoiding dynamic pointer relocations in generated bridge tables. Keep import library ID and NID/name as separate facts.

## 5. Preserve the three startup fixes

- Call the guest `libc` initializer before any guest `malloc`; otherwise libc allocator state is uninitialized and the first allocation can fail.
- Implement `sceKernelGetProcParam` to return the profile's `process_param` (ME2: guest VA `0x2600000`), not zero. `libc.prx` initialization reads this.
- `scePthreadMutexInit` exposed an opaque sync handle/guest pointer collision: guest code later dereferences `[RAX+0x20]`. Keep a valid guest pointer in the mutex slot and store the host sync handle in a side table keyed by that pointer. Do not write an opaque host handle where the guest expects addressable memory.

## 6. Probe, then move from boot0 to the real renderer

First produce a minimal boot0 NRO and run the local automated gate. The ME2 helper pattern is:

```sh
python tools/me2_boot_probe.py out/me2-boot/O2O-ME2-boot0.nro --out out/me2-boot/probe12 --timeout 60
python <orbis-ounce>/scripts/check_nro.py <NRO> --require-icon
```

`me2_boot_probe.py` invokes `qemu-aarch64-static -L /usr/aarch64-linux-gnu` on `me1-sw2/NO-BORRAR/gate/hosrun`, with `HOS_CPU_CORES=6`, `HOS_LOG_LEVEL=info`, `HOS_BANK_MEMORY_SIZE=0x140000000`, and stages the NRO at `<probe>/sdmc/switch/<name>`. It writes `hosrun.log` and `result.json`; inspect both and require the expected first output/exit state. Stage the **game image** separately at `<probe>/sdmc/<game>/guest_image.bin` (ME2: `sdmc/me2/guest_image.bin`) when the NRO runtime reads it; the helper's NRO staging alone does not provide it. Preserve the exact-size image and title data tree.

Treat boot0 bridges as diagnostics only. Once guest entry and HLE routing are stable, replace the boot-only renderer stubs/bridges with the real `libvideocore-source.a` path and its matching generated inputs, then rebuild and re-run `check_nro.py --require-icon` plus the `hosrun` probe. For Switch 2 captures, use the existing `tanda.py` automation to install/launch and capture; record build hash, title, route, and output artifacts. Do not call a boot0 probe a renderer capture: the ME2 artifacts establish `hosrun` boot0 probing, not a completed full ME2 renderer capture.

## Final checklist

- [ ] Import diff and NID/library mapping saved; no `0x6100000f`/`0x61000015` mix-up.
- [ ] Exact guest image byte size, process parameter, entry, and every TLS descriptor recorded.
- [ ] Every real registration row linked; lookup is non-stub and covers observed probe depth.
- [ ] HLE sites use stable string offsets; libc init precedes allocations; proc-param and mutex fixes retained.
- [ ] NRO icon/gate check and `hosrun` logs/results saved; game image staged at the runtime path.
- [ ] Renderer archive is real, not boot0 bridges; Switch 2 `tanda.py` capture is separately recorded.
