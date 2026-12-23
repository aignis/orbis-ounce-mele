# Mass Effect Legendary Edition Launcher (`LE-LAUNCHER.nro`) — Resumen Técnico para Auditoría

## 1. Contexto y Estado Actual
- **Objetivo**: Arrancar el lanzador oficial de **Mass Effect Legendary Edition** (`eboot.elf`, `9,851,475` bytes) recompilado a AArch64 (`LE-LAUNCHER.nro`, `96,698,424` bytes) en **Nintendo Switch 2** real.
- **Workspace**: `V:\masseffect\le-launcher\`
- **Build & Link (`link_probe_report.json`)**:
  - `121` objetos recompilados (`le_code_obj_count: 121`).
  - Link limpio: `0` símbolos undefined, `0` multiple definitions, `check_nro.py` PASS.
  - Runtime compartido con `orbis-ounce` (Vulkan 1.4.0 / NVK 26.2.2, clocks `998/1007/3200 MHz`).
- **Ejecución en Switch 2 (`v58`, última iteración)**:
  - Arranca el runtime y entra en `guest_main` sin crashes.
  - Ejecuta ~`978,403` llamadas HLE limpias (`sceKernelGetDirectMemorySize`, `sceKernelMapDirectMemory`, `pthread_self`, `__cxa_guard_release`, etc.).
  - **NO crashea**, pero el hilo principal (`slot=-1`) se queda colgado en un **bucle infinito** antes de inicializar VideoOut / GNM.

---

## 2. Bloqueo Exacto en `v58` (`_fn_0x5cf590`)

En `V:\masseffect\le-launcher\gen\le_vfs_override.c:354-433` se envolvió **`_fn_0x5cf590`** (`__wrap__fn_0x5cf590`) para registrar sus entradas y salidas (`event=le_5cf` en `v58_terminal.log`).

### Traza exacta en `v58_terminal.log`
Justo después de `sceKernelMapDirectMemory` (`a0=0x2fa1ad8 a1=0x4000 retpc=0x5a80bb`) y `sceKernelGetDirectMemorySize` (`retpc=0x5a8047`), el hilo principal entra en un bucle cerrado llamando a `_fn_0x5cf590` millones de veces:

```text
le_5cf pre#6       r8=0x5de2e0e4 r9=0x5c lim=0xc00000 gran=0x300000 cur=0xc0000
le_5cf post#6      rax=0x0
le_5cf pre#2000000 r8=0x5de2e0e4 r9=0x5c lim=0xc00000 gran=0x300000 cur=0xc0000
le_5cf post#2000000 rax=0x0
le_5cf pre#4000000 r8=0x5de2e0e4 r9=0x5c lim=0xc00000 gran=0x300000 cur=0xc0000
le_5cf post#4000000 rax=0x0
le_5cf pre#6000000 r8=0x5de2e0e4 r9=0x5c lim=0xc00000 gran=0x300000 cur=0xc0000
le_5cf post#6000000 rax=0x0
```

### Qué significan esos campos de `[rdi]`
- `lim = [rdi + 0x28] = 0xc00000` (12 MiB)
- `gran = [rdi + 0x30] = 0x300000` (3 MiB)
- `cur = [rdi + 0x160] = 0xc0000` (768 KiB)
- `r8 = 0x5de2e0e4`, `r9 = 0x5c`
- **Valor de retorno**: `rax = 0x0` en **todas** las iteraciones (`#1` hasta `#6,000,000+`), y ninguno de los campos (`lim`, `gran`, `cur`) cambia entre llamadas.
- Watchdog (`event=le_wd`): `tot=978403 after=181 done=1 last=__cxa_guard_release rip=0x11504b a0=0xa79000` — el resto de hilos no avanza y no hay más llamadas HLE mientras el main thread gira en `_fn_0x5cf590`.

---

## 3. Artefactos y Ficheros Clave en Disco
- Binario original: `V:\masseffect\le-launcher\eboot.elf`
- Lift recompilado: `V:\masseffect\le-launcher\lift-full\`
- NRO actual (`v58`): `V:\masseffect\le-launcher\LE-LAUNCHER.nro`
- Overrides/probes del launcher: `V:\masseffect\le-launcher\gen\le_vfs_override.c`
- Logs de la última ejecución: `V:\masseffect\le-launcher\v58_terminal.log`, `v58_run.log`, `v56_t8-telemetry.log`

---

## 4. Pregunta concreta para el auditor
1. ¿Qué es exactamente **`_fn_0x5cf590`** y su caller en el launcher de MELE (pinta de allocator / pool / ring-buffer / direct-memory arena con `limit=12 MiB`, `granularity=3 MiB`, `cur=768 KiB`)?
2. ¿Por qué devuelve **`rax = 0x0`** de forma indefinida tras `sceKernelMapDirectMemory` (`retpc=0x5a80bb`) / `sceKernelGetDirectMemorySize` (`retpc=0x5a8047`)?
   - ¿Es un fallo de algún shim de `sceKernel*DirectMemory*` / `sceKernelAllocateDirectMemory` / `mmap` que devuelve una dirección/tamaño inesperado o un código de error distinto al de Orbis?
   - ¿O es un bug de traducción/flag/atomics en el bucle que llama a `_fn_0x5cf590` (por ejemplo, `axflag` / `FEAT_FlagM2` si `le-launcher` aún no pasó por `rewrite_flagm2.py`)?
3. ¿Cuál es el fix más limpio para desbloquear `_fn_0x5cf590` y llegar a la pantalla de selección de juego del launcher (y luego enchufar `sceSystemServiceLoadExec` para lanzar `O2O-ME1.nro` / `O2O-ME2.nro` / `O2O-ME3.nro`)?
