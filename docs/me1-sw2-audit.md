# `me1-sw2` archive readiness audit

Audit date: 2026-12-22. Scope: read-only comparison of `V:\masseffect\me1-sw2`, `V:\masseffect\orbis-ounce`, and `V:\masseffect\orbis-ounce-mele`. No build or test was run.

## Verdict

**Safe to archive after preserving local Git state and removing the active build-time dependency on the `me1-sw2` checkout.** Do not delete, rename, or make the checkout unavailable yet: the current `orbis-ounce` build scripts still point into it for the guest corpus, generated inputs, and validation; `orbis-ounce-mele/deps/orbis-ounce` carries the same dependency. `orbis-ounce-mele` already contains the inspected runtime and tool implementations, so the primary remaining blocker is input/dependency packaging and stale references, not the named runtime fixes.

## Git state and preservation risks

- `me1-sw2` is on `master` at `1013e3302b048aec49e2a7f40f3397114fe8ddd8`.
- Versus `origin/master` (`2cabaa8da00fba03aa1b6503b78c3a96fec745b5`), local `master` is **8 commits ahead and 117 behind**. It is not a clean, current archival snapshot.
- `integration/me1` is at `4cc2aa17a89179fc6b80ba3e28ef3f0b576fd13a`, tracking `origin/integration/me1` at the same commit.
- `refactor/o2o-phase1` is at `0607fdb455bc8b986ece56c2aef4adad7b0f02` (local branch; checked-out in a linked worktree).
- At least **42 local branches** were listed (including `master`, `integration/me1`, and `refactor/o2o-phase1`); the repository also has a very large set of remote-tracking branches. Preserve the repository/history rather than exporting only `master`.
- Six worktrees are registered: the primary checkout plus five linked worktrees (four branch worktrees and one detached `build-nro` worktree). Inspect and preserve their uncommitted state before pruning/removing any worktree.
- The primary checkout has untracked `NO-BORRAR/`. It contains input/evidence material referenced by the build and should be inventoried and copied or deliberately archived before any cleanup. No tracked dirty files were reported in the primary `me1-sw2` checkout.
- `orbis-ounce` itself has seven tracked modified runtime/config files. `orbis-ounce-mele` has modified/untracked ME2 docs and code. Those working-tree changes are outside this audit’s write scope and mean the compared trees are not clean baselines.

## Named fix/tool parity

| Item | Finding in successor trees | Status |
|---|---|---|
| `BPBLOB17`, active L5/L6/L7 caches, `L7BIG2`, `L5L7KEY` | `me1-sw2` history contains merge commits for BPBLOB17, L7BIG2 and L5L7KEY; topic branches also include dynamic L7 4x and L5/L7 descriptor-key commits. Successor sources retain UE3 BP/runtime files under `orbis-ounce-mele/deps/orbis-ounce/runtime/switch/source` and ME1-specific sources/configuration in `games/me1`. | Functionality migrated; verify exact feature flags/configuration in the packaged build before relying on all optimizations being enabled. |
| `SEMAWAKE` | `me1-sw2` has a merged targeted waiter wakeup commit. Successor includes `lift_threads.c` in the embedded `deps/orbis-ounce` runtime. | Migrated source present. |
| `F76190` | `me1-sw2` has merged native wrapper fix; successor contains `games/me1/runtime/fn_f76190_wrap.S` and `fn_f76190_native.c`. | Migrated. |
| `CBCFGLDR` | `me1-sw2` history has a merge for CBCFGLDR; successor source has the UE3 BP runtime family and ME1 build configuration. | Migrated; source-level symbol is not necessarily kept under the historical label. |
| `t3670` / `lift_overlay.c` | Overlay implementation is in the successor runtime tree. | Migrated. |
| `t4660` / `tune_menu` | `orbis-ounce-mele/games/me1/tune_menu/` contains the menu implementation and tests. | Migrated. |
| `dynres` | ME1 tune menu/settings sources implement DynRes settings, host feed, and config behavior. | Migrated. |
| `me1-compose-patches.json` | No evidence found that this exact filename is required by the successor flow; composition/build configuration appears to have evolved. | Confirm no operator recipe still consumes the old manifest before pruning historical material. |
| `macho_asm_to_elf.py` | Present in `orbis-ounce/tools` and `orbis-ounce-mele/deps/orbis-ounce/tools`. The corpus builder refers to the repo-local tool. | Migrated. |
| `aerolib.csv` | Import tooling expects `data/aerolib.csv`; the dependency is in the successor dependency tree. | Data dependency migrated; keep it with the tool. |
| `hosrun` gate | Successor has `tools/gate_nro.py` and related NRO/build checks. Direct `hosrun` use may be an external environment/runtime prerequisite, rather than a missing code file. | Gate logic present; host-provided binary/runtime remains external if used. |
| `libvideocore-source.a` | Successor `build/build_nro.py` explicitly handles stale `libvideocore-source.a` and `archive-inputs`. | Build artifact/source archive concern remains tied to local build inputs; confirm reproducible regeneration or retain the required archive inputs. |

