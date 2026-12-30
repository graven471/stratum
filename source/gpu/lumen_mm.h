#pragma once

#include "lumen.h"
#include "sz/arena.h"
#include <stdint.h>
#include <external/volk.h>
#include <vulkan/vulkan_core.h>

typedef struct lumen_buffer
{
  VkBuffer       handle;
  VkDeviceMemory memory;
  VkDeviceSize   size;
} lumen_buffer;

sz_no_discard u32 lumen_mm_find_memory_type(struct lumen_context* ctx,
    u32                                                           compaitable_types,
    VkMemoryPropertyFlags                                         required,
    VkMemoryPropertyFlags                                         preferred);

/* (todo): add vma */
sz_no_discard bool static inline lumen_mm_buffer_create(struct lumen_context* ctx,
    struct lumen_buffer*                                                      buffer,
    const VkBufferCreateInfo*                                                 info)
{
  if(vkCreateBuffer(ctx->device, info, nullptr, &buffer->handle) != VK_SUCCESS)
    return false;

  return true;
}

sz_no_discard bool lumen_mm_buffer_import_host(struct lumen_context* ctx,
    struct lumen_buffer*                                             buffer,
    const VkBufferCreateInfo*                                        info,
    void*                                                            host_ptr,
    VkDeviceSize                                                     host_capacity);

sz_no_discard bool lumen_video_bitstream_create(struct lumen_context* ctx,
    struct lumen_buffer*                                              buffer,
    const struct sz_arena*                                            arena);

void lumen_mm_buffer_destroy(const struct lumen_context* ctx, struct lumen_buffer* buffer);
