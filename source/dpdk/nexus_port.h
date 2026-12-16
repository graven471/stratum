#ifndef HEADER_source_dpdk_nexus_port_h
#define HEADER_source_dpdk_nexus_port_h

#include "dpdk/nexus_device.h"
#include "dpdk/nexus_mempool.h"
#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"

enum nexus_port_state
{
  NEXUS_PORT_UNINITIALIZED = 0,
  NEXUS_PORT_CONFIGURED,
  NEXUS_PORT_RUNNING,
};

typedef enum nexus_port_state nexus_port_state;

struct nexus_port_config
{
  const nexus_device* device;
  u16                 nb_tx_queue;
  u16                 nb_rx_queue;
  u16                 nb_tx_desc;
  u16                 nb_rx_desc;
  u64                 rx_offloads;
  u64                 tx_offloads;
  bool                promiscuous;
};

typedef struct nexus_port_config nexus_port_config;

struct nexus_port
{
  nexus_port_state  state;
  nexus_device*     device;
  nexus_mempool*    rx_pool;
  nexus_port_config config;
};

typedef struct nexus_port nexus_port;

sz_define_result(nexus_port_result, nexus_port*, nexus_result);

#endif
