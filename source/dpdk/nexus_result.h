#ifndef NEXUS_RESULT_H
#define NEXUS_RESULT_H

#include "sz/sz_types.h"
#include <limits.h>
#include <sys/cdefs.h>

#define NEXUS_RESULT_LIST(X)                                                                                           \
  /* General */                                                                                                        \
  X(NEXUS_UNSET)                                                                                                       \
  X(NEXUS_OK)                                                                                                          \
  X(NEXUS_NOT_IMPLEMENTED)                                                                                             \
  X(NEXUS_INTERNAL_ERROR)                                                                                              \
  X(NEXUS_UNKNOWN_ERROR)                                                                                               \
  X(NEXUS_INVALID_ARGUMENT)                                                                                            \
  X(NEXUS_INVALID_STATE)                                                                                               \
  X(NEXUS_INVALID_CONFIG)                                                                                              \
  X(NEXUS_INVALID_HANDLE)                                                                                              \
  X(NEXUS_INVALID_ALIGNMENT)                                                                                           \
  X(NEXUS_NULL_POINTER)                                                                                                \
  X(NEXUS_OUT_OF_RANGE)                                                                                                \
  X(NEXUS_OVERFLOW)                                                                                                    \
  X(NEXUS_UNDERFLOW)                                                                                                   \
  X(NEXUS_ALREADY_INITIALIZED)                                                                                         \
  X(NEXUS_NOT_INITIALIZED)                                                                                             \
  X(NEXUS_ALREADY_EXISTS)                                                                                              \
  X(NEXUS_NOT_FOUND)                                                                                                   \
  X(NEXUS_PERMISSION_DENIED)                                                                                           \
  X(NEXUS_RESOURCE_BUSY)                                                                                               \
  X(NEXUS_RESOURCE_EXHAUSTED)                                                                                          \
  X(NEXUS_OPERATION_ABORTED)                                                                                           \
  X(NEXUS_OPERATION_INTERRUPTED)                                                                                       \
  X(NEXUS_TIMEOUT)                                                                                                     \
  X(NEXUS_WOULD_BLOCK)                                                                                                 \
  X(NEXUS_TRY_AGAIN)                                                                                                   \
  X(NEXUS_UNSUPPORTED_FEATURE)                                                                                         \
  X(NEXUS_UNSUPPORTED_OPERATION)                                                                                       \
  X(NEXUS_PARTIAL_SUCCESS)                                                                                             \
                                                                                                                       \
  /* Environment Abstraction Layer */                                                                                  \
  X(NEXUS_ERR_EAL_INIT)                                                                                                \
  X(NEXUS_ERR_EAL_CLEANUP)                                                                                             \
  X(NEXUS_ERR_EAL_ARGS)                                                                                                \
  X(NEXUS_ERR_EAL_CONFIG)                                                                                              \
  X(NEXUS_ERR_EAL_VERSION_MISMATCH)                                                                                    \
  X(NEXUS_ERR_EAL_PRIMARY_NOT_FOUND)                                                                                   \
  X(NEXUS_ERR_EAL_SECONDARY_ATTACH)                                                                                    \
  X(NEXUS_ERR_EAL_PROCESS_TYPE)                                                                                        \
  X(NEXUS_ERR_EAL_FILE_PREFIX)                                                                                         \
  X(NEXUS_ERR_EAL_RUNTIME_DIR)                                                                                         \
  X(NEXUS_ERR_EAL_SHARED_CONFIG)                                                                                       \
                                                                                                                       \
  /* CPU / Lcore */                                                                                                    \
  X(NEXUS_ERR_CPU_UNSUPPORTED)                                                                                         \
  X(NEXUS_ERR_CPU_FEATURE_MISSING)                                                                                     \
  X(NEXUS_ERR_LCORE_INVALID)                                                                                           \
  X(NEXUS_ERR_LCORE_DISABLED)                                                                                          \
  X(NEXUS_ERR_LCORE_BUSY)                                                                                              \
  X(NEXUS_ERR_LCORE_UNAVAILABLE)                                                                                       \
  X(NEXUS_ERR_LCORE_LAUNCH)                                                                                            \
  X(NEXUS_ERR_LCORE_AFFINITY)                                                                                          \
  X(NEXUS_ERR_LCORE_REGISTER)                                                                                          \
  X(NEXUS_ERR_LCORE_WAIT)                                                                                              \
  X(NEXUS_ERR_LCORE_MAPPING)                                                                                           \
  X(NEXUS_ERR_MAIN_LCORE)                                                                                              \
  X(NEXUS_ERR_NO_WORKER_LCORES)                                                                                        \
  X(NEXUS_ERR_NUMA_NODE_INVALID)                                                                                       \
  X(NEXUS_ERR_NUMA_SOCKET_UNAVAILABLE)                                                                                 \
  X(NEXUS_ERR_NUMA_MISMATCH)                                                                                           \
                                                                                                                       \
  /* Memory */                                                                                                         \
  X(NEXUS_MEMORY_ERROR)                                                                                                \
  X(NEXUS_ERR_MEMORY_ALLOC)                                                                                            \
  X(NEXUS_ERR_MEMORY_REALLOC)                                                                                          \
  X(NEXUS_ERR_MEMORY_RESERVE)                                                                                          \
  X(NEXUS_ERR_MEMORY_MAP)                                                                                              \
  X(NEXUS_ERR_MEMORY_UNMAP)                                                                                            \
  X(NEXUS_ERR_MEMORY_LOCK)                                                                                             \
  X(NEXUS_ERR_MEMORY_ALIGNMENT)                                                                                        \
  X(NEXUS_ERR_MEMORY_CORRUPTION)                                                                                       \
  X(NEXUS_ERR_MEMORY_REGION_INVALID)                                                                                   \
  X(NEXUS_ERR_MEMORY_SEGMENT_LIMIT)                                                                                    \
  X(NEXUS_ERR_HUGEPAGE_UNAVAILABLE)                                                                                    \
  X(NEXUS_ERR_HUGEPAGE_INSUFFICIENT)                                                                                   \
  X(NEXUS_ERR_HUGEPAGE_MOUNT)                                                                                          \
  X(NEXUS_ERR_HUGEPAGE_SIZE)                                                                                           \
  X(NEXUS_ERR_MEMZONE_RESERVE)                                                                                         \
  X(NEXUS_ERR_MEMZONE_LOOKUP)                                                                                          \
  X(NEXUS_ERR_MEMZONE_LIMIT)                                                                                           \
  X(NEXUS_ERR_MEMZONE_EXISTS)                                                                                          \
  X(NEXUS_ERR_MEMZONE_FREE)                                                                                            \
  X(NEXUS_ERR_EXTERNAL_MEMORY_REGISTER)                                                                                \
  X(NEXUS_ERR_EXTERNAL_MEMORY_UNREGISTER)                                                                              \
  X(NEXUS_ERR_EXTERNAL_MEMORY_ATTACH)                                                                                  \
  X(NEXUS_ERR_EXTERNAL_MEMORY_DETACH)                                                                                  \
                                                                                                                       \
  /* PCI / VFIO / IOMMU */                                                                                             \
  X(NEXUS_ERR_PCI_SCAN)                                                                                                \
  X(NEXUS_ERR_PCI_PROBE)                                                                                               \
  X(NEXUS_ERR_PCI_DEVICE_NOT_FOUND)                                                                                    \
  X(NEXUS_ERR_PCI_ADDRESS_INVALID)                                                                                     \
  X(NEXUS_ERR_PCI_BAR_MAP)                                                                                             \
  X(NEXUS_ERR_PCI_CONFIG_READ)                                                                                         \
  X(NEXUS_ERR_PCI_CONFIG_WRITE)                                                                                        \
  X(NEXUS_ERR_PCI_DRIVER_BIND)                                                                                         \
  X(NEXUS_ERR_PCI_DRIVER_UNBIND)                                                                                       \
  X(NEXUS_ERR_VFIO_UNAVAILABLE)                                                                                        \
  X(NEXUS_ERR_VFIO_CONTAINER)                                                                                          \
  X(NEXUS_ERR_VFIO_GROUP)                                                                                              \
  X(NEXUS_ERR_VFIO_DEVICE)                                                                                             \
  X(NEXUS_ERR_VFIO_DMA_MAP)                                                                                            \
  X(NEXUS_ERR_VFIO_DMA_UNMAP)                                                                                          \
  X(NEXUS_ERR_IOMMU_UNAVAILABLE)                                                                                       \
  X(NEXUS_ERR_IOMMU_GROUP_INVALID)                                                                                     \
  X(NEXUS_ERR_IOVA_INVALID)                                                                                            \
  X(NEXUS_ERR_IOVA_MODE_UNSUPPORTED)                                                                                   \
  X(NEXUS_ERR_IOVA_TRANSLATION)                                                                                        \
  X(NEXUS_ERR_UIO_UNAVAILABLE)                                                                                         \
                                                                                                                       \
  /* Device / PMD */                                                                                                   \
  X(NEXUS_ERR_NO_DEVICES)                                                                                              \
  X(NEXUS_ERR_DEVICE_NOT_FOUND)                                                                                        \
  X(NEXUS_ERR_DEVICE_UNSUPPORTED)                                                                                      \
  X(NEXUS_ERR_DEVICE_PROBE)                                                                                            \
  X(NEXUS_ERR_DEVICE_ATTACH)                                                                                           \
  X(NEXUS_ERR_DEVICE_DETACH)                                                                                           \
  X(NEXUS_ERR_DEVICE_REMOVED)                                                                                          \
  X(NEXUS_ERR_DEVICE_RESET)                                                                                            \
  X(NEXUS_ERR_DEVICE_BUSY)                                                                                             \
  X(NEXUS_ERR_DEVICE_IO)                                                                                               \
  X(NEXUS_ERR_DEVICE_NOT_READY)                                                                                        \
  X(NEXUS_ERR_DEVICE_HOTPLUG)                                                                                          \
  X(NEXUS_ERR_PMD_NOT_FOUND)                                                                                           \
  X(NEXUS_ERR_PMD_INIT)                                                                                                \
  X(NEXUS_ERR_PMD_UNSUPPORTED)                                                                                         \
  X(NEXUS_ERR_PMD_OPERATION)                                                                                           \
  X(NEXUS_ERR_FIRMWARE_INCOMPATIBLE)                                                                                   \
  X(NEXUS_ERR_FIRMWARE_COMMAND)                                                                                        \
  X(NEXUS_ERR_HARDWARE_FAILURE)                                                                                        \
                                                                                                                       \
  /* Ethernet Port */                                                                                                  \
  X(NEXUS_ERR_PORT_INVALID)                                                                                            \
  X(NEXUS_ERR_PORT_NOT_FOUND)                                                                                          \
  X(NEXUS_ERR_PORT_CONFIGURE)                                                                                          \
  X(NEXUS_ERR_PORT_START)                                                                                              \
  X(NEXUS_ERR_PORT_STOP)                                                                                               \
  X(NEXUS_ERR_PORT_CLOSE)                                                                                              \
  X(NEXUS_ERR_PORT_RESET)                                                                                              \
  X(NEXUS_ERR_PORT_NOT_STARTED)                                                                                        \
  X(NEXUS_ERR_PORT_ALREADY_STARTED)                                                                                    \
  X(NEXUS_ERR_PORT_INFO)                                                                                               \
  X(NEXUS_ERR_PORT_STATS)                                                                                              \
  X(NEXUS_ERR_PORT_XSTATS)                                                                                             \
  X(NEXUS_ERR_PORT_LINK_DOWN)                                                                                          \
  X(NEXUS_ERR_PORT_LINK_TIMEOUT)                                                                                       \
  X(NEXUS_ERR_PORT_LINK_CONFIG)                                                                                        \
  X(NEXUS_ERR_PORT_SPEED_UNSUPPORTED)                                                                                  \
  X(NEXUS_ERR_PORT_DUPLEX_UNSUPPORTED)                                                                                 \
  X(NEXUS_ERR_PORT_MTU_INVALID)                                                                                        \
  X(NEXUS_ERR_PORT_MTU_SET)                                                                                            \
  X(NEXUS_ERR_PORT_MAC_INVALID)                                                                                        \
  X(NEXUS_ERR_PORT_MAC_SET)                                                                                            \
  X(NEXUS_ERR_PORT_MAC_FILTER)                                                                                         \
  X(NEXUS_ERR_PORT_PROMISCUOUS)                                                                                        \
  X(NEXUS_ERR_PORT_ALLMULTICAST)                                                                                       \
  X(NEXUS_ERR_PORT_MULTICAST_FILTER)                                                                                   \
  X(NEXUS_ERR_PORT_FLOW_CONTROL)                                                                                       \
  X(NEXUS_ERR_PORT_LOOPBACK)                                                                                           \
  X(NEXUS_ERR_PORT_FEC)                                                                                                \
  X(NEXUS_ERR_PORT_AUTONEGOTIATION)                                                                                    \
  X(NEXUS_ERR_PORT_ISOLATION)                                                                                          \
                                                                                                                       \
  /* RX Queue */                                                                                                       \
  X(NEXUS_ERR_RX_QUEUE_INVALID)                                                                                        \
  X(NEXUS_ERR_RX_QUEUE_LIMIT)                                                                                          \
  X(NEXUS_ERR_RX_QUEUE_SETUP)                                                                                          \
  X(NEXUS_ERR_RX_QUEUE_START)                                                                                          \
  X(NEXUS_ERR_RX_QUEUE_STOP)                                                                                           \
  X(NEXUS_ERR_RX_QUEUE_NOT_READY)                                                                                      \
  X(NEXUS_ERR_RX_QUEUE_NOT_CONFIGURED)                                                                                 \
  X(NEXUS_ERR_RX_QUEUE_NOT_STARTED)                                                                                    \
  X(NEXUS_ERR_RX_QUEUE_BUSY)                                                                                           \
  X(NEXUS_ERR_RX_QUEUE_OWNER)                                                                                          \
  X(NEXUS_ERR_RX_DESC_INVALID)                                                                                         \
  X(NEXUS_ERR_RX_DESC_ALIGNMENT)                                                                                       \
  X(NEXUS_ERR_RX_DESC_UNAVAILABLE)                                                                                     \
  X(NEXUS_ERR_RX_DESC_STATUS)                                                                                          \
  X(NEXUS_ERR_RX_BUFFER_SIZE)                                                                                          \
  X(NEXUS_ERR_RX_BUFFER_EXHAUSTED)                                                                                     \
  X(NEXUS_ERR_RX_BURST_LIMIT)                                                                                          \
  X(NEXUS_ERR_RX_OFFLOAD_CONFIG)                                                                                       \
  X(NEXUS_ERR_RX_CALLBACK_REGISTER)                                                                                    \
  X(NEXUS_ERR_RX_CALLBACK_REMOVE)                                                                                      \
                                                                                                                       \
  /* TX Queue */                                                                                                       \
  X(NEXUS_ERR_TX_QUEUE_INVALID)                                                                                        \
  X(NEXUS_ERR_TX_QUEUE_LIMIT)                                                                                          \
  X(NEXUS_ERR_TX_QUEUE_SETUP)                                                                                          \
  X(NEXUS_ERR_TX_QUEUE_START)                                                                                          \
  X(NEXUS_ERR_TX_QUEUE_STOP)                                                                                           \
  X(NEXUS_ERR_TX_QUEUE_NOT_READY)                                                                                      \
  X(NEXUS_ERR_TX_QUEUE_NOT_CONFIGURED)                                                                                 \
  X(NEXUS_ERR_TX_QUEUE_NOT_STARTED)                                                                                    \
  X(NEXUS_ERR_TX_QUEUE_BUSY)                                                                                           \
  X(NEXUS_ERR_TX_QUEUE_OWNER)                                                                                          \
  X(NEXUS_ERR_TX_DESC_INVALID)                                                                                         \
  X(NEXUS_ERR_TX_DESC_ALIGNMENT)                                                                                       \
  X(NEXUS_ERR_TX_DESC_UNAVAILABLE)                                                                                     \
  X(NEXUS_ERR_TX_DESC_STATUS)                                                                                          \
  X(NEXUS_ERR_TX_QUEUE_FULL)                                                                                           \
  X(NEXUS_ERR_TX_PREPARE)                                                                                              \
  X(NEXUS_ERR_TX_BACKPRESSURE)                                                                                         \
  X(NEXUS_ERR_TX_CLEANUP)                                                                                              \
  X(NEXUS_ERR_TX_BURST_LIMIT)                                                                                          \
  X(NEXUS_ERR_TX_OFFLOAD_CONFIG)                                                                                       \
  X(NEXUS_ERR_TX_CALLBACK_REGISTER)                                                                                    \
  X(NEXUS_ERR_TX_CALLBACK_REMOVE)                                                                                      \
                                                                                                                       \
  /* Mempool */                                                                                                        \
  X(NEXUS_ERR_MEMPOOL_CREATE)                                                                                          \
  X(NEXUS_ERR_MEMPOOL_LOOKUP)                                                                                          \
  X(NEXUS_ERR_MEMPOOL_EXISTS)                                                                                          \
  X(NEXUS_ERR_MEMPOOL_EMPTY)                                                                                           \
  X(NEXUS_ERR_MEMPOOL_FULL)                                                                                            \
  X(NEXUS_ERR_MEMPOOL_EXHAUSTED)                                                                                       \
  X(NEXUS_ERR_MEMPOOL_POPULATE)                                                                                        \
  X(NEXUS_ERR_MEMPOOL_INVALID_SIZE)                                                                                    \
  X(NEXUS_ERR_MEMPOOL_INVALID_CACHE_SIZE)                                                                              \
  X(NEXUS_ERR_MEMPOOL_INVALID_OBJECT_SIZE)                                                                             \
  X(NEXUS_ERR_MEMPOOL_INVALID_ALIGNMENT)                                                                               \
  X(NEXUS_ERR_MEMPOOL_OPS_UNSUPPORTED)                                                                                 \
  X(NEXUS_ERR_MEMPOOL_OPS_CONFIG)                                                                                      \
  X(NEXUS_ERR_MEMPOOL_CORRUPTION)                                                                                      \
  X(NEXUS_ERR_MEMPOOL_OBJECT_INVALID)                                                                                  \
  X(NEXUS_ERR_MEMPOOL_OBJECT_IN_USE)                                                                                   \
  X(NEXUS_ERR_MEMPOOL_NUMA_MISMATCH)                                                                                   \
                                                                                                                       \
  /* Mbuf */                                                                                                           \
  X(NEXUS_ERR_MBUF_ALLOC)                                                                                              \
  X(NEXUS_ERR_MBUF_ALLOC_BULK)                                                                                         \
  X(NEXUS_ERR_MBUF_INVALID)                                                                                            \
  X(NEXUS_ERR_MBUF_CORRUPTION)                                                                                         \
  X(NEXUS_ERR_MBUF_CLONE)                                                                                              \
  X(NEXUS_ERR_MBUF_COPY)                                                                                               \
  X(NEXUS_ERR_MBUF_ATTACH)                                                                                             \
  X(NEXUS_ERR_MBUF_CHAIN)                                                                                              \
  X(NEXUS_ERR_MBUF_LINEARIZE)                                                                                          \
  X(NEXUS_ERR_MBUF_APPEND)                                                                                             \
  X(NEXUS_ERR_MBUF_PREPEND)                                                                                            \
  X(NEXUS_ERR_MBUF_TRIM)                                                                                               \
  X(NEXUS_ERR_MBUF_ADJUST)                                                                                             \
  X(NEXUS_ERR_MBUF_READ)                                                                                               \
  X(NEXUS_ERR_MBUF_HEADROOM)                                                                                           \
  X(NEXUS_ERR_MBUF_TAILROOM)                                                                                           \
  X(NEXUS_ERR_MBUF_DATA_ROOM)                                                                                          \
  X(NEXUS_ERR_MBUF_DATA_OFFSET)                                                                                        \
  X(NEXUS_ERR_MBUF_DATA_LENGTH)                                                                                        \
  X(NEXUS_ERR_MBUF_PACKET_LENGTH)                                                                                      \
  X(NEXUS_ERR_MBUF_SEGMENT_LIMIT)                                                                                      \
  X(NEXUS_ERR_MBUF_SEGMENT_INVALID)                                                                                    \
  X(NEXUS_ERR_MBUF_REFCOUNT)                                                                                           \
  X(NEXUS_ERR_MBUF_REFCOUNT_OVERFLOW)                                                                                  \
  X(NEXUS_ERR_MBUF_SHARED)                                                                                             \
  X(NEXUS_ERR_MBUF_NOT_CONTIGUOUS)                                                                                     \
  X(NEXUS_ERR_MBUF_EXTERNAL_BUFFER)                                                                                    \
  X(NEXUS_ERR_MBUF_DYNAMIC_FIELD_REGISTER)                                                                             \
  X(NEXUS_ERR_MBUF_DYNAMIC_FLAG_REGISTER)                                                                              \
  X(NEXUS_ERR_MBUF_DYNAMIC_FIELD_LOOKUP)                                                                               \
  X(NEXUS_ERR_MBUF_DYNAMIC_FLAG_LOOKUP)                                                                                \
                                                                                                                       \
  /* Ring */                                                                                                           \
  X(NEXUS_ERR_RING_CREATE)                                                                                             \
  X(NEXUS_ERR_RING_LOOKUP)                                                                                             \
  X(NEXUS_ERR_RING_EXISTS)                                                                                             \
  X(NEXUS_ERR_RING_INVALID_SIZE)                                                                                       \
  X(NEXUS_ERR_RING_INVALID_FLAGS)                                                                                      \
  X(NEXUS_ERR_RING_FULL)                                                                                               \
  X(NEXUS_ERR_RING_EMPTY)                                                                                              \
  X(NEXUS_ERR_RING_ENQUEUE)                                                                                            \
  X(NEXUS_ERR_RING_DEQUEUE)                                                                                            \
  X(NEXUS_ERR_RING_ELEMENT_SIZE)                                                                                       \
  X(NEXUS_ERR_RING_PRODUCER_MODE)                                                                                      \
  X(NEXUS_ERR_RING_CONSUMER_MODE)                                                                                      \
  X(NEXUS_ERR_RING_CORRUPTION)                                                                                         \
                                                                                                                       \
  /* RSS */                                                                                                            \
  X(NEXUS_ERR_RSS_UNSUPPORTED)                                                                                         \
  X(NEXUS_ERR_RSS_CONFIG)                                                                                              \
  X(NEXUS_ERR_RSS_HASH_UNSUPPORTED)                                                                                    \
  X(NEXUS_ERR_RSS_HASH_CONFIG)                                                                                         \
  X(NEXUS_ERR_RSS_KEY_INVALID)                                                                                         \
  X(NEXUS_ERR_RSS_KEY_LENGTH)                                                                                          \
  X(NEXUS_ERR_RSS_RETA_SIZE)                                                                                           \
  X(NEXUS_ERR_RSS_RETA_UPDATE)                                                                                         \
  X(NEXUS_ERR_RSS_RETA_QUERY)                                                                                          \
  X(NEXUS_ERR_RSS_QUEUE_INVALID)                                                                                       \
  X(NEXUS_ERR_RSS_ALGORITHM_UNSUPPORTED)                                                                               \
                                                                                                                       \
  /* rte_flow */                                                                                                       \
  X(NEXUS_ERR_FLOW_UNSUPPORTED)                                                                                        \
  X(NEXUS_ERR_FLOW_VALIDATE)                                                                                           \
  X(NEXUS_ERR_FLOW_CREATE)                                                                                             \
  X(NEXUS_ERR_FLOW_DESTROY)                                                                                            \
  X(NEXUS_ERR_FLOW_QUERY)                                                                                              \
  X(NEXUS_ERR_FLOW_FLUSH)                                                                                              \
  X(NEXUS_ERR_FLOW_ISOLATE)                                                                                            \
  X(NEXUS_ERR_FLOW_CONFIGURE)                                                                                          \
  X(NEXUS_ERR_FLOW_INVALID_HANDLE)                                                                                     \
  X(NEXUS_ERR_FLOW_INVALID_ATTR)                                                                                       \
  X(NEXUS_ERR_FLOW_INVALID_GROUP)                                                                                      \
  X(NEXUS_ERR_FLOW_INVALID_PRIORITY)                                                                                   \
  X(NEXUS_ERR_FLOW_INVALID_PATTERN)                                                                                    \
  X(NEXUS_ERR_FLOW_INVALID_ITEM)                                                                                       \
  X(NEXUS_ERR_FLOW_INVALID_SPEC)                                                                                       \
  X(NEXUS_ERR_FLOW_INVALID_MASK)                                                                                       \
  X(NEXUS_ERR_FLOW_INVALID_LAST)                                                                                       \
  X(NEXUS_ERR_FLOW_INVALID_ACTION)                                                                                     \
  X(NEXUS_ERR_FLOW_INVALID_ACTION_CONF)                                                                                \
  X(NEXUS_ERR_FLOW_PATTERN_UNSUPPORTED)                                                                                \
  X(NEXUS_ERR_FLOW_ACTION_UNSUPPORTED)                                                                                 \
  X(NEXUS_ERR_FLOW_DIRECTION_UNSUPPORTED)                                                                              \
  X(NEXUS_ERR_FLOW_TRANSFER_UNSUPPORTED)                                                                               \
  X(NEXUS_ERR_FLOW_RULE_COLLISION)                                                                                     \
  X(NEXUS_ERR_FLOW_RULE_NOT_FOUND)                                                                                     \
  X(NEXUS_ERR_FLOW_TABLE_FULL)                                                                                         \
  X(NEXUS_ERR_FLOW_RESOURCE_EXHAUSTED)                                                                                 \
  X(NEXUS_ERR_FLOW_COUNTER_ALLOC)                                                                                      \
  X(NEXUS_ERR_FLOW_COUNTER_QUERY)                                                                                      \
  X(NEXUS_ERR_FLOW_METER_CONFIG)                                                                                       \
  X(NEXUS_ERR_FLOW_AGING)                                                                                              \
  X(NEXUS_ERR_FLOW_TUNNEL_UNSUPPORTED)                                                                                 \
  X(NEXUS_ERR_FLOW_PATTERN_TEMPLATE)                                                                                   \
  X(NEXUS_ERR_FLOW_ACTION_TEMPLATE)                                                                                    \
  X(NEXUS_ERR_FLOW_TEMPLATE_TABLE)                                                                                     \
  X(NEXUS_ERR_FLOW_INDIRECT_ACTION)                                                                                    \
  X(NEXUS_ERR_FLOW_ASYNC_CREATE)                                                                                       \
  X(NEXUS_ERR_FLOW_ASYNC_DESTROY)                                                                                      \
  X(NEXUS_ERR_FLOW_ASYNC_PUSH)                                                                                         \
  X(NEXUS_ERR_FLOW_ASYNC_PULL)                                                                                         \
                                                                                                                       \
  /* Hardware Offloads */                                                                                              \
  X(NEXUS_ERR_OFFLOAD_UNSUPPORTED)                                                                                     \
  X(NEXUS_ERR_OFFLOAD_INVALID_FLAGS)                                                                                   \
  X(NEXUS_ERR_OFFLOAD_CONFLICT)                                                                                        \
  X(NEXUS_ERR_OFFLOAD_RX_CHECKSUM)                                                                                     \
  X(NEXUS_ERR_OFFLOAD_TX_CHECKSUM)                                                                                     \
  X(NEXUS_ERR_OFFLOAD_IPV4_CHECKSUM)                                                                                   \
  X(NEXUS_ERR_OFFLOAD_TCP_CHECKSUM)                                                                                    \
  X(NEXUS_ERR_OFFLOAD_UDP_CHECKSUM)                                                                                    \
  X(NEXUS_ERR_OFFLOAD_SCTP_CHECKSUM)                                                                                   \
  X(NEXUS_ERR_OFFLOAD_TSO)                                                                                             \
  X(NEXUS_ERR_OFFLOAD_USO)                                                                                             \
  X(NEXUS_ERR_OFFLOAD_LRO)                                                                                             \
  X(NEXUS_ERR_OFFLOAD_SCATTER)                                                                                         \
  X(NEXUS_ERR_OFFLOAD_MULTI_SEGMENT)                                                                                   \
  X(NEXUS_ERR_OFFLOAD_VLAN_STRIP)                                                                                      \
  X(NEXUS_ERR_OFFLOAD_VLAN_INSERT)                                                                                     \
  X(NEXUS_ERR_OFFLOAD_QINQ)                                                                                            \
  X(NEXUS_ERR_OFFLOAD_TIMESTAMP)                                                                                       \
  X(NEXUS_ERR_OFFLOAD_SECURITY)                                                                                        \
  X(NEXUS_ERR_OFFLOAD_TUNNEL)                                                                                          \
  X(NEXUS_ERR_OFFLOAD_OUTER_CHECKSUM)                                                                                  \
  X(NEXUS_ERR_OFFLOAD_OUTER_TSO)                                                                                       \
  X(NEXUS_ERR_OFFLOAD_HEADER_SPLIT)                                                                                    \
  X(NEXUS_ERR_OFFLOAD_FAST_FREE)                                                                                       \
                                                                                                                       \
  /* Packet Validation */                                                                                              \
  X(NEXUS_ERR_PACKET_INVALID)                                                                                          \
  X(NEXUS_ERR_PACKET_TRUNCATED)                                                                                        \
  X(NEXUS_ERR_PACKET_MALFORMED)                                                                                        \
  X(NEXUS_ERR_PACKET_TOO_SMALL)                                                                                        \
  X(NEXUS_ERR_PACKET_TOO_LARGE)                                                                                        \
  X(NEXUS_ERR_PACKET_MTU_EXCEEDED)                                                                                     \
  X(NEXUS_ERR_PACKET_BAD_LENGTH)                                                                                       \
  X(NEXUS_ERR_PACKET_BAD_CHECKSUM)                                                                                     \
  X(NEXUS_ERR_PACKET_BAD_FCS)                                                                                          \
  X(NEXUS_ERR_PACKET_UNSUPPORTED_PROTOCOL)                                                                             \
  X(NEXUS_ERR_PACKET_UNSUPPORTED_ETHERTYPE)                                                                            \
  X(NEXUS_ERR_PACKET_FRAGMENTED)                                                                                       \
  X(NEXUS_ERR_PACKET_REASSEMBLY)                                                                                       \
  X(NEXUS_ERR_PACKET_REASSEMBLY_TIMEOUT)                                                                               \
  X(NEXUS_ERR_PACKET_REASSEMBLY_OVERLAP)                                                                               \
  X(NEXUS_ERR_PACKET_REASSEMBLY_LIMIT)                                                                                 \
  X(NEXUS_ERR_PACKET_SEGMENTATION)                                                                                     \
  X(NEXUS_ERR_PACKET_ENCAPSULATION)                                                                                    \
  X(NEXUS_ERR_PACKET_DECAPSULATION)                                                                                    \
  X(NEXUS_ERR_PACKET_HEADER_INVALID)                                                                                   \
  X(NEXUS_ERR_PACKET_HEADER_TOO_SHORT)                                                                                 \
  X(NEXUS_ERR_PACKET_PAYLOAD_INVALID)                                                                                  \
                                                                                                                       \
  /* Layer 2 */                                                                                                        \
  X(NEXUS_ERR_ETH_HEADER_INVALID)                                                                                      \
  X(NEXUS_ERR_ETH_TYPE_INVALID)                                                                                        \
  X(NEXUS_ERR_MAC_ADDRESS_INVALID)                                                                                     \
  X(NEXUS_ERR_VLAN_ID_INVALID)                                                                                         \
  X(NEXUS_ERR_VLAN_HEADER_INVALID)                                                                                     \
  X(NEXUS_ERR_VLAN_FILTER)                                                                                             \
  X(NEXUS_ERR_VLAN_CONFIG)                                                                                             \
  X(NEXUS_ERR_QINQ_HEADER_INVALID)                                                                                     \
  X(NEXUS_ERR_ARP_HEADER_INVALID)                                                                                      \
  X(NEXUS_ERR_ARP_OPCODE_INVALID)                                                                                      \
  X(NEXUS_ERR_ARP_RESOLUTION)                                                                                          \
  X(NEXUS_ERR_ARP_TABLE_FULL)                                                                                          \
  X(NEXUS_ERR_ARP_ENTRY_NOT_FOUND)                                                                                     \
                                                                                                                       \
  /* Layer 3 */                                                                                                        \
  X(NEXUS_ERR_IPV4_HEADER_INVALID)                                                                                     \
  X(NEXUS_ERR_IPV4_VERSION_INVALID)                                                                                    \
  X(NEXUS_ERR_IPV4_IHL_INVALID)                                                                                        \
  X(NEXUS_ERR_IPV4_LENGTH_INVALID)                                                                                     \
  X(NEXUS_ERR_IPV4_CHECKSUM)                                                                                           \
  X(NEXUS_ERR_IPV4_TTL_EXPIRED)                                                                                        \
  X(NEXUS_ERR_IPV4_OPTION_INVALID)                                                                                     \
  X(NEXUS_ERR_IPV4_FRAGMENT_INVALID)                                                                                   \
  X(NEXUS_ERR_IPV6_HEADER_INVALID)                                                                                     \
  X(NEXUS_ERR_IPV6_VERSION_INVALID)                                                                                    \
  X(NEXUS_ERR_IPV6_LENGTH_INVALID)                                                                                     \
  X(NEXUS_ERR_IPV6_HOP_LIMIT_EXPIRED)                                                                                  \
  X(NEXUS_ERR_IPV6_EXTENSION_INVALID)                                                                                  \
  X(NEXUS_ERR_IPV6_EXTENSION_UNSUPPORTED)                                                                              \
  X(NEXUS_ERR_IPV6_FRAGMENT_INVALID)                                                                                   \
  X(NEXUS_ERR_ICMP_HEADER_INVALID)                                                                                     \
  X(NEXUS_ERR_ICMP_CHECKSUM)                                                                                           \
  X(NEXUS_ERR_ICMP_TYPE_UNSUPPORTED)                                                                                   \
  X(NEXUS_ERR_ICMPV6_HEADER_INVALID)                                                                                   \
  X(NEXUS_ERR_ICMPV6_CHECKSUM)                                                                                         \
  X(NEXUS_ERR_NDP_RESOLUTION)                                                                                          \
  X(NEXUS_ERR_NEIGHBOR_NOT_FOUND)                                                                                      \
  X(NEXUS_ERR_NEIGHBOR_TABLE_FULL)                                                                                     \
                                                                                                                       \
  /* Layer 4 */                                                                                                        \
  X(NEXUS_ERR_TCP_HEADER_INVALID)                                                                                      \
  X(NEXUS_ERR_TCP_DATA_OFFSET)                                                                                         \
  X(NEXUS_ERR_TCP_CHECKSUM)                                                                                            \
  X(NEXUS_ERR_TCP_FLAGS_INVALID)                                                                                       \
  X(NEXUS_ERR_TCP_OPTION_INVALID)                                                                                      \
  X(NEXUS_ERR_TCP_SEQUENCE_INVALID)                                                                                    \
  X(NEXUS_ERR_TCP_ACK_INVALID)                                                                                         \
  X(NEXUS_ERR_TCP_WINDOW_INVALID)                                                                                      \
  X(NEXUS_ERR_TCP_STATE_INVALID)                                                                                       \
  X(NEXUS_ERR_TCP_CONNECTION_RESET)                                                                                    \
  X(NEXUS_ERR_TCP_CONNECTION_REFUSED)                                                                                  \
  X(NEXUS_ERR_TCP_CONNECTION_TIMEOUT)                                                                                  \
  X(NEXUS_ERR_TCP_RETRANSMIT_LIMIT)                                                                                    \
  X(NEXUS_ERR_UDP_HEADER_INVALID)                                                                                      \
  X(NEXUS_ERR_UDP_LENGTH_INVALID)                                                                                      \
  X(NEXUS_ERR_UDP_CHECKSUM)                                                                                            \
  X(NEXUS_ERR_SCTP_HEADER_INVALID)                                                                                     \
  X(NEXUS_ERR_SCTP_CHECKSUM)                                                                                           \
                                                                                                                       \
  /* Tunneling */                                                                                                      \
  X(NEXUS_ERR_VXLAN_HEADER_INVALID)                                                                                    \
  X(NEXUS_ERR_VXLAN_VNI_INVALID)                                                                                       \
  X(NEXUS_ERR_GENEVE_HEADER_INVALID)                                                                                   \
  X(NEXUS_ERR_GENEVE_OPTION_INVALID)                                                                                   \
  X(NEXUS_ERR_GRE_HEADER_INVALID)                                                                                      \
  X(NEXUS_ERR_GRE_VERSION_UNSUPPORTED)                                                                                 \
  X(NEXUS_ERR_GTP_HEADER_INVALID)                                                                                      \
  X(NEXUS_ERR_MPLS_LABEL_INVALID)                                                                                      \
  X(NEXUS_ERR_TUNNEL_DEPTH_EXCEEDED)                                                                                   \
  X(NEXUS_ERR_TUNNEL_TYPE_UNSUPPORTED)                                                                                 \
                                                                                                                       \
  /* Hash / Lookup Tables */                                                                                           \
  X(NEXUS_ERR_HASH_CREATE)                                                                                             \
  X(NEXUS_ERR_HASH_LOOKUP)                                                                                             \
  X(NEXUS_ERR_HASH_INSERT)                                                                                             \
  X(NEXUS_ERR_HASH_DELETE)                                                                                             \
  X(NEXUS_ERR_HASH_FULL)                                                                                               \
  X(NEXUS_ERR_HASH_KEY_INVALID)                                                                                        \
  X(NEXUS_ERR_HASH_KEY_LENGTH)                                                                                         \
  X(NEXUS_ERR_HASH_PARAMS_INVALID)                                                                                     \
  X(NEXUS_ERR_HASH_EXISTS)                                                                                             \
  X(NEXUS_ERR_LPM_CREATE)                                                                                              \
  X(NEXUS_ERR_LPM_ADD)                                                                                                 \
  X(NEXUS_ERR_LPM_DELETE)                                                                                              \
  X(NEXUS_ERR_LPM_LOOKUP)                                                                                              \
  X(NEXUS_ERR_LPM_TABLE_FULL)                                                                                          \
  X(NEXUS_ERR_LPM_PREFIX_INVALID)                                                                                      \
  X(NEXUS_ERR_FIB_CREATE)                                                                                              \
  X(NEXUS_ERR_FIB_ADD)                                                                                                 \
  X(NEXUS_ERR_FIB_DELETE)                                                                                              \
  X(NEXUS_ERR_FIB_LOOKUP)                                                                                              \
  X(NEXUS_ERR_FIB_TABLE_FULL)                                                                                          \
  X(NEXUS_ERR_RIB_CREATE)                                                                                              \
  X(NEXUS_ERR_RIB_INSERT)                                                                                              \
  X(NEXUS_ERR_RIB_LOOKUP)                                                                                              \
  X(NEXUS_ERR_ROUTE_NOT_FOUND)                                                                                         \
  X(NEXUS_ERR_ROUTE_INVALID)                                                                                           \
  X(NEXUS_ERR_NEXTHOP_INVALID)                                                                                         \
                                                                                                                       \
  /* ACL / Classification */                                                                                           \
  X(NEXUS_ERR_ACL_CREATE)                                                                                              \
  X(NEXUS_ERR_ACL_ADD_RULES)                                                                                           \
  X(NEXUS_ERR_ACL_BUILD)                                                                                               \
  X(NEXUS_ERR_ACL_CLASSIFY)                                                                                            \
  X(NEXUS_ERR_ACL_RULE_INVALID)                                                                                        \
  X(NEXUS_ERR_ACL_RULE_LIMIT)                                                                                          \
  X(NEXUS_ERR_ACL_FIELD_INVALID)                                                                                       \
  X(NEXUS_ERR_ACL_CATEGORY_INVALID)                                                                                    \
  X(NEXUS_ERR_ACL_ALGORITHM_UNSUPPORTED)                                                                               \
  X(NEXUS_ERR_ACL_NOT_BUILT)                                                                                           \
                                                                                                                       \
  /* DMA */                                                                                                            \
  X(NEXUS_ERR_DMA_DEVICE_INVALID)                                                                                      \
  X(NEXUS_ERR_DMA_UNSUPPORTED)                                                                                         \
  X(NEXUS_ERR_DMA_CONFIGURE)                                                                                           \
  X(NEXUS_ERR_DMA_VCHAN_SETUP)                                                                                         \
  X(NEXUS_ERR_DMA_VCHAN_INVALID)                                                                                       \
  X(NEXUS_ERR_DMA_START)                                                                                               \
  X(NEXUS_ERR_DMA_STOP)                                                                                                \
  X(NEXUS_ERR_DMA_ENQUEUE)                                                                                             \
  X(NEXUS_ERR_DMA_SUBMIT)                                                                                              \
  X(NEXUS_ERR_DMA_COMPLETION)                                                                                          \
  X(NEXUS_ERR_DMA_DESCRIPTOR_FULL)                                                                                     \
  X(NEXUS_ERR_DMA_ADDRESS_INVALID)                                                                                     \
  X(NEXUS_ERR_DMA_LENGTH_INVALID)                                                                                      \
  X(NEXUS_ERR_DMA_TRANSFER)                                                                                            \
  X(NEXUS_ERR_DMA_TIMEOUT)                                                                                             \
  X(NEXUS_ERR_DMA_BUS_ERROR)                                                                                           \
                                                                                                                       \
  /* Cryptodev / Security */                                                                                           \
  X(NEXUS_ERR_CRYPTO_DEVICE_INVALID)                                                                                   \
  X(NEXUS_ERR_CRYPTO_CONFIGURE)                                                                                        \
  X(NEXUS_ERR_CRYPTO_QUEUE_SETUP)                                                                                      \
  X(NEXUS_ERR_CRYPTO_START)                                                                                            \
  X(NEXUS_ERR_CRYPTO_STOP)                                                                                             \
  X(NEXUS_ERR_CRYPTO_SESSION_CREATE)                                                                                   \
  X(NEXUS_ERR_CRYPTO_SESSION_INVALID)                                                                                  \
  X(NEXUS_ERR_CRYPTO_OP_ALLOC)                                                                                         \
  X(NEXUS_ERR_CRYPTO_ENQUEUE)                                                                                          \
  X(NEXUS_ERR_CRYPTO_DEQUEUE)                                                                                          \
  X(NEXUS_ERR_CRYPTO_ALGORITHM_UNSUPPORTED)                                                                            \
  X(NEXUS_ERR_CRYPTO_KEY_INVALID)                                                                                      \
  X(NEXUS_ERR_CRYPTO_KEY_LENGTH)                                                                                       \
  X(NEXUS_ERR_CRYPTO_IV_INVALID)                                                                                       \
  X(NEXUS_ERR_CRYPTO_AUTH_FAILED)                                                                                      \
  X(NEXUS_ERR_CRYPTO_ENCRYPT)                                                                                          \
  X(NEXUS_ERR_CRYPTO_DECRYPT)                                                                                          \
  X(NEXUS_ERR_SECURITY_SESSION_CREATE)                                                                                 \
  X(NEXUS_ERR_SECURITY_SESSION_UPDATE)                                                                                 \
  X(NEXUS_ERR_SECURITY_SESSION_DESTROY)                                                                                \
  X(NEXUS_ERR_SECURITY_PROTOCOL_UNSUPPORTED)                                                                           \
  X(NEXUS_ERR_IPSEC_SA_INVALID)                                                                                        \
  X(NEXUS_ERR_IPSEC_SA_EXPIRED)                                                                                        \
  X(NEXUS_ERR_IPSEC_REPLAY_DETECTED)                                                                                   \
                                                                                                                       \
  /* Eventdev */                                                                                                       \
  X(NEXUS_ERR_EVENT_DEVICE_INVALID)                                                                                    \
  X(NEXUS_ERR_EVENT_CONFIGURE)                                                                                         \
  X(NEXUS_ERR_EVENT_QUEUE_SETUP)                                                                                       \
  X(NEXUS_ERR_EVENT_PORT_SETUP)                                                                                        \
  X(NEXUS_ERR_EVENT_PORT_LINK)                                                                                         \
  X(NEXUS_ERR_EVENT_PORT_UNLINK)                                                                                       \
  X(NEXUS_ERR_EVENT_START)                                                                                             \
  X(NEXUS_ERR_EVENT_STOP)                                                                                              \
  X(NEXUS_ERR_EVENT_ENQUEUE)                                                                                           \
  X(NEXUS_ERR_EVENT_DEQUEUE)                                                                                           \
  X(NEXUS_ERR_EVENT_QUEUE_FULL)                                                                                        \
  X(NEXUS_ERR_EVENT_ADAPTER_CREATE)                                                                                    \
  X(NEXUS_ERR_EVENT_ADAPTER_CONFIG)                                                                                    \
  X(NEXUS_ERR_EVENT_SCHED_TYPE_INVALID)                                                                                \
  X(NEXUS_ERR_EVENT_VECTOR_ALLOC)                                                                                      \
                                                                                                                       \
  /* Timer / Timestamp */                                                                                              \
  X(NEXUS_ERR_TIMER_INIT)                                                                                              \
  X(NEXUS_ERR_TIMER_CREATE)                                                                                            \
  X(NEXUS_ERR_TIMER_RESET)                                                                                             \
  X(NEXUS_ERR_TIMER_STOP)                                                                                              \
  X(NEXUS_ERR_TIMER_BUSY)                                                                                              \
  X(NEXUS_ERR_TIMER_INVALID)                                                                                           \
  X(NEXUS_ERR_TIMER_EXPIRED)                                                                                           \
  X(NEXUS_ERR_TSC_UNAVAILABLE)                                                                                         \
  X(NEXUS_ERR_TSC_FREQUENCY_INVALID)                                                                                   \
  X(NEXUS_ERR_CLOCK_READ)                                                                                              \
  X(NEXUS_ERR_CLOCK_ADJUST)                                                                                            \
  X(NEXUS_ERR_TIMESTAMP_UNSUPPORTED)                                                                                   \
  X(NEXUS_ERR_TIMESTAMP_READ)                                                                                          \
  X(NEXUS_ERR_PTP_ENABLE)                                                                                              \
  X(NEXUS_ERR_PTP_DISABLE)                                                                                             \
                                                                                                                       \
  /* Synchronization / Concurrency */                                                                                  \
  X(NEXUS_ERR_THREAD_CREATE)                                                                                           \
  X(NEXUS_ERR_THREAD_JOIN)                                                                                             \
  X(NEXUS_ERR_THREAD_REGISTER)                                                                                         \
  X(NEXUS_ERR_THREAD_AFFINITY)                                                                                         \
  X(NEXUS_ERR_THREAD_PRIORITY)                                                                                         \
  X(NEXUS_ERR_LOCK_ACQUIRE)                                                                                            \
  X(NEXUS_ERR_LOCK_RELEASE)                                                                                            \
  X(NEXUS_ERR_LOCK_TIMEOUT)                                                                                            \
  X(NEXUS_ERR_DEADLOCK)                                                                                                \
  X(NEXUS_ERR_RCU_INIT)                                                                                                \
  X(NEXUS_ERR_RCU_REGISTER)                                                                                            \
  X(NEXUS_ERR_RCU_UNREGISTER)                                                                                          \
  X(NEXUS_ERR_RCU_GRACE_PERIOD_TIMEOUT)                                                                                \
  X(NEXUS_ERR_RCU_DEFER_QUEUE_FULL)                                                                                    \
  X(NEXUS_ERR_WORKER_INIT)                                                                                             \
  X(NEXUS_ERR_WORKER_LAUNCH)                                                                                           \
  X(NEXUS_ERR_WORKER_STOP)                                                                                             \
  X(NEXUS_ERR_WORKER_NOT_READY)                                                                                        \
  X(NEXUS_ERR_WORKER_QUEUE_FULL)                                                                                       \
                                                                                                                       \
  /* Interrupts */                                                                                                     \
  X(NEXUS_ERR_INTR_UNSUPPORTED)                                                                                        \
  X(NEXUS_ERR_INTR_REGISTER)                                                                                           \
  X(NEXUS_ERR_INTR_UNREGISTER)                                                                                         \
  X(NEXUS_ERR_INTR_ENABLE)                                                                                             \
  X(NEXUS_ERR_INTR_DISABLE)                                                                                            \
  X(NEXUS_ERR_INTR_HANDLE_INVALID)                                                                                     \
  X(NEXUS_ERR_INTR_VECTOR_ALLOC)                                                                                       \
  X(NEXUS_ERR_INTR_VECTOR_INVALID)                                                                                     \
  X(NEXUS_ERR_INTR_EVENTFD)                                                                                            \
  X(NEXUS_ERR_INTR_EPOLL)                                                                                              \
                                                                                                                       \
  /* IPC / Multiprocess */                                                                                             \
  X(NEXUS_ERR_IPC_INIT)                                                                                                \
  X(NEXUS_ERR_IPC_SEND)                                                                                                \
  X(NEXUS_ERR_IPC_RECEIVE)                                                                                             \
  X(NEXUS_ERR_IPC_REQUEST)                                                                                             \
  X(NEXUS_ERR_IPC_REPLY)                                                                                               \
  X(NEXUS_ERR_IPC_TIMEOUT)                                                                                             \
  X(NEXUS_ERR_IPC_ACTION_REGISTER)                                                                                     \
  X(NEXUS_ERR_IPC_ACTION_NOT_FOUND)                                                                                    \
  X(NEXUS_ERR_IPC_MESSAGE_INVALID)                                                                                     \
  X(NEXUS_ERR_IPC_MESSAGE_TOO_LARGE)                                                                                   \
  X(NEXUS_ERR_IPC_PEER_NOT_FOUND)                                                                                      \
  X(NEXUS_ERR_IPC_PEER_DISCONNECTED)                                                                                   \
                                                                                                                       \
  /* QoS / Traffic Management */                                                                                       \
  X(NEXUS_ERR_TM_UNSUPPORTED)                                                                                          \
  X(NEXUS_ERR_TM_NODE_ADD)                                                                                             \
  X(NEXUS_ERR_TM_NODE_DELETE)                                                                                          \
  X(NEXUS_ERR_TM_NODE_INVALID)                                                                                         \
  X(NEXUS_ERR_TM_HIERARCHY_INVALID)                                                                                    \
  X(NEXUS_ERR_TM_HIERARCHY_COMMIT)                                                                                     \
  X(NEXUS_ERR_TM_SHAPER_PROFILE)                                                                                       \
  X(NEXUS_ERR_TM_WRED_PROFILE)                                                                                         \
  X(NEXUS_ERR_METER_UNSUPPORTED)                                                                                       \
  X(NEXUS_ERR_METER_CREATE)                                                                                            \
  X(NEXUS_ERR_METER_PROFILE_INVALID)                                                                                   \
  X(NEXUS_ERR_METER_POLICY_INVALID)                                                                                    \
  X(NEXUS_ERR_SCHED_CONFIG)                                                                                            \
  X(NEXUS_ERR_SCHED_ENQUEUE)                                                                                           \
  X(NEXUS_ERR_SCHED_DEQUEUE)                                                                                           \
  X(NEXUS_ERR_RATE_LIMIT_EXCEEDED)                                                                                     \
  X(NEXUS_ERR_POLICER_CONFIG)                                                                                          \
                                                                                                                       \
  /* Bonding */                                                                                                        \
  X(NEXUS_ERR_BOND_CREATE)                                                                                             \
  X(NEXUS_ERR_BOND_MODE_INVALID)                                                                                       \
  X(NEXUS_ERR_BOND_MEMBER_ADD)                                                                                         \
  X(NEXUS_ERR_BOND_MEMBER_REMOVE)                                                                                      \
  X(NEXUS_ERR_BOND_MEMBER_INVALID)                                                                                     \
  X(NEXUS_ERR_BOND_NO_ACTIVE_MEMBERS)                                                                                  \
  X(NEXUS_ERR_BOND_PRIMARY_SET)                                                                                        \
  X(NEXUS_ERR_BOND_POLICY_INVALID)                                                                                     \
                                                                                                                       \
  /* Vhost / Virtio */                                                                                                 \
  X(NEXUS_ERR_VHOST_REGISTER)                                                                                          \
  X(NEXUS_ERR_VHOST_UNREGISTER)                                                                                        \
  X(NEXUS_ERR_VHOST_START)                                                                                             \
  X(NEXUS_ERR_VHOST_DEVICE_INVALID)                                                                                    \
  X(NEXUS_ERR_VHOST_VRING_INVALID)                                                                                     \
  X(NEXUS_ERR_VHOST_FEATURE_NEGOTIATION)                                                                               \
  X(NEXUS_ERR_VHOST_MEMORY_TABLE)                                                                                      \
  X(NEXUS_ERR_VHOST_CONNECTION)                                                                                        \
  X(NEXUS_ERR_VIRTIO_FEATURE_UNSUPPORTED)                                                                              \
  X(NEXUS_ERR_VIRTIO_QUEUE_SETUP)                                                                                      \
                                                                                                                       \
  /* Telemetry / Diagnostics */                                                                                        \
  X(NEXUS_ERR_TELEMETRY_INIT)                                                                                          \
  X(NEXUS_ERR_TELEMETRY_REGISTER)                                                                                      \
  X(NEXUS_ERR_TELEMETRY_COMMAND_INVALID)                                                                               \
  X(NEXUS_ERR_STATS_UNAVAILABLE)                                                                                       \
  X(NEXUS_ERR_STATS_RESET)                                                                                             \
  X(NEXUS_ERR_LOG_REGISTER)                                                                                            \
  X(NEXUS_ERR_TRACE_REGISTER)                                                                                          \
  X(NEXUS_ERR_TRACE_BUFFER_FULL)                                                                                       \
  X(NEXUS_ERR_PCAP_OPEN)                                                                                               \
  X(NEXUS_ERR_PCAP_READ)                                                                                               \
  X(NEXUS_ERR_PCAP_WRITE)                                                                                              \
  X(NEXUS_ERR_PCAP_INVALID_FORMAT)                                                                                     \
                                                                                                                       \
  /* Graph / Pipeline */                                                                                               \
  X(NEXUS_ERR_GRAPH_CREATE)                                                                                            \
  X(NEXUS_ERR_GRAPH_LOOKUP)                                                                                            \
  X(NEXUS_ERR_GRAPH_DESTROY)                                                                                           \
  X(NEXUS_ERR_GRAPH_NODE_INVALID)                                                                                      \
  X(NEXUS_ERR_GRAPH_NODE_REGISTER)                                                                                     \
  X(NEXUS_ERR_GRAPH_NODE_CLONE)                                                                                        \
  X(NEXUS_ERR_GRAPH_EDGE_INVALID)                                                                                      \
  X(NEXUS_ERR_GRAPH_EDGE_UPDATE)                                                                                       \
  X(NEXUS_ERR_GRAPH_CYCLE_DETECTED)                                                                                    \
  X(NEXUS_ERR_PIPELINE_CREATE)                                                                                         \
  X(NEXUS_ERR_PIPELINE_CONFIGURE)                                                                                      \
  X(NEXUS_ERR_PIPELINE_BUILD)                                                                                          \
  X(NEXUS_ERR_PIPELINE_TABLE_INVALID)                                                                                  \
  X(NEXUS_ERR_PIPELINE_ACTION_INVALID)                                                                                 \
                                                                                                                       \
  /* Configuration / Lifecycle */                                                                                      \
  X(NEXUS_ERR_CONFIG_PARSE)                                                                                            \
  X(NEXUS_ERR_CONFIG_VERSION)                                                                                          \
  X(NEXUS_ERR_CONFIG_MISSING_FIELD)                                                                                    \
  X(NEXUS_ERR_CONFIG_DUPLICATE_FIELD)                                                                                  \
  X(NEXUS_ERR_CONFIG_UNKNOWN_FIELD)                                                                                    \
  X(NEXUS_ERR_CONFIG_CONFLICT)                                                                                         \
  X(NEXUS_ERR_CONFIG_IO)                                                                                               \
  X(NEXUS_ERR_INITIALIZATION)                                                                                          \
  X(NEXUS_ERR_SHUTDOWN)                                                                                                \
  X(NEXUS_ERR_SHUTDOWN_TIMEOUT)                                                                                        \
  X(NEXUS_ERR_CLEANUP)                                                                                                 \
  X(NEXUS_ERR_INVARIANT_VIOLATION)                                                                                     \
  X(NEXUS_ERR_EAL_SECONDARY_OPERATION)                                                                                 \
  X(NEXUS_ERR_EAL_NO_CONFIG)

