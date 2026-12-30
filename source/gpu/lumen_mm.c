#include "lumen_mm.h"
#include "gpu/lumen.h"
#include <assert.h>
#include <vulkan/vulkan_core.h>

#ifdef DEBUG_BUILD
#include <stdio.h>
#endif

sz_no_discard u32 lumen_mm_find_memory_type(struct lumen_context* ctx,
    u32                                                           compatible_types,
    VkMemoryPropertyFlags                                         required,
    VkMemoryPropertyFlags                                         preferred)
{
  VkPhysicalDeviceMemoryProperties mprops = ctx->mem_props;

  VkMemoryPropertyFlags wanted = required | preferred;

  for(u32 i = 0; i < mprops.memoryTypeCount; ++i)
  {
    VkMemoryPropertyFlags flags = mprops.memoryTypes[i].propertyFlags;
    if((compatible_types & (1U << i)) && (flags & wanted) == wanted)
      return i;
  }

  for(u32 i = 0; i < mprops.memoryTypeCount; ++i)
  {
    VkMemoryPropertyFlags flags = mprops.memoryTypes[i].propertyFlags;
    if((compatible_types & (1U << i)) && (flags & required) == required)
      return i;
  }

  return UINT32_MAX;
}

sz_no_discard bool lumen_mm_buffer_import_host(struct lumen_context* ctx,
    struct lumen_buffer*                                             buffer,
    const VkBufferCreateInfo*                                        info,
    void*                                                            host_ptr,
    VkDeviceSize                                                     host_capacity)
{
  /* spec guarantess but just in case if anything goes wrong */
  assert(ctx->host_props.minImportedHostPointerAlignment != 0
         && (ctx->host_props.minImportedHostPointerAlignment & (ctx->host_props.minImportedHostPointerAlignment - 1))
                == 0);

  const VkDeviceSize mask = ctx->host_props.minImportedHostPointerAlignment - 1;
  if(((uintptr_t)host_ptr & mask) != 0 || (host_capacity & mask) != 0)
  {
#ifdef DEBUG_BUILD
    fprintf(stderr, "Alignment mismatch minimum required alignment for host pointer is %lu\n", mask + 1);
#endif
    return false;
  }

  VkResult       result = {};
  const VkDevice device = ctx->device;

  VkExternalMemoryBufferCreateInfo external_memory_buffer_create_info = {
      .sType       = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,
      .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT,
      .pNext       = nullptr,
  };

  VkBufferCreateInfo buffer_info           = *info;
  external_memory_buffer_create_info.pNext = info->pNext;
  buffer_info.pNext                        = &external_memory_buffer_create_info;

  if(!lumen_mm_buffer_create(ctx, buffer, &buffer_info))
    return false;

  VkMemoryRequirements buffer_requirements;
  vkGetBufferMemoryRequirements(device, buffer->handle, &buffer_requirements);

  if(buffer_requirements.size > host_capacity)
  {
#ifdef DEBUG_BUILD
    fprintf(stderr, "size mismatch buffer_requirements.size %lu > host_capacity %lu, \n",
        buffer_requirements.size, host_capacity);
#endif

    goto destroy_buffer;
  }

  VkMemoryHostPointerPropertiesEXT host_pointer_properties = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT,
  };

  result = vkGetMemoryHostPointerPropertiesEXT(device,
      VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT, host_ptr, &host_pointer_properties);

  if(result != VK_SUCCESS)
    goto destroy_buffer;

  const u32 compatible_types = buffer_requirements.memoryTypeBits & host_pointer_properties.memoryTypeBits;
  VkMemoryPropertyFlags required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

  const u32 memory_type = lumen_mm_find_memory_type(
      ctx, compatible_types, required, (required | VK_MEMORY_PROPERTY_HOST_CACHED_BIT));

  if(memory_type == UINT32_MAX)
  {
#ifdef DEBUG_BUILD
    fprintf(stderr, "no compatiable memory type found\n");
#endif
    goto destroy_buffer;
  }

  VkImportMemoryHostPointerInfoEXT host_memory_pointer_info = {
      .sType        = VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,
      .handleType   = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT,
      .pHostPointer = host_ptr,
      .pNext        = nullptr,
  };

  VkMemoryAllocateInfo mem_alloc_info = {
      .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize  = host_capacity,
      .memoryTypeIndex = memory_type,
      .pNext           = &host_memory_pointer_info,
  };

  result = vkAllocateMemory(device, &mem_alloc_info, nullptr, &buffer->memory);
  if(result != VK_SUCCESS)
  {
#ifdef DEBUG_BUILD
    fprintf(stderr, "memory allocation failed code %d\n", result);
#endif

    goto destroy_buffer;
  }

  result = vkBindBufferMemory(device, buffer->handle, buffer->memory, 0);
  if(result != VK_SUCCESS)
  {
#ifdef DEBUG_BUILD
    fprintf(stderr, "failed to bind memory code %d\n", result);
#endif

    goto free_memory;
  }

  return true;

free_memory:
  vkFreeMemory(device, buffer->memory, nullptr);

destroy_buffer:
  vkDestroyBuffer(device, buffer->handle, nullptr);
  *buffer = (struct lumen_buffer){0};
  return false;
}

sz_no_discard bool lumen_video_bitstream_create(struct lumen_context* ctx,
    struct lumen_buffer*                                              buffer,
    const struct sz_arena*                                            arena)
{
  VkVideoProfileListInfoKHR profile_list = {
      .sType        = VK_STRUCTURE_TYPE_VIDEO_PROFILE_LIST_INFO_KHR,
      .profileCount = 1,
      .pProfiles    = &ctx->lumen_video_profile.profile,
  };

  VkBufferCreateInfo buffer_create_info = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      /* (fixme): investigate vkGetDeviceBufferMemoryRequirements */
      .size        = (VkDeviceSize)arena->capacity - 256,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .usage       = VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR,
      .pNext       = &profile_list,
  };

  if(!lumen_mm_buffer_import_host(ctx, buffer, &buffer_create_info, arena->base, (VkDeviceSize)arena->capacity))
    return false;

  return true;
}

void lumen_mm_buffer_destroy(const struct lumen_context* ctx, struct lumen_buffer* buffer)
{
  if(buffer->handle != VK_NULL_HANDLE)
    vkDestroyBuffer(ctx->device, buffer->handle, nullptr);
  if(buffer->memory != VK_NULL_HANDLE)
    vkFreeMemory(ctx->device, buffer->memory, nullptr);
}
