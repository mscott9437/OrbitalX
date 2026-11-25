#include "vulkan/frame_context.hpp"

#include <stdexcept>

namespace orbital {

   FrameContext::~FrameContext() = default;

   FrameContext::FrameContext(FrameContext &&other) noexcept
       : commandPool_(other.commandPool_), commandBuffer_(other.commandBuffer_),
         imageAvailable_(other.imageAvailable_), inFlight_(other.inFlight_),
         submissionSerial_(other.submissionSerial_)
   {
      other.commandPool_ = VK_NULL_HANDLE;
      other.commandBuffer_ = VK_NULL_HANDLE;
      other.imageAvailable_ = VK_NULL_HANDLE;
      other.inFlight_ = VK_NULL_HANDLE;

      other.submissionSerial_ = 0;
   }

   FrameContext &FrameContext::operator=(FrameContext &&other) noexcept
   {
      if (this == &other)
      {
         return *this;
      }

      commandPool_ = other.commandPool_;
      commandBuffer_ = other.commandBuffer_;
      imageAvailable_ = other.imageAvailable_;
      inFlight_ = other.inFlight_;

      submissionSerial_ = other.submissionSerial_;

      other.commandPool_ = VK_NULL_HANDLE;
      other.commandBuffer_ = VK_NULL_HANDLE;

      other.imageAvailable_ = VK_NULL_HANDLE;
      other.inFlight_ = VK_NULL_HANDLE;

      other.submissionSerial_ = 0;

      return *this;
   }

   void FrameContext::create(VkDevice device, std::uint32_t queueFamily)
   {
      if (device == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Cannot create frame context with null Vulkan device");
      }

      if (commandPool_ != VK_NULL_HANDLE)
      {
         return;
      }

      VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};

      poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

      poolInfo.queueFamilyIndex = queueFamily;

      if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create frame command pool");
      }

      VkCommandBufferAllocateInfo commandBufferInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};

      commandBufferInfo.commandPool = commandPool_;
      commandBufferInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;

      commandBufferInfo.commandBufferCount = 1;

      if (vkAllocateCommandBuffers(device, &commandBufferInfo, &commandBuffer_) != VK_SUCCESS)
      {
         vkDestroyCommandPool(device, commandPool_, nullptr);

         commandPool_ = VK_NULL_HANDLE;

         throw std::runtime_error("Failed to allocate frame command buffer");
      }

      VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};

      if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailable_) != VK_SUCCESS)
      {
         destroy(device);

         throw std::runtime_error("Failed to create image-available semaphore");
      }

      VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};

      fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

      if (vkCreateFence(device, &fenceInfo, nullptr, &inFlight_) != VK_SUCCESS)
      {
         destroy(device);

         throw std::runtime_error("Failed to create frame fence");
      }
   }

   void FrameContext::destroy(VkDevice device)
   {
      if (device == VK_NULL_HANDLE)
      {
         return;
      }

      if (inFlight_ != VK_NULL_HANDLE)
      {
         vkDestroyFence(device, inFlight_, nullptr);

         inFlight_ = VK_NULL_HANDLE;
      }

      if (imageAvailable_ != VK_NULL_HANDLE)
      {
         vkDestroySemaphore(device, imageAvailable_, nullptr);

         imageAvailable_ = VK_NULL_HANDLE;
      }

      if (commandPool_ != VK_NULL_HANDLE)
      {
         vkDestroyCommandPool(device, commandPool_, nullptr);

         commandPool_ = VK_NULL_HANDLE;
      }

      commandBuffer_ = VK_NULL_HANDLE;

      submissionSerial_ = 0;
   }

   VkCommandPool FrameContext::commandPool() const
   {
      return commandPool_;
   }

   VkCommandBuffer FrameContext::commandBuffer() const
   {
      return commandBuffer_;
   }

   VkSemaphore FrameContext::imageAvailable() const
   {
      return imageAvailable_;
   }

   VkFence FrameContext::inFlight() const
   {
      return inFlight_;
   }
   std::uint64_t FrameContext::submissionSerial() const
   {
      return submissionSerial_;
   }

   void FrameContext::setSubmissionSerial(std::uint64_t serial)
   {
      submissionSerial_ = serial;
   }

} // namespace orbital
