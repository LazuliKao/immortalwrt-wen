/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ZX279132_MINIOLT_H
#define __ZX279132_MINIOLT_H

#include <linux/netdevice.h>
#include <linux/types.h>

struct napi_struct;
struct sk_buff;
enum tc_setup_type;

#define ZX279132_MINIOLT_FLUSH_ALL	0xffffU

struct zx279132_miniolt_ops {
	/*
	 * Called from RX NAPI context when a frame arrives on a mini-OLT
	 * companion port with a non-miniolt_tpid private TPID (e.g. 0x0701
	 * OMCI or 0x0702 FTTR data when the netdev path declines it).
	 * Return true if consumed.
	 */
	bool (*rx_frame)(void *priv, const u8 *frame, unsigned int len,
			 u16 tpid, u16 tag);

	/*
	 * Optional NAPI fastpath hooks for 0x0702 FTTR data frames.
	 * When @want_rx_skb returns true, zx279132_eth builds an skb (zero-copy
	 * via page_pool above copybreak, or napi_alloc_skb fallback) with the
	 * 4-byte private tag already stripped and hands ownership to
	 * @rx_data_skb (which must deliver or free @skb).
	 */
	bool (*want_rx_skb)(void *priv, u16 tpid);
	void (*rx_data_skb)(void *priv, struct napi_struct *napi,
			    struct sk_buff *skb, u16 tpid, u16 tag);

	/*
	 * Optional non-sleeping TX queue backpressure callback invoked under
	 * eth->tx_lock when the shared IDM TX ring stops or wakes.
	 */
	void (*set_tx_queue)(void *priv, bool stop);

	/*
	 * Optional NP hardware flow offload hooks for 0x0702 FTTR data frames.
	 * All callbacks are invoked under RCU read lock (non-sleeping) and
	 * must not acquire RTNL or zx279132_eth_pon_lock.
	 */
	bool (*is_fttr_netdev)(void *priv, const struct net_device *dev);
	bool (*lookup_offload_gem)(void *priv, u16 gem_id);
	void (*account_hw_stats)(void *priv, u16 rx_gem, u16 tx_gem,
				 u64 pkts, u64 bytes);
};

/* Control/probe entry points must be called from sleepable context. */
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
int zx279132_eth_miniolt_setup_tc(struct net_device *dev,
				  enum tc_setup_type type, void *type_data);
/*
 * Synchronously purge offloaded FTTR flows for @gem_id (or
 * ZX279132_MINIOLT_FLUSH_ALL) on behalf of the registered @priv owner.
 * Returns 0 only when all matching hardware entries were invalidated,
 * -ENODEV if @priv is not currently bound, or a negative errno on hardware
 * invalidation failure.
 */
int zx279132_eth_miniolt_offload_flush(void *priv, u16 gem_id);

/*
 * Lockless (RCU) softirq-safe SKB TX fastpath for mini-OLT data frames.
 *
 * Ownership contract:
 *   - NETDEV_TX_BUSY: @skb was NOT modified and NOT freed; caller's queue is
 *     stopped and qdisc will retry.
 *   - NETDEV_TX_OK:   driver owns @skb (queued for DMA or freed on drop).
 *                     When @dropped is non-NULL, *@dropped is set to true if
 *                     @skb was dropped instead of queued.
 */
netdev_tx_t zx279132_eth_miniolt_xmit_skb(struct sk_buff *skb, u16 tpid,
					  u16 tag, bool replace_outer_vlan,
					  bool *dropped);

#endif /* __ZX279132_MINIOLT_H */
