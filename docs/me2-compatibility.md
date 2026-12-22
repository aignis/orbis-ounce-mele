# ME2 compatibility assessment

## Evidence inspected

The available local dump is `UP0006-CUSA19500_00-METR000000000000-A0100-V0100` (US, base package/version A0100-V0100). It contains separate `ME1` and `ME2` trees, with `ME2/BioGame` and its own content and DLC layout. The ME1 root executable is `ME1/LTCG-BioGame.elf`. No second update or region was available for comparison. No proprietary game data was copied.

The `orbis-ounce-mele` repository currently has a dedicated `games/me1` layer (build config, patch manifest, runtime hooks and renderer code). Its README lists ME2 as planned/not started. Inspection of the ME1 layer shows numerous address/function-specific hooks and exact-byte patch expectations; these cannot be assumed to match ME2.

## Static comparison (CUSA19500 A0100-V0100)

Both files are containers with an embedded little-endian ELF64 header at offset 0x160. Running readelf directly at byte zero misses the header. The figures below come from the program headers and the mapped dynamic metadata, without running either title.

| Field | ME1 | ME2 |
| --- | ---: | ---: |
| Path under dump | ME1/LTCG-BioGame.elf | ME2/LTCG-BioGame.elf |
| Container bytes | 47,985,713 | 47,313,957 |
| Machine / program headers | x86-64 / 11 | x86-64 / 11 |
| Distinct DT_NEEDED names | 54 | 54 |
| Distinct named undefined dynamic symbols | 702 | 711 |
| Unique to this game | 15 | 24 |

The DT_NEEDED sets match exactly. The intersection contains **687** full imported symbol identifiers (96.6% of ME2). Comparing only the NID before the first separator gives the same counts. This measures overlap, not implemented HLE coverage.

| ME2-only import library | Additional identifiers |
| --- | ---: |
| libSceAjm | 10 |
| libkernel | 5 |
| libc | 5 |
| libSceAudioOut | 2 |
| libSceFios2 | 2 |

Prioritize checking the 12 audio-related imports against the existing runtime. Check each of the 24 identifiers for implemented behavior versus a stub before estimating bring-up cost. The next test should cover audio initialization and file reads separately from the renderer.

Container SHA-256 fingerprints for reproducing this comparison:

- ME1: `e6e610e7d4497e9b7867e9ca8288394499fba9cf7a9aed3c7bbeeca06bfa978b`
- ME2: `fc51d8ab8716fe97a9d2da5c1e4b14db591946a2523e7200dbe96055ca20b557`

## Compatibility conclusion

ME2 is a separate title executable and content tree, so the existing ME1 executable patches and game-specific hooks should be treated as incompatible until individually validated. Some platform integration may be reusable: the Ounce host, loader/build flow, controller/input plumbing, tune menu framework, and generic GPU/renderer services. These are candidates for reuse only after checking their interfaces and ME2 behavior.

Likely game-specific work includes executable identification and patch addresses, UE3 function/layout assumptions, render/depth/occlusion interception, scene capture/replay assumptions, game-specific settings, asset/package lookup, and startup/shutdown behavior. Shared engine lineage does not establish binary ABI or renderer equivalence.

## Risks and evidence limits

- Matching identifiers do not verify signatures, behavior, runtime calls or ABI. Exports were not compared.
- The local package provides only one build/version. Update and regional variants may differ.
- Static metadata cannot establish runtime stability, rendering correctness, DLC behavior, performance, or save compatibility.
- Treat every ME1 address/signature as unverified for ME2. Any port should fail closed on executable identity and expected bytes.

## Suggested milestones

1. Map the 24 additional imports to HLE providers, check for stubs and document missing behavior.
2. Verify ME2-specific interfaces and data structures before enabling any shared hooks.
3. Start with a minimal ME2 launch and logging build using only proven common host services; add rendering hooks incrementally with exact-signature guards.
4. Validate menus, gameplay, transitions, DLC, save loading, and clean exit on target hardware; record results separately from ME1.

This report is a source-tree and package inventory, not a compatibility test or a claim that ME2 currently runs.
