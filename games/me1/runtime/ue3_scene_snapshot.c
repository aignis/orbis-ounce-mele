/*
 * L1 UE3 scene read-only snapshot v2 (ME1_UE3_SCENE_SNAPSHOT, T5030).
 * Compiled with -mgeneral-regs-only, -fno-builtin-memset, -fno-builtin-memcpy,
 * -fno-tree-loop-distribute-patterns.
 * Zero memcpy/memset, zero cntvct_el0, zero heap, zero guest/Vulkan mutation.
 *
 * 1) Tracks PM4 dword delta per caller hub_ret on every _fn_0x13781b0 entry
 *    and logs top-8 hubs via [UE3_SCENE_PM4].
 * 2) Captures a single 2500-draw window (calls 800000..802499) into BSS and
 *    writes sdmc:/me1/ue3-scene-v2.bin (UE3S v2) with draw records, deduplicated
 *    raw IB/VB0 blobs (<=256 blobs, <=2 MiB each, <=24 MiB total), OrbisRHI
 *    context (ctx+0x20000..0x20c00, 3 KiB), and active DCB tail (<=64 KiB).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "o2o_config.h"

extern void __attribute__((weak)) lift_session_log_line(const char *line);

#define UE3_SNAP_MAGIC          0x53334555u /* "UE3S" LE */
#define UE3_SNAP_VERSION        2u
#define UE3_SNAP_HEADER_SIZE    128u
#define UE3_SNAP_RECORD_SIZE    448u
#define UE3_SNAP_BLOB_DESC_SIZE 32u
#define UE3_SNAP_MAX_RECORDS    2500u

#define UE3_SNAP_START_CALL     800000ULL

/* FViewInfo capture at _fn_0x123ead0 (T5040). */
#define UE3_VIEWINFO_MAGIC       0x56334555u /* "UE3V" LE */
#define UE3_VIEWINFO_VERSION     1u
#define UE3_VIEWINFO_HEADER_SIZE 64u
#define UE3_VIEWINFO_DUMP_BYTES  0x1300u     /* 4864 B */
#define UE3_VIEWINFO_DUMP_QWORDS (UE3_VIEWINFO_DUMP_BYTES / 8u) /* 608 */
#define UE3_VIEWINFO_FILE_SIZE   (UE3_VIEWINFO_HEADER_SIZE + 2u * UE3_VIEWINFO_DUMP_BYTES) /* 9792 B */

/* OrbisRHI live state offsets in ctx = *(tls_ptr - 8). */
#define UE3_SNAP_CTX_DUMP_OFF   0x20000ULL
#define UE3_SNAP_CTX_DUMP_BYTES 0x00c00u    /* 3 KiB: 0x20000..0x20c00 */
#define UE3_SNAP_CTX_DEPTH_OFF  0x200a0ULL
#define UE3_SNAP_CTX_COLOR_OFF  0x200d8ULL
#define UE3_SNAP_CTX_VB0_OFF    0x208a0ULL
#define UE3_SNAP_CTX_DCB_OFF    0x209e8ULL

#define UE3_SNAP_DCB_TAIL_MAX   65536u      /* 64 KiB */

/* Deduplicated IB/VB0 blob limits. */
#define UE3_BLOB_MAX_COUNT      256u
#define UE3_BLOB_MAX_SINGLE     (2u * 1024u * 1024u)   /* 2 MiB */
#define UE3_BLOB_MAX_TOTAL      (24u * 1024u * 1024u)  /* 24 MiB */

/* PM4 hub tracking table (open-addressing hash table in BSS). */
#define UE3_PM4_HUB_SLOTS       256u
#define UE3_PM4_HUB_MASK        (UE3_PM4_HUB_SLOTS - 1u)
#define UE3_PM4_TOP_K           8u

/* Valid-pointer bitmask stored in ue3_snap_v2_record.valid_flags. */
#define UE3_SNAP_VALID_RSI      (1ULL << 0)
#define UE3_SNAP_VALID_P00      (1ULL << 1)
#define UE3_SNAP_VALID_IB_RHI   (1ULL << 2)
#define UE3_SNAP_VALID_IB_ADDR  (1ULL << 3)
#define UE3_SNAP_VALID_CTX      (1ULL << 4)
#define UE3_SNAP_VALID_DCB      (1ULL << 5)
#define UE3_SNAP_VALID_VF       (1ULL << 6)
#define UE3_SNAP_VALID_VB0      (1ULL << 7)

struct ue3_vb_desc {
    uint64_t addr;           /* 0x00 */
    uint32_t size;           /* 0x08 */
    uint32_t stride;         /* 0x0c */
};

struct ue3_snap_v2_header {
    uint32_t magic;            /* 0x00: 0x53334555 ("UE3S" LE) */
    uint32_t version;          /* 0x04: 2 */
    uint32_t header_size;      /* 0x08: 128 */
    uint32_t record_size;      /* 0x0c: 448 (0x1c0) */
    uint64_t start_call;       /* 0x10: first captured call_idx */
    uint32_t record_count;     /* 0x18: <= 2500 */
    uint32_t blob_count;       /* 0x1c: <= 256 */
    uint64_t capture_ticks;    /* 0x20: cntpct_el0 delta across window */
    uint64_t cntfrq_hz;        /* 0x28: cntfrq_el0 */
    uint64_t records_offset;   /* 0x30: 128 */
    uint64_t blobs_table_off;  /* 0x38: records_offset + record_count * record_size */
    uint64_t blobs_data_off;   /* 0x40: blobs_table_off + blob_count * 32 */
    uint64_t blobs_data_bytes; /* 0x48: sum of blob payload bytes */
    uint64_t ctx_offset;       /* 0x50: blobs_data_off + blobs_data_bytes */
    uint32_t ctx_bytes;        /* 0x58: 3072 (or 0 if invalid) */
    uint32_t dcb_bytes;        /* 0x5c: min(65536, cmdptr - dcb_begin) */
    uint64_t dcb_offset;       /* 0x60: ctx_offset + ctx_bytes */
    uint64_t ctx_guest_addr;   /* 0x68: ctx + 0x20000 */
    uint64_t dcb_guest_addr;   /* 0x70: cmdptr - dcb_bytes */
    uint64_t dcb_begin_guest;  /* 0x78: dcb_begin at window close */
};

