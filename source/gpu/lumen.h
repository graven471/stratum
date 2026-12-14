#pragma once

/* (todo): rewrite this */

#include "sz/sz_types.h"
#include <lib/volk.h>
#include <vulkan/vulkan_core.h>

#define VK_CHECK(x)                                                                                                    \
  do                                                                                                                   \
  {                                                                                                                    \
    VkResult err_ = (x);                                                                                               \
    if(err_ != VK_SUCCESS)                                                                                             \
    {                                                                                                                  \
      LOG_FATAL("vulkan error %d", err_);                                                                              \
    }                                                                                                                  \
  } while(0)

constexpr usize MAX_BOUND_MEMORY    = 40;
constexpr usize VK_MAX_BOUND_MEMORY = 64;

typedef struct lumen_context
{
  VkInstance       instance;
  VkPhysicalDevice gpu;
#ifdef DEBUG_BUILD
  VkDebugUtilsMessengerEXT dbg_messenger;
#endif
  VkDevice          device;
  VkQueue           graphics_queue;
  VkQueue           decode_queue;
  VkVideoSessionKHR video_session;
  bool              shared;
  u32               memory_bound_size;
  VkDeviceMemory    memory_bound[VK_MAX_BOUND_MEMORY];
} lumen_context;

sz_no_discard struct lumen_context* lumen_init();
void                                lumen_destroy(struct lumen_context* context);