typedef enum
{
#define X(name) name,
  NEXUS_RESULT_LIST(X)
#undef X
  NEXUS_RESULT_COUNT
} nexus_result;

static inline const char* nexus_result_str(nexus_result r)
{
  switch(r)
  {
#define X(name)                                                                                                        \
  case name:                                                                                                           \
    return #name;
    NEXUS_RESULT_LIST(X)
#undef X

    default:
      return "NEXUS_UNKNOWN";
  }
}

#undef NEXUS_RESULT_LIST

static __always_inline int nexus_result_is_ok(nexus_result r)
{
  return r == NEXUS_OK;
}

#include <errno.h>
#include <rte_errno.h>

static inline nexus_result nexus_result_from_rte_errno(int err)
{
  switch(err)
  {
#define MAP(native, nexus)                                                                                             \
  case native:                                                                                                         \
    return nexus;

    /* General */
    MAP(0, NEXUS_OK)
    MAP(EINVAL, NEXUS_INVALID_ARGUMENT)
    MAP(EFAULT, NEXUS_ERR_MEMORY_REGION_INVALID)
    MAP(ERANGE, NEXUS_OUT_OF_RANGE)
    MAP(EOVERFLOW, NEXUS_OVERFLOW)
    MAP(ENOSYS, NEXUS_NOT_IMPLEMENTED)
    MAP(ENOTSUP, NEXUS_UNSUPPORTED_OPERATION)
    MAP(EBADF, NEXUS_INVALID_HANDLE)
    MAP(EEXIST, NEXUS_ALREADY_EXISTS)
    MAP(ENOENT, NEXUS_NOT_FOUND)

    /* Permissions */
    MAP(EPERM, NEXUS_PERMISSION_DENIED)
    MAP(EACCES, NEXUS_PERMISSION_DENIED)

    /* Resources */
    MAP(ENOMEM, NEXUS_MEMORY_ERROR)
    MAP(ENOBUFS, NEXUS_RESOURCE_EXHAUSTED)
    MAP(ENOSPC, NEXUS_RESOURCE_EXHAUSTED)
    MAP(EMFILE, NEXUS_RESOURCE_EXHAUSTED)
    MAP(ENFILE, NEXUS_RESOURCE_EXHAUSTED)
    MAP(EBUSY, NEXUS_RESOURCE_BUSY)

    /* Execution */
    MAP(EAGAIN, NEXUS_TRY_AGAIN)
    MAP(EINTR, NEXUS_OPERATION_INTERRUPTED)
    MAP(ECANCELED, NEXUS_OPERATION_ABORTED)
    MAP(ETIMEDOUT, NEXUS_TIMEOUT)
    MAP(EDEADLK, NEXUS_ERR_DEADLOCK)

    /* Device */
    MAP(ENODEV, NEXUS_ERR_DEVICE_NOT_FOUND)
    MAP(ENXIO, NEXUS_ERR_DEVICE_NOT_READY)
    MAP(EIO, NEXUS_ERR_DEVICE_IO)

    /* Networking */
    MAP(ENETDOWN, NEXUS_ERR_PORT_LINK_DOWN)
    MAP(ENETUNREACH, NEXUS_ERR_ROUTE_NOT_FOUND)
    MAP(EHOSTUNREACH, NEXUS_ERR_NEIGHBOR_NOT_FOUND)
    MAP(EMSGSIZE, NEXUS_ERR_PACKET_TOO_LARGE)
    MAP(EPROTO, NEXUS_ERR_PACKET_MALFORMED)

    /* DPDK-specific */
    MAP(E_RTE_SECONDARY, NEXUS_ERR_EAL_SECONDARY_OPERATION)
    MAP(E_RTE_NO_CONFIG, NEXUS_ERR_EAL_NO_CONFIG)

#if EWOULDBLOCK != EAGAIN
    MAP(EWOULDBLOCK, NEXUS_WOULD_BLOCK)
#endif

#if EOPNOTSUPP != ENOTSUP
    MAP(EOPNOTSUPP, NEXUS_UNSUPPORTED_OPERATION)
#endif

#undef MAP

    default:
      return NEXUS_UNKNOWN_ERROR;
  }
}

/* For an API that sets rte_errno on failure. */
sz_no_discard static __always_inline nexus_result nexus_from_rte_errno(void)
{
  return nexus_result_from_rte_errno(rte_errno);
}

/* For an API returning zero or negative errno. */
static __always_inline nexus_result nexus_from_rte_ret(int ret)
{
  if(ret == 0)
    return NEXUS_OK;

  if(ret > 0)
    return NEXUS_UNKNOWN_ERROR;

  if(ret == INT_MIN)
    return NEXUS_UNKNOWN_ERROR;

  return nexus_result_from_rte_errno(-ret);
}

#endif /* NEXUS_RESULT_H */
