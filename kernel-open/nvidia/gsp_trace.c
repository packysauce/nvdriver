// SPDX-License-Identifier: MIT
/*
 * C entry points for the GMC/NVDM tracepoints called from the Rust transport.
 *
 * Tracing stays behind the tracepoint static key: when no ftrace/perf/BPF
 * consumer has enabled the event, the wrappers only execute the disabled-key
 * branch. Payloads are never copied here; consumers that need bytes read them
 * through the event's payload pointer inside their callback.
 */
#include <linux/types.h>

#define CREATE_TRACE_POINTS
#include "gsp_trace.h"
#include "gsp_trace_api.h"

void nv_rs_gsp_gmc_trace_tx(struct nv_rs_pci *pci, const u8 *payload,
			    u32 len, u8 nvdm_type);
void nv_rs_gsp_gmc_trace_tx(struct nv_rs_pci *pci, const u8 *payload,
			    u32 len, u8 nvdm_type)
{
	if (payload && len)
		trace_nv_gsp_gmc_tx(pci, payload, len, nvdm_type);
}

void nv_rs_gsp_gmc_trace_rx(struct nv_rs_pci *pci, const u8 *payload,
			    u32 len, u8 nvdm_type);
void nv_rs_gsp_gmc_trace_rx(struct nv_rs_pci *pci, const u8 *payload,
			    u32 len, u8 nvdm_type)
{
	if (payload && len)
		trace_nv_gsp_gmc_rx(pci, payload, len, nvdm_type);
}

void nv_rs_gsp_gmc_trace_tx_fail(struct nv_rs_pci *pci, const u8 *payload,
				 u32 len, u8 nvdm_type, int err, u32 nv_status,
				 u8 reason, u8 published);
void nv_rs_gsp_gmc_trace_tx_fail(struct nv_rs_pci *pci, const u8 *payload,
				 u32 len, u8 nvdm_type, int err, u32 nv_status,
				 u8 reason, u8 published)
{
	trace_nv_gsp_gmc_tx_fail(pci, payload, len, nvdm_type, err, nv_status,
				 reason, published);
}

void nv_rs_gsp_gmc_trace_rx_poll(struct nv_rs_pci *pci, u8 outcome, u32 stale,
				 u32 nv_status);
void nv_rs_gsp_gmc_trace_rx_poll(struct nv_rs_pci *pci, u8 outcome, u32 stale,
				 u32 nv_status)
{
	trace_nv_gsp_gmc_rx_poll(pci, outcome, stale, nv_status);
}

void nv_rs_gsp_gmc_trace_doorbell(struct nv_rs_pci *pci, u32 reg, u32 value,
				  u8 kind, u8 ok);
void nv_rs_gsp_gmc_trace_doorbell(struct nv_rs_pci *pci, u32 reg, u32 value,
				  u8 kind, u8 ok)
{
	trace_nv_gsp_gmc_doorbell(pci, reg, value, kind, ok);
}

void nv_rs_gsp_gmc_trace_event(struct nv_rs_pci *pci, u32 code, u32 aux,
			       u8 kind, u8 nvdm_type);
void nv_rs_gsp_gmc_trace_event(struct nv_rs_pci *pci, u32 code, u32 aux,
			       u8 kind, u8 nvdm_type)
{
	trace_nv_gsp_gmc_event(pci, code, aux, kind, nvdm_type);
}

void nv_rs_gsp_gmc_trace_init(struct nv_rs_pci *pci, u8 stage, u32 status,
			      u32 a, u32 b);
void nv_rs_gsp_gmc_trace_init(struct nv_rs_pci *pci, u8 stage, u32 status,
			      u32 a, u32 b)
{
	trace_nv_gsp_gmc_init(pci, stage, status, a, b);
}

void nv_rs_gsp_mmio_trace(struct nv_rs_pci *pci, u32 offset, u32 value,
			  u8 write, u8 ok)
{
	trace_nv_gsp_mmio(pci, offset, value, write, ok);
}
