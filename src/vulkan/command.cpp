#include "vulkan/command.hpp"

#include "vulkan/device.hpp"
#include "vulkan/resources.hpp"

#include <stdexcept>

namespace orbital {

   CommandContext::~CommandContext()
   {
      destroy();
   }

   void CommandContext::create(VulkanDevice &device, CommandQueue queue)
   {
      if (commandPool_ != VK_NULL_HANDLE)
      {
         return;
      }

      device_ = device.logicalDevice();

      if (queue == CommandQueue::Graphics)
      {
         queue_ = device.graphicsQueue();

         queueFamily_ = device.graphicsQueueFamily();
      }
      else
      {
         queue_ = device.transferQueue();

         queueFamily_ = device.transferQueueFamily();
      }

      if (device_ == VK_NULL_HANDLE || queue_ == VK_NULL_HANDLE ||
         queueFamily_ == VK_QUEUE_FAMILY_IGNORED)
      {
         device_ = VK_NULL_HANDLE;
         queue_ = VK_NULL_HANDLE;

         queueFamily_ = VK_QUEUE_FAMILY_IGNORED;

         throw std::runtime_error("Cannot create command context with invalid queue");
      }

      VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};

      poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;

      poolInfo.queueFamilyIndex = queueFamily_;

      if (vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_) != VK_SUCCESS)
      {
         device_ = VK_NULL_HANDLE;
         queue_ = VK_NULL_HANDLE;

         queueFamily_ = VK_QUEUE_FAMILY_IGNORED;

         throw std::runtime_error("Failed to create command pool");
      }
   }

   void CommandContext::destroy()
   {
      if (device_ == VK_NULL_HANDLE || commandPool_ == VK_NULL_HANDLE)
      {
         return;
      }

      vkDestroyCommandPool(device_, commandPool_, nullptr);

      commandPool_ = VK_NULL_HANDLE;

      device_ = VK_NULL_HANDLE;
      queue_ = VK_NULL_HANDLE;

      queueFamily_ = VK_QUEUE_FAMILY_IGNORED;
   }

   VkCommandBuffer CommandContext::beginSingleTime()
   {
      if (commandPool_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Command context has not been created");
      }

      VkCommandBufferAllocateInfo allocationInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};

      allocationInfo.commandPool = commandPool_;
      allocationInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
      allocationInfo.commandBufferCount = 1;

      VkCommandBuffer commandBuffer = VK_NULL_HANDLE;

      if (vkAllocateCommandBuffers(device_, &allocationInfo, &commandBuffer) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to allocate single-use command buffer");
      }

      VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};

      beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

      if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS)
      {
         vkFreeCommandBuffers(device_, commandPool_, 1, &commandBuffer);

         throw std::runtime_error("Failed to begin single-use command buffer");
      }

      return commandBuffer;
   }

   void CommandContext::submit(VkCommandBuffer commandBuffer, VkFence fence)
   {
      if (commandBuffer == VK_NULL_HANDLE)
      {
         return;
      }

      VkCommandBufferSubmitInfo commandBufferInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};

      commandBufferInfo.commandBuffer = commandBuffer;

      VkSubmitInfo2 submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};

      submitInfo.commandBufferInfoCount = 1;
      submitInfo.pCommandBufferInfos = &commandBufferInfo;

      if (vkQueueSubmit2(queue_, 1, &submitInfo, fence) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to submit command buffer");
      }
   }

   void CommandContext::endSingleTime(VkCommandBuffer commandBuffer)
   {
      if (commandBuffer == VK_NULL_HANDLE)
      {
         return;
      }

      if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to end command buffer");
      }

      submit(commandBuffer);

      if (vkQueueWaitIdle(queue_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to wait for command queue");
      }

      vkFreeCommandBuffers(device_, commandPool_, 1, &commandBuffer);
   }

   void CommandContext::releaseBufferOwnership(Buffer &buffer, std::uint32_t destinationQueueFamily)
   {
      if (commandPool_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Command context has not been created");
      }

      if (!buffer.isCreated())
      {
         throw std::runtime_error("Cannot release ownership of an uninitialized buffer");
      }

      if (queueFamily_ == destinationQueueFamily)
      {
         return;
      }

      VkCommandBuffer commandBuffer = beginSingleTime();

      VkBufferMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2};

      barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
      barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
      barrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
      barrier.dstAccessMask = VK_ACCESS_2_NONE;

      barrier.srcQueueFamilyIndex = queueFamily_;
      barrier.dstQueueFamilyIndex = destinationQueueFamily;

      barrier.buffer = buffer.handle();
      barrier.offset = 0;

      barrier.size = buffer.size();

      VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      dependency.bufferMemoryBarrierCount = 1;
      dependency.pBufferMemoryBarriers = &barrier;

      vkCmdPipelineBarrier2(commandBuffer, &dependency);

      endSingleTime(commandBuffer);
   }

   void CommandContext::acquireBufferOwnership(Buffer &buffer, std::uint32_t sourceQueueFamily,
      VkPipelineStageFlags2 destinationStageMask, VkAccessFlags2 destinationAccessMask)
   {
      if (commandPool_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Command context has not been created");
      }

      if (!buffer.isCreated())
      {
         throw std::runtime_error("Cannot acquire ownership of an uninitialized buffer");
      }

      if (queueFamily_ == sourceQueueFamily)
      {
         return;
      }

      VkCommandBuffer commandBuffer = beginSingleTime();

      VkBufferMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2};

      barrier.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
      barrier.srcAccessMask = VK_ACCESS_2_NONE;

      barrier.dstStageMask = destinationStageMask;
      barrier.dstAccessMask = destinationAccessMask;

      barrier.srcQueueFamilyIndex = sourceQueueFamily;
      barrier.dstQueueFamilyIndex = queueFamily_;

      barrier.buffer = buffer.handle();
      barrier.offset = 0;

      barrier.size = buffer.size();

      VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      dependency.bufferMemoryBarrierCount = 1;

      dependency.pBufferMemoryBarriers = &barrier;

      vkCmdPipelineBarrier2(commandBuffer, &dependency);

      endSingleTime(commandBuffer);
   }

   VkCommandPool CommandContext::commandPool() const
   {
      return commandPool_;
   }

} // namespace orbital
