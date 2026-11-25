#include "vulkan/resources.hpp"

#include "vulkan/device.hpp"
#include "vulkan/command.hpp"

#include <cstring>
#include <stdexcept>

namespace orbital {

   Buffer::~Buffer()
   {
      destroy();
   }

   Buffer::Buffer(Buffer &&other) noexcept
       : device_(other.device_), allocator_(other.allocator_), buffer_(other.buffer_),
         allocation_(other.allocation_), size_(other.size_), allocationSize_(other.allocationSize_),
         usage_(other.usage_), memoryProperties_(other.memoryProperties_), mapped_(other.mapped_)
   {
      other.device_ = VK_NULL_HANDLE;
      other.allocator_ = VK_NULL_HANDLE;
      other.buffer_ = VK_NULL_HANDLE;
      other.allocation_ = VK_NULL_HANDLE;
      other.size_ = 0;
      other.allocationSize_ = 0;
      other.usage_ = 0;
      other.memoryProperties_ = 0;
      other.mapped_ = nullptr;
   }

   Buffer &Buffer::operator=(Buffer &&other) noexcept
   {
      if (this == &other)
      {
         return *this;
      }

      destroy();

      device_ = other.device_;
      allocator_ = other.allocator_;
      buffer_ = other.buffer_;
      allocation_ = other.allocation_;
      size_ = other.size_;
      allocationSize_ = other.allocationSize_;
      usage_ = other.usage_;
      memoryProperties_ = other.memoryProperties_;
      mapped_ = other.mapped_;

      other.device_ = VK_NULL_HANDLE;
      other.allocator_ = VK_NULL_HANDLE;
      other.buffer_ = VK_NULL_HANDLE;
      other.allocation_ = VK_NULL_HANDLE;
      other.size_ = 0;
      other.allocationSize_ = 0;
      other.usage_ = 0;
      other.memoryProperties_ = 0;
      other.mapped_ = nullptr;

      return *this;
   }

   void Buffer::create(VulkanDevice &device, VkDeviceSize size, VkBufferUsageFlags usage,
      VkMemoryPropertyFlags memoryProperties)
   {
      if (buffer_ != VK_NULL_HANDLE)
      {
         return;
      }

      if (size == 0)
      {
         throw std::runtime_error("Cannot create zero-sized Vulkan buffer");
      }

      const VkDevice logicalDevice = device.logicalDevice();
      const VmaAllocator allocator = device.allocator();

      if (logicalDevice == VK_NULL_HANDLE || allocator == VK_NULL_HANDLE)
      {
         throw std::runtime_error(
            "Cannot create buffer without initialized Vulkan device and allocator");
      }

      VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};

      bufferInfo.size = size;
      bufferInfo.usage = usage;
      bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

      VmaAllocationCreateInfo allocationInfo{};

      allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
      allocationInfo.requiredFlags = memoryProperties;

      if (memoryProperties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
      {
         allocationInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
      }

      VmaAllocationInfo resultInfo{};

      const VkResult result = vmaCreateBuffer(
         allocator, &bufferInfo, &allocationInfo, &buffer_, &allocation_, &resultInfo);

      if (result != VK_SUCCESS)
      {
         buffer_ = VK_NULL_HANDLE;
         allocation_ = VK_NULL_HANDLE;

         throw std::runtime_error("Failed to create VMA buffer allocation");
      }

      device_ = logicalDevice;
      allocator_ = allocator;
      size_ = size;
      allocationSize_ = resultInfo.size;
      usage_ = usage;

      vmaGetAllocationMemoryProperties(allocator_, allocation_, &memoryProperties_);
   }

   void Buffer::destroy()
   {
      if (allocator_ != VK_NULL_HANDLE && buffer_ != VK_NULL_HANDLE &&
         allocation_ != VK_NULL_HANDLE)
      {
         if (mapped_ != nullptr)
         {
            vmaUnmapMemory(allocator_, allocation_);

            mapped_ = nullptr;
         }

         vmaDestroyBuffer(allocator_, buffer_, allocation_);
      }

      device_ = VK_NULL_HANDLE;
      allocator_ = VK_NULL_HANDLE;
      buffer_ = VK_NULL_HANDLE;
      allocation_ = VK_NULL_HANDLE;

      size_ = 0;
      allocationSize_ = 0;
      usage_ = 0;
      memoryProperties_ = 0;

      mapped_ = nullptr;
   }

