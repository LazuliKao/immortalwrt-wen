/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ZX279132_MINIOLT_H
#define __ZX279132_MINIOLT_H

#include <linux/types.h>

struct zx279132_miniolt_ops {
	/*
	 * Called from RX NAPI context when a frame arrives on a mini-OLT
	 * companion port with a non-miniolt_tpid private TPID (e.g. 0x0701
	 * OMCI or 0x0702 FTTR data). Return true if consumed.
	 */
	bool (*rx_frame)(void *priv, const u8 *frame, unsigned int len,
			 u16 tpid, u16 tag);
};

/* Exported entry points must be called from sleepable context. */
bool zx279132_eth_chip201_present(void);
int zx279132_eth_chip201_read(u32 addr, u32 *val);
int zx279132_eth_chip201_write(u32 addr, u32 val);
int zx279132_eth_chip201_modify(u32 addr, u32 set, u32 clr);

int zx279132_eth_miniolt_register(const struct zx279132_miniolt_ops *ops,
				  void *priv);
void zx279132_eth_miniolt_unregister(void *priv);
bool zx279132_eth_miniolt_bound(void *priv);
int zx279132_eth_miniolt_xmit(const void *frame, unsigned int len,
			      u16 tpid, u16 tag);

#endif /* __ZX279132_MINIOLT_H */
