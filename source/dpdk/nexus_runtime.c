#include "nexus_runtime.h"
#include "dpdk/nexus_device.h"
#include "dpdk/nexus_port.h"
#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/arena.h"
#include "sz/sz_result.h"
#include <rte_build_config.h>
#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_lcore.h>
#include <rte_mbuf.h>
#include <stdio.h>
#include <unistd.h>

nexus_runtime_result nexus_runtime_create(const nexus_runtime_config* config)
{
  if(rte_eal_init(config->argc, config->argv) < 0)
    return sz_err(nexus_runtime_result, nexus_from_rte_errno());

  constexpr struct sz_arena_config arena_cfg = {.capacity = 2048, .flags = ARENA_FLAG_NONE, .pre_fault = false};
  struct sz_arena                  arena     = {};

  if(sz_arena_init(&arena_cfg, &arena) != 0)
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
    rt->devices[rt->nb_device] =
        sz_try_cleanup(nexus_runtime_result, nexus_runtime_device_query(port_id), sz_arena_release(&rt->arena));
    rt->nb_device++;
  }

  u16 lcore_id;
  RTE_LCORE_FOREACH(lcore_id)
  {
    nexus_socket_id skt_id = rte_lcore_to_socket_id(lcore_id);
    printf("lcore = %u, socket_id = %u\n", lcore_id, skt_id);
  }

  return sz_ok(nexus_runtime_result, rt);
}

nexus_port_result nexus_runtime_create_port(nexus_runtime* rt, const nexus_port_config* cfg)
{
  struct rte_eth_conf eth_conf = {};
  if(rte_eth_dev_configure(cfg->device->port_id, cfg->nb_rx_queue, cfg->nb_tx_queue, &eth_conf) < 0)
    return sz_err(nexus_port_result, nexus_from_rte_errno());

  nexus_port* port = sz_arena_alloc_zeroed(&rt->arena, sizeof *port, alignof(nexus_port));
  if(unlikely(port == nullptr))
    return sz_err(nexus_port_result, NEXUS_ERR_MEMORY_ALLOC);

  for(u16 q = 0; q < cfg->nb_tx_desc; q++)
  {
    struct rte_eth_txconf tx_conf = {.offloads = cfg->device->tx_offload_caps};
    if(rte_eth_tx_queue_setup(cfg->device->port_id, q, cfg->nb_tx_desc, cfg->device->socket_id, &tx_conf) != 0)
      sz_err(nexus_port_result, nexus_from_rte_errno());
  }

  for(u16 q = 0; q < cfg->nb_rx_desc; q++)
  {
    struct rte_eth_rxconf rx_conf = {.offloads = cfg->rx_offloads};
    rte_eth_rx_queue_setup(cfg->device->port_id, q, cfg->nb_rx_desc, cfg->device->socket_id, &rx_conf, nullptr);
  }

  return sz_ok(nexus_port_result, port);
}

// sz_no_discard nexus_packet_result nexus_runtime_packet_create(nexus_runtime* rt, const nexus_packet_config* cfg)
// {
//   rte_pktmbuf_pool_create(cfg->name, cfg->n, cfg->cache_size, cfg->priv_size, cfg->data_room_size, rte_socket_id());
// }

sz_no_discard nexus_device_result nexus_runtime_device_query(nexus_port_id port)
{
#define err(e) sz_err(nexus_device_result, e)

  if(!rte_eth_dev_is_valid_port(port))
    return err(NEXUS_ERR_PORT_INVALID);

  nexus_socket_id skt_id = rte_eth_dev_socket_id(port);

  struct rte_eth_dev_info dev_info = {};
  if(rte_eth_dev_info_get(port, &dev_info) != 0)
    return err(nexus_from_rte_errno());

  struct nexus_device nexus_dev = {.port_id = port,
      .socket_id                            = skt_id,
      .driver_name                          = dev_info.driver_name,
      .speed_caps                           = dev_info.speed_capa,
      .max_tx_queues                        = dev_info.max_tx_queues,
      .max_rx_queues                        = dev_info.max_rx_queues,
      .min_mtu                              = dev_info.min_mtu,
      .max_mtu                              = dev_info.max_mtu,
      .rx_offload_caps                      = dev_info.rx_offload_capa,
      .tx_offload_caps                      = dev_info.tx_offload_capa,
      .rx_queue_offload_caps                = dev_info.rx_queue_offload_capa,
      .tx_queue_offload_caps                = dev_info.tx_queue_offload_capa,
      .rss_type_caps                        = dev_info.flow_type_rss_offloads,
      .rss_algo_caps                        = dev_info.rss_algo_capa,
      .device_caps                          = dev_info.dev_capa};

#undef err

  return sz_ok(nexus_device_result, nexus_dev);
}

static inline i32 __nexus_device_dump(const struct nexus_device* dev, char* buf, usize len)
{
  return snprintf(buf, len,
      "==================== NEXUS DEVICE ====================\n"
      "  driver_name           = %s\n"
      "  socket_id             = %d\n"
      "  port_id               = %u\n"
      "  max_rx_queues         = %u\n"
      "  speed_caps            = %u\n"
      "  max_tx_queues         = %u\n"
      "  min_mtu               = %u\n"
      "  max_mtu               = %u\n"
      "  rss_algo_caps         = 0x%08" PRIx32
      "\n"
      "  rx_offload_caps       = 0x%016" PRIx64
      "\n"
      "  tx_offload_caps       = 0x%016" PRIx64
      "\n"
      "  rx_queue_offload_caps = 0x%016" PRIx64
      "\n"
      "  tx_queue_offload_caps = 0x%016" PRIx64
      "\n"
      "  device_caps           = 0x%016" PRIx64
      "\n"
      "  rss_type_caps         = 0x%016" PRIx64
      "\n"
      "======================================================\n",
      dev->driver_name ? dev->driver_name : "(null)", dev->socket_id, dev->port_id, dev->max_rx_queues, dev->speed_caps,
      dev->max_tx_queues, dev->min_mtu, dev->max_mtu, dev->rss_algo_caps, dev->rx_offload_caps, dev->tx_offload_caps,
      dev->rx_queue_offload_caps, dev->tx_queue_offload_caps, dev->device_caps, dev->rss_type_caps);
}

void nexus_runtime_device_dump(const struct nexus_device* dev, usize fd)
{
  constexpr usize buf_len = 1024;
  char            buf[buf_len];

  i32 n = __nexus_device_dump(dev, buf, buf_len);
  if(n >= 0 && (usize)n < buf_len)
    /* (todo): maybe handle EINTR */
    write(fd, buf, n);
}
