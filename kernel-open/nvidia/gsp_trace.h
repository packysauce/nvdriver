/* SPDX-License-Identifier: MIT */
/*
 * Tracepoints at the GA10x GMC/NVDM message-queue boundary.
 *
 * Payload pointers are valid only while the tracepoint callback runs; they are
 * exposed for BPF/perf raw consumers, not dereferenced by TP_printk.
 */
#undef TRACE_SYSTEM
#define TRACE_SYSTEM nvidia_rs

#if !defined(_NV_GSP_TRACE_H) || defined(TRACE_HEADER_MULTI_READ)
#define _NV_GSP_TRACE_H

#include <linux/tracepoint.h>
#include <linux/types.h>

struct nv_rs_pci;
u32 nv_rs_pci_gpu_id(struct nv_rs_pci *pci);

TRACE_EVENT(nv_gsp_gmc_tx,
	TP_PROTO(struct nv_rs_pci *pci, const u8 *payload, u32 len, u8 nvdm_type),
	TP_ARGS(pci, payload, len, nvdm_type),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, len)
		__field(u8, nvdm_type)
		__field(const u8 *, payload)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->len = len;
		__entry->nvdm_type = nvdm_type;
		__entry->payload = payload;
	),
	TP_printk("gpu_id=0x%x type=0x%02x len=%u",
		__entry->gpu_id, __entry->nvdm_type, __entry->len)
);

TRACE_EVENT(nv_gsp_gmc_rx,
	TP_PROTO(struct nv_rs_pci *pci, const u8 *payload, u32 len, u8 nvdm_type),
	TP_ARGS(pci, payload, len, nvdm_type),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, len)
		__field(u8, nvdm_type)
		__field(const u8 *, payload)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->len = len;
		__entry->nvdm_type = nvdm_type;
		__entry->payload = payload;
	),
	TP_printk("gpu_id=0x%x type=0x%02x len=%u",
		__entry->gpu_id, __entry->nvdm_type, __entry->len)
);

/* Field offsets (x86_64): gpu_id=8, len=12, err=16, nv_status=20,
 * nvdm_type=24, reason=25, published=26, reserved=27, payload=32.
 */
TRACE_EVENT(nv_gsp_gmc_tx_fail,
	TP_PROTO(struct nv_rs_pci *pci, const u8 *payload, u32 len, u8 nvdm_type,
		 int err, u32 nv_status, u8 reason, u8 published),
	TP_ARGS(pci, payload, len, nvdm_type, err, nv_status, reason, published),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, len)
		__field(int, err)
		__field(u32, nv_status)
		__field(u8, nvdm_type)
		__field(u8, reason)
		__field(u8, published)
		__field(u8, reserved)
		__field(const u8 *, payload)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->len = len;
		__entry->err = err;
		__entry->nv_status = nv_status;
		__entry->nvdm_type = nvdm_type;
		__entry->reason = reason;
		__entry->published = published;
		__entry->reserved = 0;
		__entry->payload = payload;
	),
	TP_printk("gpu_id=0x%x type=0x%02x len=%u err=%d nv_status=0x%x reason=%u published=%u",
		__entry->gpu_id, __entry->nvdm_type, __entry->len, __entry->err,
		__entry->nv_status, __entry->reason, __entry->published)
);

/* Field offsets (x86_64): gpu_id=8, stale=12, nv_status=16, outcome=20,
 * reserved=21, reserved2=22.
 */
TRACE_EVENT(nv_gsp_gmc_rx_poll,
	TP_PROTO(struct nv_rs_pci *pci, u8 outcome, u32 stale, u32 nv_status),
	TP_ARGS(pci, outcome, stale, nv_status),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, stale)
		__field(u32, nv_status)
		__field(u8, outcome)
		__field(u8, reserved)
		__field(u16, reserved2)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->stale = stale;
		__entry->nv_status = nv_status;
		__entry->outcome = outcome;
		__entry->reserved = 0;
		__entry->reserved2 = 0;
	),
	TP_printk("gpu_id=0x%x outcome=%u stale=%u nv_status=0x%x",
		__entry->gpu_id, __entry->outcome, __entry->stale,
		__entry->nv_status)
);

