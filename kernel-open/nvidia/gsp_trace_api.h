/* SPDX-License-Identifier: MIT */
#ifndef _NV_GSP_TRACE_API_H
#define _NV_GSP_TRACE_API_H

struct nv_rs_pci;

#ifdef NV_RS_PCI_HOST_FIXTURE
static inline void nv_rs_gsp_mmio_trace(struct nv_rs_pci *pci, u32 offset,
					u32 value, unsigned char write,
					unsigned char ok)
{
	(void)pci;
	(void)offset;
	(void)value;
	(void)write;
	(void)ok;
}
#else
#include <linux/types.h>
void nv_rs_gsp_mmio_trace(struct nv_rs_pci *pci, u32 offset, u32 value,
			  u8 write, u8 ok);
#endif

#endif /* _NV_GSP_TRACE_API_H */
