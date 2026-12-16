#ifndef HEADER_source_dpdk_nexus_runtime_h
#define HEADER_source_dpdk_nexus_runtime_h

#include "dpdk/nexus_device.h"
#include "dpdk/nexus_mempool.h"
#include "dpdk/nexus_port.h"
#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/arena.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"

struct nexus_runtime
{
  nexus_port_id*  ports;
  u16             nb_port;
  nexus_device*   devices;
  u16             nb_device;
  struct sz_arena arena;
  nexus_mempool*  mempool;
  usize           nb_mempool;
};

typedef struct nexus_runtime nexus_runtime;

struct nexus_runtime_config
{
  i32    argc;
  char** argv;
};

typedef struct nexus_runtime_config nexus_runtime_config;

sz_define_result(nexus_runtime_result, nexus_runtime*, nexus_result);

nexus_runtime_result nexus_runtime_create(const nexus_runtime_config* config);
nexus_port_result    nexus_runtime_create_port(nexus_runtime* rt, const nexus_port_config* cfg);

sz_no_discard nexus_device_result nexus_runtime_device_query(nexus_port_id port);
void                              nexus_runtime_device_dump(const struct nexus_device* dev, usize fd);
sz_no_discard nexus_result        nexus_runtime_device_find(const char* name, nexus_port_id* port);

sz_no_discard nexus_packet_result nexus_runtime_packet_create(nexus_runtime* rt, const nexus_packet_config* cfg);

nexus_result nexus_runtime_start(nexus_runtime* runtime);
nexus_result nexus_runtime_stop(nexus_runtime* runtime);

nexus_result nexus_runtime_destroy(nexus_runtime* runtime);

#endif