/* Field offsets (x86_64): gpu_id=8, reg=12, value=16, kind=20, ok=21,
 * reserved=22.
 */
TRACE_EVENT(nv_gsp_gmc_doorbell,
	TP_PROTO(struct nv_rs_pci *pci, u32 reg, u32 value, u8 kind, u8 ok),
	TP_ARGS(pci, reg, value, kind, ok),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, reg)
		__field(u32, value)
		__field(u8, kind)
		__field(u8, ok)
		__field(u16, reserved)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->reg = reg;
		__entry->value = value;
		__entry->kind = kind;
		__entry->ok = ok;
		__entry->reserved = 0;
	),
	TP_printk("gpu_id=0x%x kind=%u reg=0x%x value=0x%x ok=%u",
		__entry->gpu_id, __entry->kind, __entry->reg, __entry->value,
		__entry->ok)
);

/* Field offsets (x86_64): gpu_id=8, code=12, aux=16, kind=20,
 * nvdm_type=21, reserved=22.
 */
TRACE_EVENT(nv_gsp_gmc_event,
	TP_PROTO(struct nv_rs_pci *pci, u32 code, u32 aux, u8 kind, u8 nvdm_type),
	TP_ARGS(pci, code, aux, kind, nvdm_type),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, code)
		__field(u32, aux)
		__field(u8, kind)
		__field(u8, nvdm_type)
		__field(u16, reserved)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->code = code;
		__entry->aux = aux;
		__entry->kind = kind;
		__entry->nvdm_type = nvdm_type;
		__entry->reserved = 0;
	),
	TP_printk("gpu_id=0x%x type=0x%02x kind=%u code=0x%x aux=0x%x",
		__entry->gpu_id, __entry->nvdm_type, __entry->kind,
		__entry->code, __entry->aux)
);

/* Field offsets (x86_64): gpu_id=8, status=12, a=16, b=20, stage=24,
 * reserved0=25, reserved1=26, reserved2=27.
 */
TRACE_EVENT(nv_gsp_gmc_init,
	TP_PROTO(struct nv_rs_pci *pci, u8 stage, u32 status, u32 a, u32 b),
	TP_ARGS(pci, stage, status, a, b),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, status)
		__field(u32, a)
		__field(u32, b)
		__field(u8, stage)
		__field(u8, reserved0)
		__field(u8, reserved1)
		__field(u8, reserved2)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->status = status;
		__entry->a = a;
		__entry->b = b;
		__entry->stage = stage;
		__entry->reserved0 = 0;
		__entry->reserved1 = 0;
		__entry->reserved2 = 0;
	),
	TP_printk("gpu_id=0x%x stage=%u status=0x%x a=0x%x b=0x%x",
		__entry->gpu_id, __entry->stage, __entry->status, __entry->a,
		__entry->b)
);

/* Field offsets (x86_64): gpu_id=8, offset=12, value=16, write=20, ok=21,
 * reserved=22.
 */
TRACE_EVENT(nv_gsp_mmio,
	TP_PROTO(struct nv_rs_pci *pci, u32 offset, u32 value, u8 write, u8 ok),
	TP_ARGS(pci, offset, value, write, ok),
	TP_STRUCT__entry(
		__field(u32, gpu_id)
		__field(u32, offset)
		__field(u32, value)
		__field(u8, write)
		__field(u8, ok)
		__field(u16, reserved)
	),
	TP_fast_assign(
		__entry->gpu_id = nv_rs_pci_gpu_id(pci);
		__entry->offset = offset;
		__entry->value = value;
		__entry->write = write;
		__entry->ok = ok;
		__entry->reserved = 0;
	),
	TP_printk("gpu_id=0x%x write=%u offset=0x%x value=0x%x ok=%u",
		__entry->gpu_id, __entry->write, __entry->offset, __entry->value,
		__entry->ok)
);

#endif /* _NV_GSP_TRACE_H */

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH .
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE gsp_trace
#include <trace/define_trace.h>
