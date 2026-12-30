#pragma once

/* (todo): rewrite this */

#include "sz/sz_types.h"
#include <assert.h>
#include <external/volk.h>
#include <stdint.h>
#include <stdio.h>
#include <vulkan/vulkan_core.h>

#define VK_CHECK(x)                                                                                \
  do                                                                                               \
  {                                                                                                \
    VkResult err_ = (x);                                                                           \
    if(err_ != VK_SUCCESS)                                                                         \
    {                                                                                              \
      LOG_FATAL("vulkan error %d", err_);                                                          \
    }                                                                                              \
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
  VkDevice                                        device;
  VkPhysicalDeviceProperties2                     props2;
  VkPhysicalDeviceExternalMemoryHostPropertiesEXT host_props;
  VkPhysicalDeviceMemoryProperties                mem_props;

  struct lumen_video_profile
  {
    VkVideoProfileInfoKHR            profile;
    VkVideoDecodeH264ProfileInfoKHR  h264_profile;
    VkVideoCapabilitiesKHR           capabilities;
    VkVideoDecodeCapabilitiesKHR     decode_caps;
    VkVideoDecodeH264CapabilitiesKHR h264_caps;
  } lumen_video_profile;

  VkQueue           graphics_queue;
  VkQueue           decode_queue;
  VkVideoSessionKHR video_session;
  bool              shared;
  u32               memory_bound_size;
  VkDeviceMemory    memory_bound[VK_MAX_BOUND_MEMORY];
} lumen_context;


sz_no_discard struct lumen_context* lumen_init();

static inline void foo(struct lumen_context* ctx, void* host_ptr, usize size)
{
  VkDeviceSize mask = ctx->host_props.minImportedHostPointerAlignment - 1;
  assert((size & mask) == 0);
  assert(((uintptr_t)host_ptr & mask) == 0);

  VkResult result;

  VkBufferCreateInfo buffer_create_info = {
      .sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .size        = size,
      .usage       = VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR,
  };

  VkBuffer buffer;
  result = vkCreateBuffer(ctx->device, &buffer_create_info, nullptr, &buffer);
  if(result != VK_SUCCESS)
    return;

  VkPhysicalDeviceMemoryProperties mem_props = ctx->mem_props;

  usize index = 0;
  constexpr VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

  for(usize i = 0; i < mem_props.memoryTypeCount; ++i)
  {
    VkMemoryPropertyFlags prop_flags = mem_props.memoryTypes[i].propertyFlags;
    if((prop_flags & wanted) == wanted)
    {
      index = i;
      break;
    }
  }

  fprintf(stderr, "wanted index = %zu\n", index);

  VkImportMemoryHostPointerInfoEXT host_ptr_info = {
      .sType        = VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,
      .pHostPointer = host_ptr,
      .handleType   = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT,
      .pNext        = nullptr,
  };

  VkMemoryAllocateInfo mem_alloc_info = {
      .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize  = size,
      .memoryTypeIndex = index,
      .pNext           = &host_ptr_info,
  };

  VkDeviceMemory memory;
  result = vkAllocateMemory(ctx->device, &mem_alloc_info, nullptr, &memory);

  if(result != VK_SUCCESS)
    return;

  printf("memory created %p\n", memory);

  result = vkBindBufferMemory(ctx->device, buffer, memory, 0);
  if(result != VK_SUCCESS)
    return;

  printf("bind buffer memory\n");
}

void lumen_destroy(lumen_context* context);
