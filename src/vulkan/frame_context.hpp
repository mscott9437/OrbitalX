#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>

namespace orbital {

   class FrameContext
   {
  public:
      FrameContext() = default;
      ~FrameContext();

      FrameContext(const FrameContext &) = delete;

      FrameContext &operator=(const FrameContext &) = delete;

      FrameContext(FrameContext &&other) noexcept;

      FrameContext &operator=(FrameContext &&other) noexcept;

      void create(VkDevice device, std::uint32_t queueFamily);

      void destroy(VkDevice device);

      VkCommandPool commandPool() const;
      VkCommandBuffer commandBuffer() const;

      VkSemaphore imageAvailable() const;
      VkFence inFlight() const;

      std::uint64_t submissionSerial() const;
      void setSubmissionSerial(std::uint64_t serial);

  private:
      VkCommandPool commandPool_ = VK_NULL_HANDLE;
      VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
      VkSemaphore imageAvailable_ = VK_NULL_HANDLE;
      VkFence inFlight_ = VK_NULL_HANDLE;

      std::uint64_t submissionSerial_ = 0;
   };

} // namespace orbital
