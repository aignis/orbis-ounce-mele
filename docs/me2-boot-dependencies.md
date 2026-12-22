# ME2 boot dependency triage

## Evidence available

`out/me2-boot/lift/hle_report.txt` is a static PS4Recomp HLE inventory for the local ME2 lift. It reports 1,563 unique imported names: 655 host shim, 872 linked PRX, 3 defined, and 33 unresolved names across 34 relocations; weak-null count is zero. It explicitly omits runtime `dlsym` names and syscall IDs computed in registers. This is a static inventory, not evidence that the program has entered `_start` or completed startup.

The report’s unresolved symbols are not the 24 ME2-only imports in `me2-hle-coverage.md`. They are:

| Library | Unresolved symbols |
| --- | --- |
| libSceHttp (9) | `sceHttpsFreeCaList`, `sceHttpsGetSslError`, `sceHttpSetResolveRetry`, `sceHttpSetCookieRecvCallback`, `sceHttpSetResolveTimeOut`, `sceHttpsSetSslVersion`, `sceHttpsGetCaList`, `sceHttpSetInflateGZIPEnabled`, `sceHttpsUnloadCert` |
| libSceNpToolkit2 (5) | NIDs `7IHg-sW3Ez8`, `BNYc2zKvxyM`, `s5o2MRVhjkA`, `sZ8FuTrbhUc`, `xJIUb8Mfpqc` (report did not resolve names) |
| libSceNpTus (4) | `sceNpTusGetMultiSlotVariableAAsync`, `sceNpTssGetDataAsync`, `sceNpTssCreateNpTitleCtxA`, `sceNpTusSetMultiSlotVariableAAsync` |
| libkernel (4) | `sceKernelNanosleep`, `sceKernelAddHRTimerEvent`, `sceKernelFcntl`, `scePthreadCancel` |
| libSceNet (3) | `sceNetResolverAbort`, `sceNetShowNetstat`, `sceNetShowIfconfig` |
| libSceJson2 (2) | mangled `sce::Json::MemAllocator::notifyError` and `sce::Json::Initializer::initialize` |
| libSceNpManager (2) | `sceNpInGameMessagePrepareA`, `sceNpInGameMessageSendDataA` |
| libScePosix (2) | `sleep`, `pthread_attr_setschedparam` |
| libSceVideoOut (1) | `sceVideoOutSubmitChangeBufferAttribute` |
| libSceVoice (1) | `sceVoiceDisconnectIPortFromOPort` |

A separate source artifact exists at `out/me2-boot/lift/main.c`. It creates a host thread, initializes VFS and dispatch, loads `guest_image.bin`, installs hardcoded TLS module layout and process parameters, starts preloaded modules, then calls guest entry `fn_0x80`. It hardcodes the dump root, names the executable `LTCG-BioGame.elf`, and embeds ME2 TLS addresses. This is a PC/app bootstrap source artifact; no successful run log or boot result was found in the accessible output directory.

## Startup impact assessment

The HLE report says `unresolved: 33 (34 relocs)`, `weak null: 0`. If its classification means missing strong symbols needed by eager RELA/JUMP_SLOT processing, any one can prevent runtime initialization before `_start`, regardless of whether game logic later calls the function. The report alone does not establish exact relocation type, lazy/eager binding, or whether the linker deliberately defers unresolved strong imports. Therefore treat the set as a link/loader blocker until checked against relocation records and loader policy; do not dismiss the networking/NP entries as gameplay-only based on their names.

The 24 ME2-only imports are a separate compatibility delta: 10 Ajm, 2 AudioOut, 2 Fios2, 5 libc, 5 libkernel. The current HLE report’s unresolved list does not include them, so its provider/link configuration apparently resolves them through the lifted HLE/PRX set. Resolution is not proof of correct semantics. Ajm/audio still need implementation validation; see `me2-hle-coverage.md`.

## Host path initialization to adapt

The existing Switch runtime source is strongly ME1-wired. `orbis-ounce/runtime/switch/source/runtime_lift.c` loads `sdmc:/me1/guest_image.bin`; its entry comments require `/me1/ME1/`. `lift_guest_arena.c` contains ME1 app path/filename assumptions; `lift_nro_io.c` maps data under `sdmc:/me1/ME1/`. `runtime_lift.c` and the adjacent HLE/diagnostic layers use many `me1_*` names, macros and ME1-specific subsystems. For an ME2 first-entry experiment, parameterize guest image/data roots and executable identity, retain generic HLE functions where their contracts match, and omit ME1 address hooks, patches, and scene/renderer functions until independently validated.

`out/me2-boot/lift/main.c` is a useful host bootstrap reference but hardcodes TLS addresses (`0x2600060`, `0x27d4020`, `0x2a18020`) and process image base (`0x2600000`) extracted for this ME2 image. Recompute these from the exact selected ME2 executable/build rather than copying ME1 values. The reported static entry is `_start` / `fn_0x80`.

## Next concrete checks

1. Compare every unresolved NID plus symbol suffix in the report to actual ELF relocation records; verify each import’s strong/weak binding and whether loader startup resolves it eagerly.
2. Ask the HLE owner to map the five unresolved NpToolkit2 NIDs and the Json2 symbols, and confirm whether linked PRX placeholders are intentional.
3. Run only a minimal PC bootstrap after creating a clean ME2 config/output directory; first success marker should be runtime init, then VFS/module init, then immediately before and after `recomp_enter_guest(ctx, fn_0x80)`. Do not claim boot from `hle_report.txt` alone.
4. For Switch reuse, parameterize paths in `runtime_lift.c`, `lift_guest_arena.c`, and `lift_nro_io.c`; make TLS/process identity ME2-specific; leave ME1-only hooks disabled.


## Cross-check against the 24 ME2-only imports

A direct NID search of `out/me2-boot/lift/hle_report.txt` found **zero overlap** with the 24 ME2-only import NIDs listed in `me2-hle-coverage.md`. Thus the HLE report's 33 unresolved symbols are a separate set; their unresolved status says nothing about whether the 24 additional imports have correct runtime semantics. The no-overlap result is a static text comparison, not a runtime test.