## References and dependency classification

The requested searches found extensive references in `orbis-ounce` and its embedded copy at `orbis-ounce-mele/deps/orbis-ounce`.

### Already migrated (safe)

- Runtime sources, ME1 `F76190` wrapper/native implementation, ME1 tune menu and DynRes, assembly conversion script, import tooling, `aerolib.csv`-style input path, and NRO gate/check scripts exist in successor trees.
- `orbis-ounce-mele` has a full embedded `deps/orbis-ounce` tree; the overlap is intentionally vendored and does not by itself mean it needs the external `me1-sw2` checkout.

### External binary/data/tool dependency

- `aerolib.csv` is data consumed by import-map tooling; retain the successor copy and verify it is populated.
- `hosrun` is an externally supplied runtime/tool if invoked by a local gate workflow; it is not shown as a source file that must be copied from `me1-sw2`.
- Guest corpus objects and `NO-BORRAR` evidence/input files are external data relative to tracked source. `orbis-ounce/build/noncorpus/corpus.json` records hashes under `/mnt/v/masseffect/me1-sw2/NO-BORRAR/corpus/`, and `check_build_inputs.py` defines `NO-BORRAR` as canonical input. These inputs are **not safe to discard** until relocated, explicitly retained as an archival data bundle, or proven reproducibly regenerable from a separately preserved source.
- References to `/mnt/c/Program Files/Go/bin/go.exe` are host-specific fallback tooling, not a dependency on the `me1-sw2` repository itself.

### Code/recipe dependency to move or rewrite before taking `me1-sw2` offline

- `orbis-ounce/build/build_nro.py` expects Git ancestry/ref `integration/me1`, resolves Windows and WSL paths, and resolves source worktree metadata around that repository.
- `orbis-ounce/tools/clean_out.py` hard-codes `V:/masseffect/me1-sw2/out` and `/mnt/v/masseffect/me1-sw2/out`.
- `orbis-ounce/build/noncorpus/verify_renderer.py` hard-codes `/mnt/v/masseffect/me1-sw2`.
- `orbis-ounce/tools/check_build_inputs.py` hard-codes `NO-BORRAR` under the canonical `me1-sw2` checkout.
- `orbis-ounce/tools/build_f2b_corpus.py` probes the `me1-sw2` root and expects `tools/macho_asm_to_elf.py` there as an input path, despite the converter also existing in the successor.
- `orbis-ounce/tools/verify_patch.py` defaults `--repo` to `/mnt/v/masseffect/me1-sw2`.
- `orbis-ounce-mele/deps/orbis-ounce` inherits these recipes and paths. Additional historical evidence scripts under `orbis-ounce-mele/deps/orbis-ounce/scripts` reference `me1-sw2/out` directly.
- `build/noncorpus/corpus.json` contains absolute `NO-BORRAR/corpus` paths and SHA-256 values. Rewrite it to a repo-relative or configurable input root when moving the corpus.

The dependency references are recipe/configuration dependencies, not all active runtime links. Still, they make a clean archive/offline operation unsafe until recipes resolve against the successor or a deliberately retained data bundle.

## Prioritized checklist

1. **Preserve Git state:** retain all refs/branches and record the six worktree states; explicitly save the eight `master`-only commits and the untracked `NO-BORRAR/` contents. Do not equate the current local `master` with `origin/master`.
2. **Move or formalize build inputs:** inventory the exact files consumed from `NO-BORRAR` and `out`; place required corpus/data in a stable archive or successor-controlled input bundle, with hashes and regeneration instructions.
3. **Remove checkout coupling:** update hard-coded paths/defaults and the `integration/me1` ancestry expectation in both `orbis-ounce` and the vendored `orbis-ounce-mele/deps/orbis-ounce` copy; use repo-relative/configurable roots.
4. **Confirm external tools/artifacts:** document where `hosrun` comes from and how `libvideocore-source.a`/`archive-inputs` are produced or retained.
5. Once those are done, freeze `me1-sw2` as an immutable history/archive and leave its historical refs accessible.

