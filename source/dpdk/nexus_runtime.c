#include "nexus_runtime.h"
#include "dpdk/nexus_device.h"
#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/arena.h"
#include "sz/sz_result.h"
#include <rte_build_config.h>
#include <rte_eal.h>
#include <rte_ethdev.h>

nexus_runtime_result nexus_runtime_create(const nexus_runtime_config* config)
{
  if(rte_eal_init(config->argc, config->argv) < 0)
    return sz_err(nexus_runtime_result, nexus_from_rte_errno());

  constexpr struct sz_arena_config arena_cfg = {.capacity = 2048, .flags = ARENA_FLAG_NONE, .pre_fault = false};
  struct sz_arena                  arena     = {};

  if(sz_arena_init(&arena_cfg, &arena) < 0)
    return sz_err(nexus_runtime_result, NEXUS_MEMORY_ERROR);

  /* we know this will not fail since there is enough capacity and correct alignment */
  nexus_runtime* rt = sz_arena_alloc_zeroed(&arena, sizeof *rt, alignof(nexus_runtime));
  rt->arena         = arena;

  /* allocate memory for ports */
  rt->ports = sz_arena_alloc(&rt->arena, RTE_MAX_ETHPORTS * sizeof *rt->ports, alignof(nexus_port_id));

  /* we know this will not fail since there is enough capacity and correct alignment */
  rt->devices = sz_arena_alloc(&rt->arena, rte_eth_dev_count_avail() * sizeof *rt->devices, alignof(nexus_device));

  nexus_port_id port_id;

  RTE_ETH_FOREACH_DEV(port_id)
  {
    rt->devices[rt->nb_device] = sz_try_cleanup(nexus_runtime_result, nexus_device_query(port_id), sz_arena_release(&rt->arena));

    rt->ports[rt->nb_port++] = port_id;
    rt->nb_device++;
  }

  return sz_ok(nexus_runtime_result, rt);
}
