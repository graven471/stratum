#ifndef HEADER_source_dpdk_nexus_runtime_h
#define HEADER_source_dpdk_nexus_runtime_h

#include "dpdk/nexus_device.h"
#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/arena.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"

/*
 * nexus_device: contains state specific to an Ethernet device.
 * nexus_runtime: contains state shared across the entire engine and owns all Nexus-managed resources.
 */

struct nexus_runtime
{
  nexus_port_id*  ports;
  u16             nb_port;
  nexus_device*   devices;
  u16             nb_device;
  struct sz_arena arena;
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

nexus_result nexus_runtime_start(nexus_runtime* runtime);
nexus_result nexus_runtime_stop(nexus_runtime* runtime);

nexus_result nexus_runtime_destroy(nexus_runtime* runtime);

#endif