struct ue3_snap_v2_record {
    uint64_t call_idx;         /* 0x000 */
    uint64_t ticks;            /* 0x008: cntpct_el0 */
    uint64_t rdi_ptr;          /* 0x010: guest RDI (x24) */
    uint64_t rsi_ptr;          /* 0x018: guest RSI (x23) */
    uint64_t caller_ret0;      /* 0x020: [rsp] (hub_ret) */
    uint64_t caller_ret1;      /* 0x028: [rbp+8] */
    uint64_t caller_ret2;      /* 0x030: [[rbp]+8] */
    uint64_t rt0_ptr;          /* 0x038: [ctx+0x200d8] */
    uint64_t ds_ptr;           /* 0x040: [ctx+0x200a0] */
    uint64_t ib_rhi;           /* 0x048: [[rsi]+0x28] */
    uint64_t dcb_begin;        /* 0x050: [dcb+0x00] */
    uint32_t cmdptr_dw;        /* 0x058: ([dcb+0x10] - dcb_begin) >> 2 */
    uint32_t delta_pm4_dw;     /* 0x05c: PM4 dwords since previous draw in same DCB */
    uint64_t ib_addr;          /* 0x060: [ib_rhi + 8 + 40 * ring_idx] */
    uint32_t ib_fmt;           /* 0x068: *(u32*)(ib_rhi + 0x7c) */
    uint32_t vf_num_streams;   /* 0x06c: *(u32*)(vf_ptr + 0x128) */
    uint64_t vf_ptr;           /* 0x070: [rsi + 0x08] */
    uint64_t valid_flags;      /* 0x078: UE3_SNAP_VALID_* bitmask */
    struct ue3_vb_desc vb[4];  /* 0x080..0x0bf: ctx + 0x208a0 (4 * 16 B) */
    uint64_t rsi_raw[32];      /* 0x0c0..0x1bf: 0x100 B of FMeshElement */
};

struct ue3_blob_desc {
    uint64_t guest_addr;       /* 0x00 */
    uint64_t file_off;         /* 0x08 */
    uint32_t size_bytes;       /* 0x10 */
    uint32_t kind;             /* 0x14: bit0=IB, bit1=VB0 */
    uint32_t stride;           /* 0x18: vb0_stride or index_width (2/4) */
    uint32_t ref_count;        /* 0x1c */
};

struct ue3_pm4_hub_entry {
    uint64_t hub_ret;
    uint64_t draws;
    uint64_t total_pm4_dw;
};

struct ue3_viewinfo_header {
    uint32_t magic;            /* 0x00: 0x56334555 ("UE3V" LE) */
    uint32_t version;          /* 0x04: 1 */
    uint64_t call_idx;         /* 0x08: g_total_calls at capture */
    uint64_t rdi;              /* 0x10: guest RDI */
    uint64_t esi;              /* 0x18: guest ESI (zero-extended 32-bit) */
    uint64_t rdx;              /* 0x20: guest RDX (FViewInfo*) */
    uint64_t ecx;              /* 0x28: guest ECX (zero-extended 32-bit) */
    uint64_t view0_ptr;        /* 0x30: [rdi] if is_guest_ptr8([rdi]), else 0 */
    uint32_t rdx_ok;           /* 0x38: 1 if 0x1300 B copied from rdx */
    uint32_t view0_ok;         /* 0x3c: 1 if 0x1300 B copied from view0_ptr */
};

struct ue3_viewinfo_snap {
    struct ue3_viewinfo_header hdr;
    uint64_t rdx_data[UE3_VIEWINFO_DUMP_QWORDS];
    uint64_t view0_data[UE3_VIEWINFO_DUMP_QWORDS];
};

_Static_assert(sizeof(struct ue3_vb_desc) == 16u, "ue3_vb_desc size");
_Static_assert(sizeof(struct ue3_snap_v2_header) == UE3_SNAP_HEADER_SIZE, "ue3_snap_v2_header size");
_Static_assert(sizeof(struct ue3_snap_v2_record) == UE3_SNAP_RECORD_SIZE, "ue3_snap_v2_record size");
_Static_assert(sizeof(struct ue3_blob_desc) == UE3_SNAP_BLOB_DESC_SIZE, "ue3_blob_desc size");
_Static_assert(offsetof(struct ue3_snap_v2_record, vb) == 0x080u, "vb offset");
_Static_assert(offsetof(struct ue3_snap_v2_record, rsi_raw) == 0x0c0u, "rsi_raw offset");
_Static_assert(sizeof(struct ue3_viewinfo_header) == UE3_VIEWINFO_HEADER_SIZE, "ue3_viewinfo_header size");
_Static_assert(sizeof(struct ue3_viewinfo_snap) == UE3_VIEWINFO_FILE_SIZE, "ue3_viewinfo_snap size");

static struct ue3_snap_v2_header g_hdr;
static struct ue3_snap_v2_record g_records[UE3_SNAP_MAX_RECORDS];
static struct ue3_blob_desc g_blobs[UE3_BLOB_MAX_COUNT];
static struct ue3_pm4_hub_entry g_pm4_hubs[UE3_PM4_HUB_SLOTS];
static struct ue3_viewinfo_snap g_viewinfo;
static volatile uint32_t g_viewinfo_state = 0u; /* 0=idle, 1=capturing, 2=captured */

