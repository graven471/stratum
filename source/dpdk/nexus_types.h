#ifndef HEADER_nexus_source_dpdk_nexus_type_h
#define HEADER_nexus_source_dpdk_nexus_type_h

#include "sz/sz_types.h"

typedef u16 nexus_port_id;
typedef u16 nexus_queue_id;
typedef u32 nexus_lcore_id;
typedef i32 nexus_socket_id;

typedef struct nexus_runtime nexus_runtime;
typedef struct nexus_port    nexus_port;
typedef struct nexus_worker  nexus_worker;

typedef struct rte_mbuf    nexus_packet;
typedef struct rte_mempool nexus_mempool;
typedef struct rte_ring    nexus_ring;
typedef struct rte_flow    nexus_flow;

#endif
