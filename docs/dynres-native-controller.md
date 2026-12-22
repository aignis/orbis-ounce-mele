# ME1 Native Dynamic Resolution Controller (RE & Switch 2 Feed)

Reverse-engineered from `guest_image.bin` (PS4 ME1 UE3) and verified against `TUNEMENU7` (`switch-nx2.elf`, commit `a4013d7b5`).

## 1. Entry Point & Gating (`0xe47c15..0xe47c9a`)

Base struct: `FSystemSettingsData = 0x276FDA8` (`GSystemSettings = 0x276FDA0`).

At `0xe47c15`:
1. `[0x27569a0] != 0`
2. `DynResEnabled` (`+0x588`, `0x2770330`) `!= 0`
3. View flag `byte [rax+0x20] & 0x40 != 0`
4. `r15d == 0`
5. Branch on `DynResUseFixedScale` (`+0x57c`, `0x2770324`):
   - `!= 0` (fixed): `scale = DynResFixedPct (+0x580) * 0.01f`, stores to `[r14+0x550]`, multiplies unscaled view `W/H` (`r12`/`rbx`) into `rcx`/`[rbp-0x140]`.
   - `== 0` (auto): jumps to `0xe48dd5`, computes `scale`, stores to `[r14+0x550]`, and jumps back to `0xe47c77`.

Both branches flow into the exact same `rcx`/`[rbp-0x140]` -> `FSceneView` constructor (`+0x68/+0x6C` scaled, `+0x70/+0x74` unscaled). Therefore the final-copy destination patches in `build/noncorpus/compose.py` (commit `a4013d7b5`, `L_fn_0x1229960_loc_0x122a955+0x12c` and `L_fn_0x1229960_loc_0x122ad6f+0xa0`) apply identically to both fixed and automatic modes.

## 2. `FSystemSettingsData` DynRes Fields (`+0x554..+0x58C`)

Defaults dumped from `0x149dda8..0x149ddfe` (`0x1d566e0`, `0x1d66020`, `0x1d566f0`):

| Offset | Address | Type | Default | Role |
|---|---|---|---|---|
| `+0x554` | `0x27702fc` | `float` | `50.0` | `CurMinPct` — active minimum % (read at `0xe4903f`) |
| `+0x558` | `0x2770300` | `float` | `50.0` | `CurMaxPct` — active maximum % (read at `0xe49047`, `0xe490d4`, `0xe51f93`) |
| `+0x55c` | `0x2770304` | `float` | `100.0` | `MinPctPerf` — copied to `+0x554` on non-Neo PS4 by `0x16c65f5` |
| `+0x560` | `0x2770308` | `float` | `100.0` | `MaxPctPerf` — copied to `+0x558` on non-Neo PS4 by `0x16c65f5` (`DynResMaxPctQuality` in table) |
| `+0x564` | `0x277030c` | `float` | `100.0` | `MinPctQuality` — copied to `+0x554` on Neo by `0x16c65b6`, checked at `0xe4909c` |
| `+0x568` | `0x2770310` | `float` | `100.0` | `MaxPctQuality` — copied to `+0x558` on Neo by `0x16c65b6` (`DynResMaxPct` in table) |
| `+0x56c` | `0x2770314` | `float` | `33.3` | `TargetGpuFrameTimeMs` — overwritten to `16.6667` (60fps) or `33.3333` (30fps) by `0x16c65c7..0x16c666a` |
| `+0x570` | `0x2770318` | `int32` | `8` | `MinChangeWaitFrames` — frames before committing a non-forced scale change (`0xe4911d`) |
| `+0x574` | `0x277031c` | `float` | `2.0` | `HysteresisPct` — deadband % around current scale (`0xe48fb0..0xe49005`) |
| `+0x578` | `0x2770320` | `int32` | `2` | `MinHistoryCount` — consecutive frames over target before early exit (`0xe48e84`, `0xe48ece`) |
| `+0x57c` | `0x2770324` | `uint32` | `0` | `DynResUseFixedScale` (`0`=auto, `1`=fixed) |
| `+0x580` | `0x2770328` | `float` | `67.0` | `DynResFixedPct` (percentage `50..100`) |
| `+0x584` | `0x277032c` | `uint32` | `0` | Unused at runtime (only zeroed by `0x149ddf7` at boot); repurposed as host feed slot in `TUNEMENU8` |
| `+0x588` | `0x2770330` | `uint32` | `0` | `DynResEnabled` (set to `1` by `0x16c659a`) |
| `+0x58c` | `0x2770334` | `uint32` | `1` | Separate flag (set by `0x164c5a8`) |

Note: `0x16c65ed..0x16c666a` copies `(+0x55c, +0x560)` to `(+0x554, +0x558)` on non-Neo PS4 (`0x269deb4 == 0`). Since the binary defaults for `+0x55c..+0x568` are all `100.0f`, the native range is locked to `100%` (or `90%..100%` in-game) unless the min/max fields are explicitly set.

## 3. Native Controller Algorithm (`0xe48dd5..0xe49154`)

1. Reads `uint32_t gpu_cycles = *(uint32_t*)0x276af60` (redirected to `0x277032c` in `TUNEMENU8`).
2. Converts to ms: `frame_ms = (double)gpu_cycles * GSecondsPerCycle (0x2686590) * 1000.0`.
3. Appends `(cur_scale [r14+0x550], frame_ms)` to a 16-entry ring buffer (`[r14+0x488..0x507]`, idx `[r14+0x54c]`, count `[r14+0x548]`).
4. Loops backwards with weight `0.9^k` (newest=1.0):
   - `ideal_k = sqrt((TargetGpuFrameTimeMs * 0.9) / frame_ms_k) * scale_k`
   - Tracks consecutive frames with `frame_ms_k > TargetGpuFrameTimeMs`; stops early once streak reaches `MinHistoryCount (+0x578)`.
   - `target_scale = sum(w_k * ideal_k) / sum(w_k)`.
