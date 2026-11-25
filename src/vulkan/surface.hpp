#pragma once

#include <vulkan/vulkan.h>

namespace orbital {

   class Window;

   class VulkanSurface
   {
  public:
      VulkanSurface() = default;
      ~VulkanSurface();

      VulkanSurface(const VulkanSurface &) = delete;

      VulkanSurface &operator=(const VulkanSurface &) = delete;

      void create(VkInstance instance, const Window &window);

      void destroy(VkInstance instance);

      VkSurfaceKHR handle() const;

  private:
      VkSurfaceKHR surface_ = VK_NULL_HANDLE;
   };

} // namespace orbital
