#ifndef HEADER_nexus_source_dpdk_nexus_device_h
#define HEADER_nexus_source_dpdk_nexus_device_h

#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"
#include <assert.h>

struct nexus_device
{
  nexus_socket_id socket_id;
  u32             rss_algo_caps;
  u32             speed_caps;
  nexus_port_id   port_id;
  u16             max_rx_queues;
  u16             max_tx_queues;
  u16             min_mtu;
  u16             max_mtu;
  const char*     driver_name;
  u64             rx_offload_caps;
  u64             tx_offload_caps;
  u64             rx_queue_offload_caps;
  u64             tx_queue_offload_caps;
  u64             device_caps;
  u64             rss_type_caps;
};

typedef struct nexus_device nexus_device;

sz_define_result(nexus_device_result, struct nexus_device, nexus_result);

sz_no_discard nexus_device_result nexus_device_query(nexus_port_id port);
void                              nexus_device_dump(const struct nexus_device* dev, usize fd);

sz_no_discard nexus_result device_find(const char* name, nexus_port_id* port);

#endif