   void *Buffer::map()
   {
      if (allocator_ == VK_NULL_HANDLE || allocation_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Cannot map an uninitialized VMA buffer");
      }

      if (mapped_ != nullptr)
      {
         return mapped_;
      }

      if ((memoryProperties_ & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == 0)
      {
         throw std::runtime_error("Cannot map a buffer that is not host visible");
      }

      if (vmaMapMemory(allocator_, allocation_, &mapped_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to map VMA buffer memory");
      }

      return mapped_;
   }

   void Buffer::unmap()
   {
      if (allocator_ == VK_NULL_HANDLE || allocation_ == VK_NULL_HANDLE || mapped_ == nullptr)
      {
         return;
      }

      vmaUnmapMemory(allocator_, allocation_);

      mapped_ = nullptr;
   }

   void Buffer::write(const void *data, std::size_t size, VkDeviceSize offset)
   {
      if (data == nullptr)
      {
         throw std::runtime_error("Cannot write null data to Vulkan buffer");
      }

      const VkDeviceSize writeSize = static_cast<VkDeviceSize>(size);

      if (offset > size_ || writeSize > size_ - offset)
      {
         throw std::runtime_error("Vulkan buffer write exceeds buffer size");
      }

      void *destination = map();

      std::memcpy(static_cast<std::byte *>(destination) + offset, data, size);

      if ((memoryProperties_ & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0)
      {
         const VkResult result = vmaFlushAllocation(allocator_, allocation_, offset, writeSize);

         if (result != VK_SUCCESS)
         {
            unmap();

            throw std::runtime_error("Failed to flush VMA buffer allocation");
         }
      }

      unmap();
   }

   void Buffer::copyFrom(CommandContext &commandContext, Buffer &source, VkDeviceSize size,
      VkDeviceSize sourceOffset, VkDeviceSize destinationOffset)
   {
      if (buffer_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Cannot copy into an uninitialized Vulkan buffer");
      }

      if (source.buffer_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Cannot copy from an uninitialized Vulkan buffer");
      }

      if (size == 0)
      {
         throw std::runtime_error("Cannot perform zero-sized Vulkan buffer copy");
      }

      if ((source.usage_ & VK_BUFFER_USAGE_TRANSFER_SRC_BIT) == 0)
      {
         throw std::runtime_error("Source Vulkan buffer lacks TRANSFER_SRC usage");
      }

      if ((usage_ & VK_BUFFER_USAGE_TRANSFER_DST_BIT) == 0)
      {
         throw std::runtime_error("Destination Vulkan buffer lacks TRANSFER_DST usage");
      }

      if (sourceOffset > source.size_ || size > source.size_ - sourceOffset)
      {
         throw std::runtime_error("Vulkan buffer copy exceeds source buffer size");
      }

      if (destinationOffset > size_ || size > size_ - destinationOffset)
      {
         throw std::runtime_error("Vulkan buffer copy exceeds destination buffer size");
      }

      VkCommandBuffer commandBuffer = commandContext.beginSingleTime();

      VkBufferCopy2 copyRegion{VK_STRUCTURE_TYPE_BUFFER_COPY_2};

      copyRegion.srcOffset = sourceOffset;
      copyRegion.dstOffset = destinationOffset;

      copyRegion.size = size;

      VkCopyBufferInfo2 copyInfo{VK_STRUCTURE_TYPE_COPY_BUFFER_INFO_2};

      copyInfo.srcBuffer = source.buffer_;
      copyInfo.dstBuffer = buffer_;

      copyInfo.regionCount = 1;

      copyInfo.pRegions = &copyRegion;

      vkCmdCopyBuffer2(commandBuffer, &copyInfo);

      commandContext.endSingleTime(commandBuffer);
   }

   VkBuffer Buffer::handle() const
   {
      return buffer_;
   }

   VkDeviceSize Buffer::size() const
   {
      return size_;
   }

   VkBufferUsageFlags Buffer::usage() const
   {
      return usage_;
   }

   VkMemoryPropertyFlags Buffer::memoryProperties() const
   {
      return memoryProperties_;
   }

   bool Buffer::isCreated() const
   {
      return buffer_ != VK_NULL_HANDLE;
   }

   Image::~Image()
   {
      destroy();
   }

   Image::Image(Image &&other) noexcept
       : device_(other.device_), allocator_(other.allocator_), image_(other.image_),
         allocation_(other.allocation_), view_(other.view_), format_(other.format_),
         extent_(other.extent_)
   {
      other.device_ = VK_NULL_HANDLE;
      other.allocator_ = VK_NULL_HANDLE;
      other.image_ = VK_NULL_HANDLE;
      other.allocation_ = VK_NULL_HANDLE;
      other.view_ = VK_NULL_HANDLE;
      other.format_ = VK_FORMAT_UNDEFINED;

      other.extent_ = {};
   }

   Image &Image::operator=(Image &&other) noexcept
   {
      if (this == &other)
      {
         return *this;
      }

      destroy();

      device_ = other.device_;
      allocator_ = other.allocator_;
      image_ = other.image_;
      allocation_ = other.allocation_;
      view_ = other.view_;
      format_ = other.format_;
      extent_ = other.extent_;

      other.device_ = VK_NULL_HANDLE;
      other.allocator_ = VK_NULL_HANDLE;
      other.image_ = VK_NULL_HANDLE;
      other.allocation_ = VK_NULL_HANDLE;
      other.view_ = VK_NULL_HANDLE;
      other.format_ = VK_FORMAT_UNDEFINED;

      other.extent_ = {};

      return *this;
   }

   void Image::create(VulkanDevice &device, VkExtent2D extent, VkFormat format,
      VkImageUsageFlags usage, VkImageAspectFlags aspectMask)
   {
      if (image_ != VK_NULL_HANDLE)
      {
         return;
      }

      if (extent.width == 0 || extent.height == 0)
      {
         throw std::runtime_error("Cannot create zero-sized Vulkan image");
      }

      if (format == VK_FORMAT_UNDEFINED)
      {
         throw std::runtime_error("Cannot create Vulkan image with undefined format");
      }

      if (aspectMask == 0)
      {
         throw std::runtime_error("Cannot create Vulkan image without an aspect mask");
      }

      const VkDevice logicalDevice = device.logicalDevice();
      const VmaAllocator allocator = device.allocator();

      if (logicalDevice == VK_NULL_HANDLE || allocator == VK_NULL_HANDLE)
      {
         throw std::runtime_error(
            "Cannot create image without initialized Vulkan device and allocator");
      }

      VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};

      imageInfo.imageType = VK_IMAGE_TYPE_2D;
      imageInfo.format = format;

      imageInfo.extent.width = extent.width;
      imageInfo.extent.height = extent.height;

      imageInfo.extent.depth = 1;
      imageInfo.mipLevels = 1;
      imageInfo.arrayLayers = 1;

      imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
      imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;

      imageInfo.usage = usage;
      imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
      imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

      VmaAllocationCreateInfo allocationInfo{};

      allocationInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

      allocationInfo.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

      const VkResult allocationResult =
         vmaCreateImage(allocator, &imageInfo, &allocationInfo, &image_, &allocation_, nullptr);

      if (allocationResult != VK_SUCCESS)
      {
         image_ = VK_NULL_HANDLE;
         allocation_ = VK_NULL_HANDLE;

         throw std::runtime_error("Failed to create VMA image allocation");
      }

      VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};

      viewInfo.image = image_;
      viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
      viewInfo.format = format;

      viewInfo.subresourceRange.aspectMask = aspectMask;
      viewInfo.subresourceRange.baseMipLevel = 0;
      viewInfo.subresourceRange.levelCount = 1;
      viewInfo.subresourceRange.baseArrayLayer = 0;
      viewInfo.subresourceRange.layerCount = 1;

      if (vkCreateImageView(logicalDevice, &viewInfo, nullptr, &view_) != VK_SUCCESS)
      {
         vmaDestroyImage(allocator, image_, allocation_);

         image_ = VK_NULL_HANDLE;
         allocation_ = VK_NULL_HANDLE;
         view_ = VK_NULL_HANDLE;

         throw std::runtime_error("Failed to create Vulkan image view");
      }

      device_ = logicalDevice;
      allocator_ = allocator;
      format_ = format;
      extent_ = extent;
   }

   void Image::destroy()
   {
      if (device_ != VK_NULL_HANDLE)
      {
         if (view_ != VK_NULL_HANDLE)
         {
            vkDestroyImageView(device_, view_, nullptr);

            view_ = VK_NULL_HANDLE;
         }

         if (allocator_ != VK_NULL_HANDLE && image_ != VK_NULL_HANDLE &&
            allocation_ != VK_NULL_HANDLE)
         {
            vmaDestroyImage(allocator_, image_, allocation_);
         }
      }

      device_ = VK_NULL_HANDLE;
      allocator_ = VK_NULL_HANDLE;
      image_ = VK_NULL_HANDLE;
      allocation_ = VK_NULL_HANDLE;
      view_ = VK_NULL_HANDLE;

      format_ = VK_FORMAT_UNDEFINED;
      extent_ = {};
   }

   VkImage Image::handle() const
   {
      return image_;
   }

   VkImageView Image::view() const
   {
      return view_;
   }

   VkFormat Image::format() const
   {
      return format_;
   }

   VkExtent2D Image::extent() const
   {
      return extent_;
   }

   bool Image::isCreated() const
   {
      return image_ != VK_NULL_HANDLE;
   }

} // namespace orbital
