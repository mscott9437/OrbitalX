#include "vulkan/surface.hpp"

#include "app/window.hpp"

#include <stdexcept>

namespace orbital {

   VulkanSurface::~VulkanSurface()
   {
      // Destruction requires the VkInstance, so Application owns explicit destruction.
   }

   void VulkanSurface::create(VkInstance instance, const Window &window)
   {
      if (glfwCreateWindowSurface(instance, window.handle(), nullptr, &surface_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create Vulkan window surface");
      }
   }

   void VulkanSurface::destroy(VkInstance instance)
   {
      if (surface_ != VK_NULL_HANDLE)
      {
         vkDestroySurfaceKHR(instance, surface_, nullptr);

         surface_ = VK_NULL_HANDLE;
      }
   }

   VkSurfaceKHR VulkanSurface::handle() const
   {
      return surface_;
   }

} // namespace orbital
