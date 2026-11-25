#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <vector>

namespace orbital {

   class VulkanDevice;

   class Swapchain
   {
  public:
      Swapchain() = default;
      ~Swapchain();

      Swapchain(const Swapchain &) = delete;

      Swapchain &operator=(const Swapchain &) = delete;

      void create(VulkanDevice &device, VkSurfaceKHR surface, std::uint32_t width,
         std::uint32_t height, bool vsync);

      void destroy(VkDevice device);

      void recreate(VulkanDevice &device, VkSurfaceKHR surface, std::uint32_t width,
         std::uint32_t height, bool vsync);

      VkSwapchainKHR handle() const;
      VkFormat imageFormat() const;
      VkExtent2D extent() const;

      const std::vector<VkImage> &images() const;
      const std::vector<VkImageView> &imageViews() const;
      const std::vector<VkSemaphore> &renderFinishedSemaphores() const;

  private:
      VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
      VkFormat imageFormat_ = VK_FORMAT_UNDEFINED;

      VkExtent2D extent_{};

      std::vector<VkImage> images_;
      std::vector<VkImageView> imageViews_;
      std::vector<VkSemaphore> renderFinishedSemaphores_;

      void cleanup(VkDevice device);
   };

} // namespace orbital
