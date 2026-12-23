# ME2 Switch 2 Bring-Up — Informe Técnico Completo del Crash en `vkCmdDraw` (`sw2-seventysixth` → `sw2-ninetysecond`)

## 1. Resumen Ejecutivo
- **Hito alcanzado**: En `sw2-ninetyfirst` (saltando `0xbd41d865_0`), Mass Effect 2 renderizó **vídeo real 1080p (`load_f01_a.bik`, Normandy SR-2)** en Switch 2 real durante **60+ segundos** (`56.4M` HLE calls, `ME2_VO_FLIP n=690`, llegando a `Wwise_Main_Menu_Streaming.afc`). En `sw2-eightythird` pasaron **50/50** pipelines gráficos distintos (incluyendo mallas 3D de 3.600–6.216 vértices, `QuadList`, `TriangleList`, `TriangleStrip`, MRT `nca=2..3`, y depth/stencil `zf=3 sf=1`).
- **Tu diagnóstico anterior acertó de lleno**:
  - **Descriptores nulos DESCARTADOS al 100%** (`sw2-eightieth`, `sw2-eightyfirst`, `sw2-ninetysecond` sustituyeron TODOS los `SAMPLED_IMAGE`, `STORAGE_BUFFER` y `ClipPlanes` nulos por handles válidos y **siguió muriendo igual** en Draw #1).
  - **`cmdbuf.draw(0, 1, 0, 0)` PASA**, mientras que **`cmdbuf.draw(4, 1, 0, 0)` MUERE** (`sw2-seventyeighth`) → el fallo está 100% dentro de `nvk_CmdDraw` / `nvk_flush_gfx_state` tras el early-return de `vertexCount == 0`.
- **Reproducer mínimo hallado (7 bytes en SPIR-V)**:
  - `GraphicsPipelineKey`, `RenderState`, `DynamicState` y el fragment shader (`d601b0c9_0.spv` vs `_1.spv`, **0 bytes de diferencia**) son **100% idénticos** entre Draw #1 (muere) y Draw #2 (pasa).
  - La **única diferencia** entre el pipeline que muere (`0x271ab0e95ebb5436`) y el que pasa (`0xb41f63e58d7b55e5`) son **7 bytes en el vertex shader SPIR-V** (`bd41d865_0.spv` vs `bd41d865_1.spv`): dos `OpVectorShuffle 0 0 0 0` en `_0` frente a `4 5 6 7` / `4 5 0 1` en `_1`.
  - El mismo patrón exacto se repite en el segundo shader que falla (`40be20ae_0.spv` vs `_1.spv`: **4 bytes de diferencia**, un `OpVectorShuffle 0 0 0 0` vs `4 5 6 1`).

---

## 2. Los 3 únicos Vertex Shaders que fallan (hasta `td=1434`)
Todos los draws que mueren en todo el arranque de ME2 pertenecen a una de estas 3 permutaciones de vertex shader:

1. **`vs 0xbd41d865 perm=0`** (`hvs=0xbd47ad03f5a`, `hfs=0xd6010a5940c`, pipeline `0x271ab0e95ebb5436`) — muere en `td=1, 3, 5, ...`
   - Hermano que pasa: `0xbd47ad03f25` (`perm=1`, pipeline `0xb41f63e58d7b55e5`).
2. **`vs 0x40be20ae perm=0`** (`hvs=0x40cc4f01b6d`, `hfs=0`, pipeline `0xacf295be390c273f`, depth-only `nca=0 zf=3 sf=1 idx=1`) — muere en `td=688/694/1270`
   - Hermano que pasa: `0x40cc4f01b6a` (`perm=1`).
3. **`vs 0x06497794 perm=1`** (`hvs=0x65305c26a7`, `hfs=0x3f5f13216ae`, `idx=1 v=624 nca=1 zf=3 sf=1`) — muere en `td=1434`
   - Hermano que pasa: `0x65305c26a6` (`perm=0`).

### Diff byte-a-byte de `sc-v1-f47412435939-a563032ef7239cca.pack`
- `d601b0c9_0.spv` vs `d601b0c9_1.spv`: **0 diffs** (bit-a-bit idénticos).
- `g_0x271ab0e95ebb5436.key` vs `g_0xb41f63e58d7b55e5.key`: **2 diffs** (solo los dos bytes del hash de stage `0c->0f`, `5a->25`).
- `bd41d865_0.spv` vs `bd41d865_1.spv`: **7 bytes de diferencia** — dos `OpVectorShuffle`: `0 0 0 0` (en `_0`) vs `4 5 6 7` / `4 5 0 1` (en `_1`).
- `40be20ae_0.spv` vs `40be20ae_1.spv`: **4 bytes de diferencia** — un `OpVectorShuffle`: `0 0 0 0` (en `_0`) vs `4 5 6 1` (en `_1`).
- Ficheros extraídos en disco:
  - `V:\masseffect\orbis-ounce-mele\out\me2-boot\sw2-seventyseventh\pack-dump\`
  - `V:\masseffect\orbis-ounce-mele\out\me2-boot\sw2-eightythird\0x0000000040be20ae_0.spv`
  - `V:\masseffect\orbis-ounce-mele\out\me2-boot\sw2-eightyfourth\me2-cache.pack`

---

## 3. Matriz completa de pruebas en Switch 2 (`sw2-seventysixth` → `sw2-ninetysecond`)

| Run | Cambio probado | Resultado |
|---|---|---|
| `sw2-seventysixth` | Dump completo de `GraphicsPipelineKey`/`RenderState`/`DynamicState` en Draw #1 | `prim=6 poly=2 clip=1 dclip=1 dclamp=1 nca=1 mrt=1 cbm=f lop=204 zf=0 sf=0 cb0f=10 bl0=0` — muere en `cmdbuf.draw(4,1,0,0)` |
| `sw2-seventyseventh` | Saltar #1/#3, volcar #1–#5 lado a lado | Todo el estado idéntico salvo `hvs`/`hfs`/`iv0`; #2/#4 pasan, #5 muere |
| `sw2-seventyeighth` | `cmdbuf.draw(0, 1, 0, 0)` en #1 | **#1 PASA** (`after_draw`), #2 pasa, #3 (`draw(4,1,0,0)`) muere → crash dentro de `nvk_CmdDraw` tras `vertexCount == 0` |
| `sw2-seventyninth` | Volcar `set_writes[0..5]` | En #1/#3: `sw[1]` (`b=2 SAMPLED_IMAGE`) `iv=0`, `sw[4]` (`b=0 STORAGE_BUFFER`) `buf=0`, `sw[5]` (`b=5 ClipPlanes`) `buf=0`. En #2: `sw[1]`/`sw[4]` válidos, `sw[5]` `buf=0` |
| `sw2-eightieth` | Sustituir `STORAGE_BUFFER` nulo (`sw[4]`) por stream buffer de 256B a cero | Sigue muriendo en #1 |
| `sw2-eightyfirst` | Sustituir `SAMPLED_IMAGE` nulo (`sw[1]`) por `VkImageView` válido | Sigue muriendo en #1 (sin `svcBreak`, sin `me2-exc.txt`) |
| `sw2-eightysecond` | Saltar `(hvs=0xbd47ad03f5a, hfs=0xd6010a5940c)` | **60+ s vivo**, `56.7M` HLE calls, `VO_FLIP n=690`, llega a `Wwise_Main_Menu_Streaming.afc`, muere en `0x40be20ae_0` |
| `sw2-eightythird` | Añadir tracking `ME2_PIPE_FIRST` | **50/50 pipelines pasan** (`td=1..1269`), muere en `#51` (`0x40be20ae_0`, `hfs=0 nca=0 zf=3 sf=1 idx=1`) |
| `sw2-eightyfourth` | Saltar `0xbd47ad03f5a` + `0x40cc4f01b6d` | Pasa `td=1271..1433`, muere en `#52` (`0x06497794_1`) |
| `sw2-eightyfifth` | `lower_buffer_format_to_raw.cpp`: evitar `OpVectorShuffle 0 0 0 0` → `vec4(0,0,0,0)` (pack aparcado) | Recargó ficheros sueltos de `/me1/t8-cache/CUSA19500/sc-v1-f47412435939/` |
| `sw2-eightysixth` | Aparcados pack Y directorio suelto → **cold compile** (`Preloaded 0 pipelines`) | Sigue muriendo en #1 (`0xbd41d865_0`) |
| `sw2-eightyseventh` | `lower_buffer_format_to_raw.cpp`: devolver `ir.CompositeConstruct(components)` + log `ME2_LBF_ZERO_SWZ` | Se disparó **111 veces** antes de `ME2_TOP_DRAW #1`, sigue muriendo en #1 |
| `sw2-eightyeighth` | Guard genérico `ME2_SKIP_NULL_VS_BUF` (`dstBinding == 0`) | Capturó automáticamente los 346 draws de `0xbd41d865_0`, murió en `td=694` (`0x40be20ae_0`) |
| `sw2-eightyninth` | Trackear `g_me2_has_null_vs_guest_buf` solo en `Vertex` | No saltó porque `sw[4]` (`b=0`) es `Fragment` (`st=0 i=0 bt=0 pgm=d601b0c9`) |
| `sw2-ninetieth` | Trackear `g_me2_has_null_vs_guest_buf` en cualquier stage gráfico | Capturó los 346 draws de `0xbd41d865_0`, murió en `td=688` (`0x40be20ae_0`) |
| `sw2-ninetyfirst` | Dump `ME2_PF_SW` por pipeline | **VÍDEO REAL 1080p DE ME2 (`load_f01_a.bik`, Normandy SR-2) EN SWITCH 2** (en verde porque se saltaron los draws impares `0xbd41d865_0`). `0x40be20ae_0` tenía `sw[0..1]` válidos, `sw[2]` (`ClipPlanes`) `h=0`, `ng=0` |
| `sw2-ninetysecond` | Sustituir `ClipPlanes` Y `STORAGE_BUFFER` nulos por stream buffer de 256B a cero (0 draws saltados) | Sigue muriendo en #1 → **hipótesis de storage buffers nulos descartada al 100%** |

---

## 4. Pregunta concreta para el auditor
Con todo lo anterior demostrado:
- `GraphicsPipelineKey`, `RenderState`, `DynamicState`, `d601b0c9.spv` y descriptores válidos son **idénticos**.
- `cmdbuf.draw(0, 1, 0, 0)` pasa y `cmdbuf.draw(4, 1, 0, 0)` muere silenciosamente.
- **La única diferencia** entre `bd41d865_0.spv` (muere) y `bd41d865_1.spv` (pasa) son **7 bytes** (dos `OpVectorShuffle 0 0 0 0` vs `4 5 6 7` / `4 5 0 1`), y lo mismo en `40be20ae_0.spv` vs `_1.spv` (**4 bytes**: `OpVectorShuffle 0 0 0 0` vs `4 5 6 1`).

¿Qué puede pasar en **NVK / NAK (26.2.2)** cuando un vertex shader con esos `OpVectorShuffle 0 0 0 0` (por ejemplo, dead-code elimination de atributos/buffers/outputs, `gl_Position` constante, 0 inputs usados, o algún metadato de `nvk_shader` en `nvk_flush_gfx_state`) llega a `nvk_CmdDraw(4, 1, 0, 0)`?
