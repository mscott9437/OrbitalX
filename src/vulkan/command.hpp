#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>

namespace orbital {

   class VulkanDevice;
   class Buffer;

   enum class CommandQueue
   {
      Graphics,
      Transfer
   };

   class CommandContext
   {
  public:
      CommandContext() = default;
      ~CommandContext();

      CommandContext(const CommandContext &) = delete;

      CommandContext &operator=(const CommandContext &) = delete;

      void create(VulkanDevice &device, CommandQueue queue);

      void destroy();

      void submit(VkCommandBuffer commandBuffer, VkFence fence = VK_NULL_HANDLE);

      VkCommandBuffer beginSingleTime();

      void endSingleTime(VkCommandBuffer commandBuffer);

      void releaseBufferOwnership(Buffer &buffer, std::uint32_t destinationQueueFamily);

      void acquireBufferOwnership(Buffer &buffer, std::uint32_t sourceQueueFamily,
         VkPipelineStageFlags2 destinationStageMask, VkAccessFlags2 destinationAccessMask);

      VkCommandPool commandPool() const;

  private:
      VkDevice device_ = VK_NULL_HANDLE;
      VkCommandPool commandPool_ = VK_NULL_HANDLE;
      VkQueue queue_ = VK_NULL_HANDLE;

      std::uint32_t queueFamily_ = VK_QUEUE_FAMILY_IGNORED;
   };

} // namespace orbital
