#include "nexus_device.h"
#include "dpdk/nexus_result.h"
#include "dpdk/nexus_types.h"
#include "sz/sz_result.h"
#include <rte_ethdev.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

sz_no_discard nexus_device_result nexus_device_query(nexus_port_id port)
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

void nexus_device_dump(const struct nexus_device* dev, usize fd)
{
  constexpr usize buf_len = 1024;
  char            buf[buf_len];

  i32 n = __nexus_device_dump(dev, buf, buf_len);
  if(n >= 0 && (usize)n < buf_len)
    /* (todo): maybe handle EINTR */
    write(fd, buf, n);
}
