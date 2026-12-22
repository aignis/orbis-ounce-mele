# ME2-only HLE import coverage

## Scope and method

This maps the 24 ME2-only dynamic imports listed by the local ME1/ME2 ELF comparison in [me2-compatibility.md](me2-compatibility.md). Names were looked up in the local `me1-sw2/data/aerolib.csv` NID database. Provider inspection covered `orbis-ounce/runtime/switch/source/sw_libc_shims125.c` and the vendored `renderer/base133/base/core/libraries` source. The ME2 executable was not run.

## NID resolution and provider evidence

| ELF import library | NID | Resolved name | Provider finding |
| --- | --- | --- | --- |
| libSceAjm | `-qLsfDAywIY` | `sceAjmBatchWait` | No `sceAjm` handler or provider found in scanned Ounce source. |
| libSceAjm | `7jdAXK+2fMo` | `sceAjmBatchJobRunSplitBufferRa` | No handler/provider found. |
| libSceAjm | `AxoDrINp4J8` | `sceAjmInstanceCreate` | No handler/provider found. |
| libSceAjm | `MHur6qCsUus` | `sceAjmFinalize` | No handler/provider found. |
| libSceAjm | `Q3dyFuwGn64` | `sceAjmModuleRegister` | No handler/provider found. |
| libSceAjm | `RbLbuKv8zho` | `sceAjmInstanceDestroy` | No handler/provider found. |
| libSceAjm | `Wi7DtlLV+KI` | `sceAjmModuleUnregister` | No handler/provider found. |
| libSceAjm | `dl+4eHSzUu4` | `sceAjmInitialize` | No handler/provider found. |
| libSceAjm | `dmDybN--Fn8` | `sceAjmBatchJobControlBufferRa` | No handler/provider found. |
| libSceAjm | `fFFkk0xfGWs` | `sceAjmBatchStartBuffer` | No handler/provider found. |
| libkernel | `1FGvU0i9saQ` | `scePthreadMutexattrSetprotocol` | Generic pthread prefix path exists in shim; it returns success for matching names, so this is a no-op compatibility stub, not protocol behavior. |
| libkernel | `FXPWHNk8Of0` | `scePthreadAttrGetschedparam` | Generic pthread prefix path exists and returns success; output semantics need inspection/validation. |
| libkernel | `LwG8g3niqwA` | `sceKernelDlsym` | Specific dynamic symbol lookup implementation not confirmed in scanned shim; unresolved. |
| libkernel | `cQke9UuBQOk` | `sceKernelMunmap` | Mentioned in shim operation path around memory release; needs exact implementation path verification. |
| libkernel | `wzvqT4UqKX8` | `sceKernelLoadStartModule` | No specific implementation confirmed; unresolved. |
| libc | `KdP-nULpuGw` | `fgets` | Standard C symbol name; library assignment is ELF-provided. A matching shim implementation was not confirmed. |
| libc | `NL836gOLANs` | `fopen_s` | Standard C symbol name; matching shim implementation not confirmed. |
| libc | `YNzNkJzYqEg` | `strncpy_s` | Standard C symbol name; matching implementation not confirmed. |
| libc | `kHg45qPC6f0` | `strncat` | Standard C symbol name; matching implementation not confirmed. |
| libc | `sOOMlZoy1pg` | `wcsrtombs` | Standard C symbol name; matching implementation not confirmed. |
| libSceAudioOut | `GrQ9s4IrNaQ` | `sceAudioOutGetPortState` | Shim has a named AudioOut handler with state output path (`sw_libc_shims125.c`, around line 3270); appears behaviorful, not just registration. |
| libSceAudioOut | `w3PdaSTSwGE` | `sceAudioOutOutputs` | No matching `Outputs` handler seen; existing handler is `sceAudioOutOutput` singular. Verify whether signature/alias is covered before claiming support. |
| libSceFios2 | `bDupEgbQ6Fk` | `sceFiosFileDeleteSync` | Fios handler covers generic delete operation via operation dispatch; it returns success without a demonstrated deletion for this path, so stub-like. |
| libSceFios2 | `n5TUlwdhGSA` | `sceFiosDirectoryDeleteSync` | Same generic delete path; implementation evidence indicates stub-like success, not a confirmed directory removal. |