static volatile uint64_t g_total_calls = 0ULL;
static volatile uint32_t g_lock = 0u;
static volatile uint32_t g_flushing = 0u;
static uint32_t g_snap_done = 0u;
static uint32_t g_cur_count = 0u;
static uint64_t g_snap_start_call = 0ULL;
static uint64_t g_snap_start_ticks = 0ULL;

static uint64_t g_pm4_prev_dcb_begin = 0ULL;
static uint64_t g_pm4_prev_cmdptr = 0ULL;

static uint64_t g_flush_membase = 0ULL;
static uint64_t g_flush_ctx = 0ULL;
static uint64_t g_flush_dcb_begin = 0ULL;
static uint64_t g_flush_cmdptr = 0ULL;

static inline uint64_t read_cntpct(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(v));
    return v;
}

static inline uint64_t read_cntfrq(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
}

static inline int is_guest_ptr(uint64_t p)
{
    return p > 0x10000ULL && p < 0x10000000000ULL;
}

static inline int is_guest_ptr4(uint64_t p)
{
    return is_guest_ptr(p) && ((p & 3ULL) == 0ULL);
}

static inline int is_guest_ptr8(uint64_t p)
{
    return is_guest_ptr(p) && ((p & 7ULL) == 0ULL);
}

static inline void zero_qwords(uint64_t *dst, uint32_t n)
{
    volatile uint64_t *p = (volatile uint64_t *)dst;
    for (uint32_t i = 0u; i < n; ++i) {
        p[i] = 0ULL;
    }
}

static inline int copy_guest_qwords(uint64_t *dst, uint64_t membase,
                                    uint64_t guest_addr, uint32_t n)
{
    if (membase == 0ULL || !is_guest_ptr8(guest_addr)) {
        zero_qwords(dst, n);
        return 0;
    }
    uint64_t end_addr = guest_addr + (uint64_t)(n - 1u) * 8ULL;
    if (!is_guest_ptr8(end_addr)) {
        zero_qwords(dst, n);
        return 0;
    }
    const volatile uint64_t *src =
        (const volatile uint64_t *)(uintptr_t)(membase + guest_addr);
    volatile uint64_t *out = (volatile uint64_t *)dst;
    for (uint32_t i = 0u; i < n; ++i) {
        out[i] = src[i];
    }
    return 1;
}

static inline int copy_guest_range8(uint64_t *dst, uint64_t membase,
                                    uint64_t guest_addr, uint32_t n_qwords)
{
    uint64_t n_bytes = (uint64_t)n_qwords * 8ULL;
    if (membase == 0ULL || !is_guest_ptr8(guest_addr) ||
        guest_addr > (0x10000000000ULL - n_bytes)) {
        zero_qwords(dst, n_qwords);
        return 0;
    }
    const volatile uint64_t *src =
        (const volatile uint64_t *)(uintptr_t)(membase + guest_addr);
    volatile uint64_t *out = (volatile uint64_t *)dst;
    for (uint32_t i = 0u; i < n_qwords; ++i) {
        out[i] = src[i];
    }
    return 1;
}

