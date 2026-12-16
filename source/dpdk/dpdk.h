#pragma once

#include "dpdk/nexus_result.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"
#include <rte_errno.h>
#include <rte_mempool.h>
#include <stdint.h>

typedef enum : u64
{
  TX_OFFLOAD_VLAN_INSERT = 1ULL << 0,
  TX_OFFLOAD_IPV4_CKSUM  = 1ULL << 1,
  TX_OFFLOAD_UDP_CKSUM   = 1ULL << 2,
  TX_OFFLOAD_TCP_CKSUM   = 1ULL << 3,
  TX_OFFLOAD_TCP_TSO     = 1ULL << 5,
  TX_OFFLOAD_UDP_TSO     = 1ULL << 6,
} tx_offload_flags;

typedef enum : u64
{
  RX_OFFLOAD_VLAN_STRIP = 1ULL << 0,
  RX_OFFLOAD_IPV4_CKSUM = 1ULL << 1,
  RX_OFFLOAD_UDP_CKSUM  = 1ULL << 2,
  RX_OFFLOAD_TCP_CKSUM  = 1ULL << 3,
  RX_OFFLOAD_SCATTER    = 1ULL << 13,
} rx_offload_flags;

struct dpdk_port_config
{
  u16              port_id;
  u16              nb_rx_queues;
  u16              nb_tx_queues;
  u16              nb_rx_descriptors;
  u16              nb_tx_descriptors;
  tx_offload_flags tx_flags;
  rx_offload_flags rx_flags;
  struct rte_mempool* _Nonnull rx_mempool; /* (todo): investigate can we have better design */
};

int init_eal(int argc, char** argv);
int configure_port(struct dpdk_port_config* _Nonnull config);

// sz_define_result(nexus_mempool_result, struct rte_mempool*, nexus_result);
//
// sz_no_discard nexus_mempool_result static inline nexus_mempool_create(const char* name,
//     u32                                                                           n,
//     u32                                                                           elt_size,
//     u32                                                                           cache_size,
//     u32                                                                           priv_data_size,
//     i32                                                                           socket_id,
//     u32                                                                           flags)
// {
//   struct rte_mempool* pool =
//       rte_mempool_create(name, n, elt_size, cache_size, priv_data_size, nullptr, nullptr, nullptr, nullptr, socket_id, flags);
//
//   if(unlikely(pool != nullptr))
//     return sz_err(nexus_mempool_result, nexus_from_rte_errno());
//
//   return sz_ok(nexus_mempool_result, pool);
// }