5. If every inspected frame exceeded `TargetGpuFrameTimeMs` (`ebx == edi`): forces immediate update (`r14b = 1`, resets history count `[r14+0x548] = 0`, `new_scale = target_scale`).
6. Otherwise applies hysteresis deadband (`HysteresisPct`, default `2.0%`):
   - Ignore changes inside `[cur * (1 - H/100), cur * (1 + H/100)]`.
   - Scaling **up** (`target > cur`): smoothed `new_scale = cur + 0.9 * (target - cur)`.
   - Scaling **down** (`target < cur`): immediate `new_scale = target`.
7. Lower/upper clamp (`0xe4903f..0xe490f5`):
   - `min_pct = min(CurMinPct, CurMaxPct)`.
   - Calls `0x1c78e80()` (in-game check). If non-zero: `min_pct_eff = min_pct * 0.9`. (On Neo with `[0x27764ac]==0`, additionally floors to `66.66%` if `MinPctQuality < min_pct*0.9`; on non-Neo PS4 `0x269deb4==0`, uses `min_pct * 0.9`.)
   - **Important:** `CurMinPct = 50.0` would allow `45.0%` in-game. Setting `CurMinPct = 56.0f` guarantees `min_pct_eff >= 50.4%`.
   - Clamps `new_scale` to `[min_pct_eff / 100.0f, CurMaxPct / 100.0f]`.
8. Commits `new_scale` to `[r14+0x550]` immediately if forced (`r14b == 1`), else after `[r14+0x554] >= MinChangeWaitFrames (+0x570)`.

## 4. Why It Cannot Work As-Is on Switch 2

1. **Invalid timing source (`0x276af60`)**: The sole writer of `0x276af60` is `0xa45132`:
   ```
   gpu_cycles = ((end_ts - start_ts) / sceGnmGetGpuCoreClockFrequency()) / GSecondsPerCycle
   ```
   With `earlyflip_c2=ON` (`LIFT_EARLYFLIP_C2 == 1`), `renderer/base133/layers/09/liverpool.cpp:2806-2816` writes `GetGpuClock64()` / `GetGpuPerfCounter()` **synchronously on the CP thread**, not when the GPU completes execution. Thus `0x276af60` measures CPU submission time against a constant 800 MHz clock, not actual GPU or wall frame time.
2. **Race if host writes `0x276af60` directly**: `0xa45132` overwrites `0x276af60` every frame from the guest render thread, so a host write to `0x276af60` would alternate between CP submission time and real frame time.
3. **Locked default range**: `MinPctPerf/MaxPctPerf/MinPctQuality/MaxPctQuality` all default to `100.0f`.

## 5. Solution Implemented in `TUNEMENU8`

Instead of replacing the engine controller with a host-side loop, we run the **real native controller** (`DynResUseFixedScale=0`) with a minimal, race-free timing feed:

1. **Two-instruction patch in `build/noncorpus/compose.py`**:
   At `L_fn_0xe477e0_loc_0xe48dd5 + 0`:
   - Before: `mov x16, #0xaf60; movk x16, #0x276, lsl #16` (`0x276af60`)
   - After: `mov x16, #0x032c; movk x16, #0x277, lsl #16` (`0x277032c`, unused `FSystemSettingsData + 0x584`)
   - Leaves `0xa45132` untouched (other readers such as `stat unit` / GPU time queries keep working) and leaves all 4 `a4013d7b5` final-copy destination patches untouched.
2. **Host-side frame-time feed (`me1_dynres_feed_tick`)**:
   - Runs every present tick in `me1_tune_present_tick` (even when the menu is closed) when `DynResUseFixedScale == false`.
   - Applies EMA (`alpha = 0.25`) to host wall frame time clamped to `[1.0, 100.0] ms` (prevents single-frame shader hitches from collapsing resolution, while sustained load drops smoothly).
   - Reads guest `GSecondsPerCycle` (`0x2686590`), validates `1e-12 < GSecondsPerCycle < 1.0`, converts to `uint32_t` cycles clamped to `[1, 2e9]`, and writes to `0x277032c`.
3. **Safe bounds & configurable target**:
   - Enqueues `CurMinPct=56.0`, `CurMaxPct=100.0`, `MinPctPerf=56.0`, `MaxPctPerf=100.0`, `MinPctQuality=56.0`, `MaxPctQuality=100.0`, and `TargetGpuFrameTimeMs` on preset Original / auto mode.
   - `CurMinPct=56.0` keeps the `0.9x` in-game effective floor at `50.4%` (`>= 50%`).
   - Target frame time defaults to `sw2.fps_limit`: `60 -> 16.667 ms`, `40 -> 25.0 ms`, `30/Off -> 33.333 ms` (effective engine target `0.9x = 30.0 ms`).
   - Optional override file `sdmc:/me1/tune-dynres.cfg` supports `target_ms=`, `target_fps=`, `min_pct=`, `max_pct=`, `wait_frames=`, `hysteresis_pct=`.

## 6. APM / Clocks Policy (No Overclock)

By explicit project decision, we **do not modify Switch 2 APM modes, clocks, or overclocking** (`APM=0`) in order to avoid stressing or affecting the console hardware. Clock/APM tuning remains documented strictly as a potential future avenue to study only if hardware performance cannot otherwise meet target requirements.