/* Pure-GPR capture of FViewInfo at _fn_0x123ead0 (T5040, 0 external calls). */
void ue3_scene_snapshot_on_123ead0(uint64_t membase, uint64_t guest_rdi,
                                   uint64_t guest_rsi, uint64_t guest_rdx,
                                   uint64_t guest_rcx)
{
    if (__atomic_load_n(&g_viewinfo_state, __ATOMIC_ACQUIRE) != 0u) {
        return;
    }
    uint64_t call_idx = __atomic_load_n(&g_total_calls, __ATOMIC_RELAXED);
    if (call_idx < UE3_SNAP_START_CALL) {
        return;
    }
    uint32_t expected = 0u;
    if (!__atomic_compare_exchange_n(&g_viewinfo_state, &expected, 1u, 0,
                                     __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
        return;
    }

    uint64_t view0_ptr = 0ULL;
    if (membase != 0ULL && is_guest_ptr8(guest_rdi)) {
        uint64_t cand = *(const volatile uint64_t *)(uintptr_t)(membase + guest_rdi);
        if (is_guest_ptr8(cand)) {
            view0_ptr = cand;
        }
    }

    uint32_t rdx_ok = (uint32_t)copy_guest_range8(
        g_viewinfo.rdx_data, membase, guest_rdx, UE3_VIEWINFO_DUMP_QWORDS);
    uint32_t view0_ok = 0u;
    if (is_guest_ptr8(view0_ptr) && view0_ptr != guest_rdx) {
        view0_ok = (uint32_t)copy_guest_range8(
            g_viewinfo.view0_data, membase, view0_ptr, UE3_VIEWINFO_DUMP_QWORDS);
    } else {
        zero_qwords(g_viewinfo.view0_data, UE3_VIEWINFO_DUMP_QWORDS);
    }

    g_viewinfo.hdr.magic = UE3_VIEWINFO_MAGIC;
    g_viewinfo.hdr.version = UE3_VIEWINFO_VERSION;
    g_viewinfo.hdr.call_idx = call_idx;
    g_viewinfo.hdr.rdi = guest_rdi;
    g_viewinfo.hdr.esi = (uint64_t)(uint32_t)guest_rsi;
    g_viewinfo.hdr.rdx = guest_rdx;
    g_viewinfo.hdr.ecx = (uint64_t)(uint32_t)guest_rcx;
    g_viewinfo.hdr.view0_ptr = view0_ptr;
    g_viewinfo.hdr.rdx_ok = rdx_ok;
    g_viewinfo.hdr.view0_ok = view0_ok;

    __atomic_store_n(&g_viewinfo_state, 2u, __ATOMIC_RELEASE);
}

static inline int read_ctx_and_dcb(uint64_t membase, uint64_t tls_off,
                                   uint64_t *out_ctx,
                                   uint64_t *out_dcb_begin,
                                   uint64_t *out_cmdptr)
{
    *out_ctx = 0ULL;
    *out_dcb_begin = 0ULL;
    *out_cmdptr = 0ULL;
    if (membase == 0ULL || !is_guest_ptr8(tls_off)) {
        return 0;
    }
    uint64_t tls_ptr = *(const volatile uint64_t *)(uintptr_t)(membase + tls_off);
    if (!is_guest_ptr8(tls_ptr) || tls_ptr < 8ULL) {
        return 0;
    }
    uint64_t ctx = *(const volatile uint64_t *)(uintptr_t)(membase + (tls_ptr - 8ULL));
    if (!is_guest_ptr8(ctx)) {
        return 0;
    }
    *out_ctx = ctx;

    if (!is_guest_ptr8(ctx + UE3_SNAP_CTX_DCB_OFF)) {
        return 1;
    }
    uint64_t dcb = *(const volatile uint64_t *)(uintptr_t)(membase + ctx + UE3_SNAP_CTX_DCB_OFF);
    if (!is_guest_ptr8(dcb) || !is_guest_ptr8(dcb + 0x10ULL)) {
        return 1;
    }
    uint64_t dcb_begin = *(const volatile uint64_t *)(uintptr_t)(membase + dcb + 0x00ULL);
    uint64_t cmdptr = *(const volatile uint64_t *)(uintptr_t)(membase + dcb + 0x10ULL);
    if (is_guest_ptr8(dcb_begin) && is_guest_ptr4(cmdptr) && cmdptr >= dcb_begin) {
        *out_dcb_begin = dcb_begin;
        *out_cmdptr = cmdptr;
        return 2;
    }
    return 1;
}

static inline void pm4_hub_record(uint64_t hub_ret, uint64_t delta_pm4_dw)
{
    if (hub_ret == 0ULL) {
        return;
    }
    uint64_t h = hub_ret ^ (hub_ret >> 17);
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    uint32_t slot = (uint32_t)(h & UE3_PM4_HUB_MASK);
    for (uint32_t p = 0u; p < UE3_PM4_HUB_SLOTS; ++p) {
        uint32_t idx = (slot + p) & UE3_PM4_HUB_MASK;
        uint64_t cur = g_pm4_hubs[idx].hub_ret;
        if (cur == hub_ret) {
            g_pm4_hubs[idx].draws += 1ULL;
            g_pm4_hubs[idx].total_pm4_dw += delta_pm4_dw;
            return;
        }
        if (cur == 0ULL) {
            g_pm4_hubs[idx].hub_ret = hub_ret;
            g_pm4_hubs[idx].draws = 1ULL;
            g_pm4_hubs[idx].total_pm4_dw = delta_pm4_dw;
            return;
        }
    }
}

/* Pure-GPR fast path called from ue3_scene_snapshot.S (0 external calls).
 * Returns 1 when the snapshot window is full and ready to flush, or 0 otherwise. */
int ue3_scene_snapshot_on_13781b0(uint64_t membase, uint64_t tls_off,
                                  uint64_t guest_rsp, uint64_t guest_rbp,
                                  uint64_t guest_rdi, uint64_t guest_rsi)
{
    uint64_t call_idx = __atomic_fetch_add(&g_total_calls, 1ULL, __ATOMIC_RELAXED);

    if (__atomic_load_n(&g_flushing, __ATOMIC_ACQUIRE) != 0u) {
        return 0;
    }
    if (__atomic_exchange_n(&g_lock, 1u, __ATOMIC_ACQUIRE) != 0u) {
        return 0;
    }

    uint64_t ret0 = 0ULL;
    if (membase != 0ULL && is_guest_ptr8(guest_rsp)) {
        ret0 = *(const volatile uint64_t *)(uintptr_t)(membase + guest_rsp);
    }

    uint64_t ctx = 0ULL;
    uint64_t dcb_begin = 0ULL;
    uint64_t cmdptr = 0ULL;
    int ctx_rc = read_ctx_and_dcb(membase, tls_off, &ctx, &dcb_begin, &cmdptr);

    uint64_t delta_pm4_dw = 0ULL;
    if (ctx_rc == 2) {
        if (g_pm4_prev_dcb_begin != 0ULL &&
            dcb_begin == g_pm4_prev_dcb_begin &&
            cmdptr >= g_pm4_prev_cmdptr) {
            delta_pm4_dw = (cmdptr - g_pm4_prev_cmdptr) >> 2;
        }
        g_pm4_prev_dcb_begin = dcb_begin;
        g_pm4_prev_cmdptr = cmdptr;
    }
    pm4_hub_record(ret0, delta_pm4_dw);

    int ret_flush = 0;
    if (g_snap_done == 0u &&
        call_idx >= UE3_SNAP_START_CALL &&
        call_idx < (UE3_SNAP_START_CALL + (uint64_t)UE3_SNAP_MAX_RECORDS) &&
        g_cur_count < UE3_SNAP_MAX_RECORDS) {
        uint64_t now_ticks = read_cntpct();
        if (g_cur_count == 0u) {
            g_snap_start_call = call_idx;
            g_snap_start_ticks = now_ticks;
        }

        struct ue3_snap_v2_record *rec = &g_records[g_cur_count];
        rec->call_idx = call_idx;
        rec->ticks = now_ticks;
        rec->rdi_ptr = guest_rdi;
        rec->rsi_ptr = guest_rsi;
        rec->caller_ret0 = ret0;

        uint64_t ret1 = 0ULL;
        uint64_t ret2 = 0ULL;
        if (membase != 0ULL && is_guest_ptr8(guest_rbp)) {
            uint64_t next_rbp = *(const volatile uint64_t *)(uintptr_t)(membase + guest_rbp);
            ret1 = *(const volatile uint64_t *)(uintptr_t)(membase + guest_rbp + 8ULL);
            if (is_guest_ptr8(next_rbp)) {
                ret2 = *(const volatile uint64_t *)(uintptr_t)(membase + next_rbp + 8ULL);
            }
        }
        rec->caller_ret1 = ret1;
        rec->caller_ret2 = ret2;

        uint64_t valid = 0ULL;
        uint64_t rt0 = 0ULL;
        uint64_t ds = 0ULL;
        if (ctx_rc >= 1) {
            valid |= UE3_SNAP_VALID_CTX;
            if (is_guest_ptr8(ctx + UE3_SNAP_CTX_COLOR_OFF) &&
                is_guest_ptr8(ctx + UE3_SNAP_CTX_DEPTH_OFF)) {
                rt0 = *(const volatile uint64_t *)(uintptr_t)(membase + ctx + UE3_SNAP_CTX_COLOR_OFF);
                ds  = *(const volatile uint64_t *)(uintptr_t)(membase + ctx + UE3_SNAP_CTX_DEPTH_OFF);
            }
            if (is_guest_ptr8(ctx + UE3_SNAP_CTX_VB0_OFF) &&
                is_guest_ptr8(ctx + UE3_SNAP_CTX_VB0_OFF + 64ULL)) {
                for (uint32_t i = 0u; i < 4u; ++i) {
                    uint64_t voff = ctx + UE3_SNAP_CTX_VB0_OFF + (uint64_t)i * 16ULL;
                    rec->vb[i].addr   = *(const volatile uint64_t *)(uintptr_t)(membase + voff);
                    rec->vb[i].size   = *(const volatile uint32_t *)(uintptr_t)(membase + voff + 8ULL);
                    rec->vb[i].stride = *(const volatile uint32_t *)(uintptr_t)(membase + voff + 12ULL);
                }
                if (is_guest_ptr8(rec->vb[0].addr)) {
                    valid |= UE3_SNAP_VALID_VB0;
                }
            } else {
                for (uint32_t i = 0u; i < 4u; ++i) {
                    rec->vb[i].addr = 0ULL;
                    rec->vb[i].size = 0u;
                    rec->vb[i].stride = 0u;
                }
            }
        } else {
            for (uint32_t i = 0u; i < 4u; ++i) {
                rec->vb[i].addr = 0ULL;
                rec->vb[i].size = 0u;
                rec->vb[i].stride = 0u;
            }
        }
        rec->rt0_ptr = rt0;
        rec->ds_ptr = ds;

        if (ctx_rc == 2) {
            valid |= UE3_SNAP_VALID_DCB;
            rec->dcb_begin = dcb_begin;
            rec->cmdptr_dw = (uint32_t)((cmdptr - dcb_begin) >> 2);
            rec->delta_pm4_dw = (delta_pm4_dw > 0xffffffffULL) ? 0xffffffffu : (uint32_t)delta_pm4_dw;
        } else {
            rec->dcb_begin = 0ULL;
            rec->cmdptr_dw = 0u;
            rec->delta_pm4_dw = 0u;
        }

        uint64_t ib_rhi = 0ULL;
        uint64_t ib_addr = 0ULL;
        uint32_t ib_fmt = 0u;
        uint64_t vf_ptr = 0ULL;
        uint32_t vf_num_streams = 0u;

        if (copy_guest_qwords(rec->rsi_raw, membase, guest_rsi, 32u)) {
            valid |= UE3_SNAP_VALID_RSI;
            uint64_t p00 = rec->rsi_raw[0];
            vf_ptr = rec->rsi_raw[1]; /* [RSI + 0x08] */

            if (is_guest_ptr8(p00) && is_guest_ptr8(p00 + 0x28ULL)) {
                valid |= UE3_SNAP_VALID_P00;
                ib_rhi = *(const volatile uint64_t *)(uintptr_t)(membase + p00 + 0x28ULL);
                if (is_guest_ptr8(ib_rhi) && is_guest_ptr8(ib_rhi + 0x180ULL)) {
                    valid |= UE3_SNAP_VALID_IB_RHI;
                    ib_fmt = *(const volatile uint32_t *)(uintptr_t)(membase + ib_rhi + 0x7cULL);
                    int32_t ring_idx = *(const volatile int32_t *)(uintptr_t)(membase + ib_rhi + 0x5cULL);
                    if (ring_idx >= 0 && ring_idx < 8) {
                        uint64_t slot_off = ib_rhi + 8ULL + (uint64_t)(uint32_t)ring_idx * 40ULL;
                        if (is_guest_ptr8(slot_off)) {
                            ib_addr = *(const volatile uint64_t *)(uintptr_t)(membase + slot_off);
                            if (is_guest_ptr8(ib_addr)) {
                                valid |= UE3_SNAP_VALID_IB_ADDR;
                            }
                        }
                    }
                }
            }

            if (is_guest_ptr8(vf_ptr) && is_guest_ptr8(vf_ptr + 0x128ULL)) {
                vf_num_streams = *(const volatile uint32_t *)(uintptr_t)(membase + vf_ptr + 0x128ULL);
                valid |= UE3_SNAP_VALID_VF;
            }
        }

        rec->ib_rhi = ib_rhi;
        rec->ib_addr = ib_addr;
        rec->ib_fmt = ib_fmt;
        rec->vf_num_streams = vf_num_streams;
        rec->vf_ptr = vf_ptr;
        rec->valid_flags = valid;

        ++g_cur_count;

        uint64_t end_call = UE3_SNAP_START_CALL + (uint64_t)UE3_SNAP_MAX_RECORDS - 1ULL;
        if (g_cur_count >= UE3_SNAP_MAX_RECORDS || call_idx >= end_call) {
            uint64_t end_ticks = read_cntpct();
            g_hdr.magic = UE3_SNAP_MAGIC;
            g_hdr.version = UE3_SNAP_VERSION;
            g_hdr.header_size = UE3_SNAP_HEADER_SIZE;
            g_hdr.record_size = UE3_SNAP_RECORD_SIZE;
            g_hdr.start_call = g_snap_start_call;
            g_hdr.record_count = g_cur_count;
            g_hdr.blob_count = 0u;
            g_hdr.capture_ticks = end_ticks - g_snap_start_ticks;
            g_hdr.cntfrq_hz = read_cntfrq();
            g_hdr.records_offset = UE3_SNAP_HEADER_SIZE;
            g_hdr.blobs_table_off = 0ULL;
            g_hdr.blobs_data_off = 0ULL;
            g_hdr.blobs_data_bytes = 0ULL;
            g_hdr.ctx_offset = 0ULL;
            g_hdr.ctx_bytes = 0u;
            g_hdr.dcb_bytes = 0u;
            g_hdr.dcb_offset = 0ULL;
            g_hdr.ctx_guest_addr = 0ULL;
            g_hdr.dcb_guest_addr = 0ULL;
            g_hdr.dcb_begin_guest = 0ULL;

            g_flush_membase = membase;
            g_flush_ctx = (ctx_rc >= 1) ? ctx : 0ULL;
            g_flush_dcb_begin = (ctx_rc == 2) ? dcb_begin : 0ULL;
            g_flush_cmdptr = (ctx_rc == 2) ? cmdptr : 0ULL;

            g_snap_done = 1u;
            g_cur_count = 0u;
            __atomic_store_n(&g_flushing, 1u, __ATOMIC_RELEASE);
            ret_flush = 1;
        }
    }

    __atomic_store_n(&g_lock, 0u, __ATOMIC_RELEASE);
    return ret_flush;
}

static uint32_t add_or_update_blob(uint32_t *io_count, uint64_t guest_addr,
                                   uint32_t size_bytes, uint32_t kind,
                                   uint32_t stride)
{
    if (!is_guest_ptr8(guest_addr) || size_bytes == 0u) {
        return 0u;
    }
    if (size_bytes > UE3_BLOB_MAX_SINGLE) {
        size_bytes = UE3_BLOB_MAX_SINGLE;
    }
    if (guest_addr > (0x10000000000ULL - (uint64_t)size_bytes) ||
        !is_guest_ptr(guest_addr + (uint64_t)size_bytes - 1ULL)) {
        return 0u;
    }
    uint32_t n = *io_count;
    for (uint32_t i = 0u; i < n; ++i) {
        if (g_blobs[i].guest_addr == guest_addr) {
            if (size_bytes > g_blobs[i].size_bytes) {
                g_blobs[i].size_bytes = size_bytes;
            }
            g_blobs[i].kind |= kind;
            if (g_blobs[i].stride == 0u && stride != 0u) {
                g_blobs[i].stride = stride;
            }
            g_blobs[i].ref_count += 1u;
            return 1u;
        }
    }
    if (n >= UE3_BLOB_MAX_COUNT) {
        return 0u;
    }
    g_blobs[n].guest_addr = guest_addr;
    g_blobs[n].file_off = 0ULL;
    g_blobs[n].size_bytes = size_bytes;
    g_blobs[n].kind = kind;
    g_blobs[n].stride = stride;
    g_blobs[n].ref_count = 1u;
    *io_count = n + 1u;
    return 1u;
}

static void log_pm4_top_hubs(void)
{
    if (!lift_session_log_line) {
        return;
    }
    struct ue3_pm4_hub_entry top[UE3_PM4_TOP_K];
    uint32_t top_n = 0u;
    for (uint32_t i = 0u; i < UE3_PM4_HUB_SLOTS; ++i) {
        struct ue3_pm4_hub_entry e = g_pm4_hubs[i];
        if (e.hub_ret == 0ULL || e.draws == 0ULL) {
            continue;
        }
        uint32_t pos = top_n;
        while (pos > 0u &&
               (e.total_pm4_dw > top[pos - 1u].total_pm4_dw ||
                (e.total_pm4_dw == top[pos - 1u].total_pm4_dw &&
                 e.draws > top[pos - 1u].draws))) {
            if (pos < UE3_PM4_TOP_K) {
                top[pos] = top[pos - 1u];
            }
            --pos;
        }
        if (pos < UE3_PM4_TOP_K) {
            top[pos] = e;
            if (top_n < UE3_PM4_TOP_K) {
                ++top_n;
            }
        }
    }

    char line[512];
    int off = snprintf(line, sizeof(line), "[UE3_SCENE_PM4]");
    if (off < 0) {
        return;
    }
    size_t pos = (size_t)off;
    for (uint32_t i = 0u; i < top_n && pos + 2u < sizeof(line); ++i) {
        uint64_t avg = top[i].draws ? (top[i].total_pm4_dw / top[i].draws) : 0ULL;
        int n = snprintf(
            line + pos, sizeof(line) - pos,
            " %llx:%llu/%llu/%llu",
            (unsigned long long)top[i].hub_ret,
            (unsigned long long)top[i].draws,
            (unsigned long long)top[i].total_pm4_dw,
            (unsigned long long)avg);
        if (n < 0 || (size_t)n >= (sizeof(line) - pos)) {
            break;
        }
        pos += (size_t)n;
    }
    lift_session_log_line(line);
}

/* Slow path called from ue3_scene_snapshot.S with all NEON/FP regs saved. */
void ue3_scene_snapshot_flush(uint32_t snap_id)
{
    (void)snap_id;
    uint32_t count = g_hdr.record_count;
    if (count > UE3_SNAP_MAX_RECORDS) {
        count = UE3_SNAP_MAX_RECORDS;
    }

    uint64_t membase = g_flush_membase;

    /* 1) Collect unique IB and VB0 blobs from captured draw records.
     * FMeshElement offsets verified in _fn_0x13781b0:
     *   +0xd0 (rsi_raw[26] lo) = FirstIndex
     *   +0xd4 (rsi_raw[26] hi) = NumPrimitives
     *   +0xd8 (rsi_raw[27] lo) = MinVertexIndex
     *   +0xdc (rsi_raw[27] hi) = MaxVertexIndex
     */
    uint32_t raw_blob_count = 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        const struct ue3_snap_v2_record *r = &g_records[i];
        uint32_t first_index = 0u;
        uint32_t num_prims = 0u;
        uint32_t max_vtx = 0u;
        if (r->valid_flags & UE3_SNAP_VALID_RSI) {
            first_index = (uint32_t)(r->rsi_raw[26] & 0xffffffffULL);
            num_prims   = (uint32_t)(r->rsi_raw[26] >> 32);
            max_vtx     = (uint32_t)(r->rsi_raw[27] >> 32);
        }

        if ((r->valid_flags & UE3_SNAP_VALID_IB_ADDR) && num_prims > 0u) {
            uint32_t idx_w = (r->ib_fmt == 1u || r->ib_fmt == 4u) ? 4u : 2u;
            uint64_t ib_bytes = ((uint64_t)first_index + (uint64_t)num_prims * 3ULL) * (uint64_t)idx_w;
            if (ib_bytes > (uint64_t)UE3_BLOB_MAX_SINGLE) {
                ib_bytes = (uint64_t)UE3_BLOB_MAX_SINGLE;
            }
            (void)add_or_update_blob(&raw_blob_count, r->ib_addr,
                                     (uint32_t)ib_bytes, 1u, idx_w);
        }

        if (r->valid_flags & UE3_SNAP_VALID_VB0) {
            uint64_t vb_bytes = (uint64_t)r->vb[0].size;
            uint32_t stride = r->vb[0].stride;
            if (stride > 0u && stride <= 512u && max_vtx < 0x1000000u) {
                uint64_t need = ((uint64_t)max_vtx + 1ULL) * (uint64_t)stride;
                if (vb_bytes == 0ULL || need < vb_bytes) {
                    vb_bytes = need;
                }
            }
            if (vb_bytes > (uint64_t)UE3_BLOB_MAX_SINGLE) {
                vb_bytes = (uint64_t)UE3_BLOB_MAX_SINGLE;
            }
            (void)add_or_update_blob(&raw_blob_count, r->vb[0].addr,
                                     (uint32_t)vb_bytes, 2u, stride);
        }
    }

    /* 2) Enforce <= 24 MiB total blob budget and compute section offsets. */
    uint32_t kept_blobs = 0u;
    uint64_t blob_bytes_total = 0ULL;
    for (uint32_t i = 0u; i < raw_blob_count; ++i) {
        uint64_t sz = (uint64_t)g_blobs[i].size_bytes;
        if (sz == 0ULL || blob_bytes_total + sz > (uint64_t)UE3_BLOB_MAX_TOTAL) {
            continue;
        }
        if (kept_blobs != i) {
            g_blobs[kept_blobs] = g_blobs[i];
        }
        blob_bytes_total += sz;
        ++kept_blobs;
    }

    uint64_t records_bytes = (uint64_t)count * (uint64_t)sizeof(struct ue3_snap_v2_record);
    uint64_t blobs_table_off = (uint64_t)UE3_SNAP_HEADER_SIZE + records_bytes;
    uint64_t blobs_table_bytes = (uint64_t)kept_blobs * (uint64_t)sizeof(struct ue3_blob_desc);
    uint64_t blobs_data_off = blobs_table_off + blobs_table_bytes;

    uint64_t cur_off = blobs_data_off;
    for (uint32_t i = 0u; i < kept_blobs; ++i) {
        g_blobs[i].file_off = cur_off;
        cur_off += (uint64_t)g_blobs[i].size_bytes;
    }

    /* 3) Validate ctx (3 KiB) and DCB tail (<= 64 KiB) dumps. */
    uint64_t ctx_guest_addr = 0ULL;
    uint32_t ctx_bytes = 0u;
    if (membase != 0ULL && is_guest_ptr8(g_flush_ctx) &&
        is_guest_ptr8(g_flush_ctx + UE3_SNAP_CTX_DUMP_OFF) &&
        is_guest_ptr8(g_flush_ctx + UE3_SNAP_CTX_DUMP_OFF + (uint64_t)UE3_SNAP_CTX_DUMP_BYTES)) {
        ctx_guest_addr = g_flush_ctx + UE3_SNAP_CTX_DUMP_OFF;
        ctx_bytes = UE3_SNAP_CTX_DUMP_BYTES;
    }

    uint64_t dcb_tail_addr = 0ULL;
    uint32_t dcb_bytes = 0u;
    if (membase != 0ULL && is_guest_ptr8(g_flush_dcb_begin) &&
        is_guest_ptr4(g_flush_cmdptr) && g_flush_cmdptr > g_flush_dcb_begin) {
        uint64_t avail = g_flush_cmdptr - g_flush_dcb_begin;
        uint32_t want_dcb = (avail > (uint64_t)UE3_SNAP_DCB_TAIL_MAX)
            ? UE3_SNAP_DCB_TAIL_MAX
            : (uint32_t)avail;
        uint64_t tail_addr = g_flush_cmdptr - (uint64_t)want_dcb;
        if (is_guest_ptr(tail_addr) && is_guest_ptr(tail_addr + (uint64_t)want_dcb - 1ULL)) {
            dcb_tail_addr = tail_addr;
            dcb_bytes = want_dcb;
        }
    }

    uint64_t ctx_offset = blobs_data_off + blob_bytes_total;
    uint64_t dcb_offset = ctx_offset + (uint64_t)ctx_bytes;

    g_hdr.blob_count = kept_blobs;
    g_hdr.blobs_table_off = blobs_table_off;
    g_hdr.blobs_data_off = blobs_data_off;
    g_hdr.blobs_data_bytes = blob_bytes_total;
    g_hdr.ctx_offset = ctx_offset;
    g_hdr.ctx_bytes = ctx_bytes;
    g_hdr.dcb_bytes = dcb_bytes;
    g_hdr.dcb_offset = dcb_offset;
    g_hdr.ctx_guest_addr = ctx_guest_addr;
    g_hdr.dcb_guest_addr = dcb_tail_addr;
    g_hdr.dcb_begin_guest = g_flush_dcb_begin;

    /* 4) Stream header, records, blob table, raw guest blobs, ctx, and DCB tail. */
    uint32_t ok = 0u;
    FILE *fp = fopen(O2O_DATA_ROOT "ue3-scene-v2.bin", "wb");
    if (fp != NULL) {
        int good = 1;
        if (fwrite(&g_hdr, 1u, sizeof(g_hdr), fp) != sizeof(g_hdr)) {
            good = 0;
        }
        if (good && count > 0u) {
            size_t rec_sz = (size_t)records_bytes;
            if (fwrite(g_records, 1u, rec_sz, fp) != rec_sz) {
                good = 0;
            }
        }
        if (good && kept_blobs > 0u) {
            size_t tbl_sz = (size_t)blobs_table_bytes;
            if (fwrite(g_blobs, 1u, tbl_sz, fp) != tbl_sz) {
                good = 0;
            }
        }
        if (good && membase != 0ULL) {
            for (uint32_t i = 0u; i < kept_blobs; ++i) {
                const void *src = (const void *)(uintptr_t)(membase + g_blobs[i].guest_addr);
                size_t sz = (size_t)g_blobs[i].size_bytes;
                if (fwrite(src, 1u, sz, fp) != sz) {
                    good = 0;
                    break;
                }
            }
        }
        if (good && ctx_bytes > 0u) {
            const void *src = (const void *)(uintptr_t)(membase + ctx_guest_addr);
            if (fwrite(src, 1u, (size_t)ctx_bytes, fp) != (size_t)ctx_bytes) {
                good = 0;
            }
        }
        if (good && dcb_bytes > 0u) {
            const void *src = (const void *)(uintptr_t)(membase + dcb_tail_addr);
            if (fwrite(src, 1u, (size_t)dcb_bytes, fp) != (size_t)dcb_bytes) {
                good = 0;
            }
        }
        int rc = fclose(fp);
        if (good && rc == 0) {
            ok = 1u;
        }
    }

    if (lift_session_log_line) {
        char line[512];
        (void)snprintf(
            line, sizeof(line),
            "[UE3_SCENE_SNAP_V2] draws=%u blobs=%u blob_bytes=%llu ctx_bytes=%u dcb_bytes=%u ok=%u",
            (unsigned)count,
            (unsigned)kept_blobs,
            (unsigned long long)blob_bytes_total,
            (unsigned)ctx_bytes,
            (unsigned)dcb_bytes,
            (unsigned)ok);
        lift_session_log_line(line);
    }

    log_pm4_top_hubs();

    /* 5) Write captured FViewInfo snapshot (64 + 4864 + 4864 = 9792 B). */
    uint32_t vi_captured = (__atomic_load_n(&g_viewinfo_state, __ATOMIC_ACQUIRE) == 2u) ? 1u : 0u;
    uint32_t vi_ok = 0u;
    if (vi_captured != 0u) {
        FILE *vfp = fopen(O2O_DATA_ROOT "ue3-viewinfo.bin", "wb");
        if (vfp != NULL) {
            int vgood = (fwrite(&g_viewinfo, 1u, sizeof(g_viewinfo), vfp) == sizeof(g_viewinfo));
            int vrc = fclose(vfp);
            if (vgood && vrc == 0) {
                vi_ok = 1u;
            }
        }
    }
    if (lift_session_log_line) {
        char vline[256];
        (void)snprintf(
            vline, sizeof(vline),
            "[UE3_VIEWINFO] captured=%u esi=%llu rdx=%llx view0=%llx rdx_ok=%u view0_ok=%u ok=%u",
            (unsigned)vi_captured,
            (unsigned long long)(vi_captured ? g_viewinfo.hdr.esi : 0ULL),
            (unsigned long long)(vi_captured ? g_viewinfo.hdr.rdx : 0ULL),
            (unsigned long long)(vi_captured ? g_viewinfo.hdr.view0_ptr : 0ULL),
            (unsigned)(vi_captured ? g_viewinfo.hdr.rdx_ok : 0u),
            (unsigned)(vi_captured ? g_viewinfo.hdr.view0_ok : 0u),
            (unsigned)vi_ok);
        lift_session_log_line(vline);
    }

    __atomic_store_n(&g_flushing, 0u, __ATOMIC_RELEASE);
}
