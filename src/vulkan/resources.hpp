#pragma once

#include "vulkan/gpu_allocator.hpp"

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>

namespace orbital {

   class VulkanDevice;
   class CommandContext;

   class Buffer
   {
  public:
      Buffer() = default;
      ~Buffer();

      Buffer(const Buffer &) = delete;

      Buffer &operator=(const Buffer &) = delete;

      Buffer(Buffer &&other) noexcept;

      Buffer &operator=(Buffer &&other) noexcept;

      void create(VulkanDevice &device, VkDeviceSize size, VkBufferUsageFlags usage,
         VkMemoryPropertyFlags memoryProperties);

      void destroy();
      void *map();
      void unmap();

      void write(const void *data, std::size_t size, VkDeviceSize offset = 0);

      void copyFrom(CommandContext &commandContext, Buffer &source, VkDeviceSize size,
         VkDeviceSize sourceOffset = 0, VkDeviceSize destinationOffset = 0);

      VkBuffer handle() const;
      VkDeviceSize size() const;
      VkBufferUsageFlags usage() const;
      VkMemoryPropertyFlags memoryProperties() const;

      bool isCreated() const;

  private:
      VkDevice device_ = VK_NULL_HANDLE;

      VkBuffer buffer_ = VK_NULL_HANDLE;
      VmaAllocator allocator_ = VK_NULL_HANDLE;
      VmaAllocation allocation_ = VK_NULL_HANDLE;

      VkDeviceSize allocationSize_ = 0;
      VkDeviceSize size_ = 0;
      VkBufferUsageFlags usage_ = 0;
      VkMemoryPropertyFlags memoryProperties_ = 0;

      void *mapped_ = nullptr;
   };

   class Image
   {
  public:
      Image() = default;
      ~Image();

      Image(const Image &) = delete;

      Image &operator=(const Image &) = delete;

      Image(Image &&other) noexcept;

      Image &operator=(Image &&other) noexcept;

      void create(VulkanDevice &device, VkExtent2D extent, VkFormat format, VkImageUsageFlags usage,
         VkImageAspectFlags aspectMask);

      void destroy();

      VkImage handle() const;
      VkImageView view() const;
      VkFormat format() const;
      VkExtent2D extent() const;

      bool isCreated() const;

  private:
      VkDevice device_ = VK_NULL_HANDLE;
      VkImage image_ = VK_NULL_HANDLE;

      VmaAllocator allocator_ = VK_NULL_HANDLE;
      VmaAllocation allocation_ = VK_NULL_HANDLE;

      VkImageView view_ = VK_NULL_HANDLE;
      VkFormat format_ = VK_FORMAT_UNDEFINED;

      VkExtent2D extent_{};
   };

} // namespace orbital