## Assignment checks and caveats

The library column above is the ELF import assignment, taken from the raw library ID metadata. The NID database resolves names only. In this image, `DT_SCE_IMPORT_LIB` (0x61000015) maps ID 56 to libc and ID 55 to libkernel; symbol suffix `#3#F` decodes to ID 55, while `#4#2` decodes to ID 56. This places the standard C symbols in libc and the `sce*` imports in libkernel. The 24 imports are grouped as 10 Ajm, 5 libkernel, 5 libc, 2 AudioOut, and 2 Fios2. This corrects the reversed libc/libkernel grouping in the earlier report text.

A source grep is not a full runtime dispatch proof. The shim uses operation enums and name-to-operation tables, and some handlers are generic prefix fallbacks. Exact ABI, output structure semantics, module registration, and reachable dispatch for every NID still need confirming. In particular Ajm has no provider evidence, `sceAudioOutOutputs` differs from the singular existing handler, and Fios delete operations appear stubbed.

## Practical implications

- Audio codec/job API coverage is the largest clearly absent area: all 10 Ajm imports lack a provider in the scanned code.
- Audio output has partial provider evidence, but the plural Outputs import needs alias/dispatch verification.
- Pthread attribute imports can resolve through generic no-op compatibility behavior; this does not establish correct scheduling or mutex protocol semantics.
- Fios imports are close to existing filesystem coverage, but deletion semantics remain unproven.
- The 5 library-assigned libc/kernel symbols need symbol-level mapping to actual shim operation IDs before marking them supported.

## Next checks

1. Inspect the complete `ME2/LTCG-BioGame.elf` import records and confirm each library/NID association (the comparison report supplies counts; preserve the original import metadata if available).
2. Trace the HLE operation registration table and dispatch for the unresolved libc/kernel imports and AudioOut plural symbol.
3. Implement or deliberately stub Ajm with documented return/async semantics, then test ME2 startup and audio playback on target hardware.

## Follow-up verification: library metadata and audio paths

The ELF import records distinguish the library and module identifiers: `DT_SCE_IMPORT_LIB` (tag `0x61000015`) maps a library ID to the library name; the import symbol's `#<id>` suffix selects that library. The module tag `0x6100000f` is a separate field and must not be used to assign a NID to a library. The 24 names above are independently resolved from the NID column in `me1-sw2/data/aerolib.csv`; the library grouping follows the ME2 import record parser's library-ID mapping. The names themselves are not evidence of library assignment. In particular, standard C-looking names are not reclassified based on name.

The repository also has a curated name list in `orbis-ounce/runtime/switch/source/lift_audio_imports.inc`. `lift_audio_diag.c` uses this list only to recognize and count calls whose names start `sceAjm`, `sceNgs2`, or `sceAudio3d`; it does not implement Ajm calls. `lift_dispatch.c` records the resulting diagnostic index around HLE dispatch. Thus the presence of Ajm names in the include file is telemetry vocabulary, not HLE coverage.

The same distinction matters for AudioOut: public runtime source has real `sceAudioOutOutputs` and `sceAudioOutGetPortState` branches in `lift_hle_io.c` (around lines 659 and 724 respectively); the plural Outputs import is not merely an unknown alias. The path handles output parameters/port state, with audio operations recorded in diagnostics. `lift_audio_diag.c` is instrumentation, not the implementation. Exact runtime compatibility with ME2 call arguments/state remains untested.

The libc/libkernel rows above use raw ELF library IDs, not inferred function spellings. Source evidence for exact handling of `sceKernelDlsym`, `sceKernelLoadStartModule`, and the ordinary C functions remains incomplete in this report; no successful support claim is made for those based only on the name database. Likewise, Ajm has no dispatch/provider evidence in the checked public build sources, despite being listed in the audio diagnostic include.

