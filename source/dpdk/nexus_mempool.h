#ifndef HEADER_source_dpdk_nexus_mempool_h
#define HEADER_source_dpdk_nexus_mempool_h

#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"
#include <rte_mbuf_core.h>
#include <rte_mempool.h>

struct nexus_packet_config
{
  const char*     name;
  nexus_socket_id socket_id;
  u32             n;
  u32             elem_size;
  u32             cache_size;
  u16             priv_size;
  u16             data_room_size;
};

typedef struct nexus_packet_config nexus_packet_config;

struct nexus_packet
{
  struct rte_mbuf* handle;
};

sz_define_result(nexus_packet_result, nexus_packet, nexus_result);

#endif
