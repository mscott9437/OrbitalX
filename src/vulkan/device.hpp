#pragma once

#include "vulkan/gpu_allocator.hpp"

#include <vulkan/vulkan.h>

#include <cstdint>
#include <limits>

namespace orbital {

   struct DeviceRequirements
   {
      bool graphics = true;
      bool presentation = true;

      bool samplerAnisotropy = true;

      bool dynamicRendering = true;
      bool synchronization2 = true;

      bool rayQuery = true;
      bool accelerationStructure = true;
   };

   class VulkanDevice
   {
  public:
      void initialize(
         VkInstance instance, VkSurfaceKHR surface, const DeviceRequirements &requirements);

      void shutdown();

      ~VulkanDevice();

      VkPhysicalDevice physicalDevice() const;
      VkDevice logicalDevice() const;

      VkQueue graphicsQueue() const;
      VkQueue presentQueue() const;
      VkQueue computeQueue() const;
      VkQueue transferQueue() const;

      std::uint32_t graphicsQueueFamily() const;
      std::uint32_t computeQueueFamily() const;
      std::uint32_t transferQueueFamily() const;
      std::uint32_t presentQueueFamily() const;

      const VkPhysicalDeviceProperties &properties() const;

      VmaAllocator allocator() const;

  private:
      VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
      VkDevice device_ = VK_NULL_HANDLE;

      VkQueue graphicsQueue_ = VK_NULL_HANDLE;
      VkQueue presentQueue_ = VK_NULL_HANDLE;
      VkQueue computeQueue_ = VK_NULL_HANDLE;
      VkQueue transferQueue_ = VK_NULL_HANDLE;

      std::uint32_t graphicsQueueFamily_ = std::numeric_limits<std::uint32_t>::max();
      std::uint32_t computeQueueFamily_ = std::numeric_limits<std::uint32_t>::max();
      std::uint32_t transferQueueFamily_ = std::numeric_limits<std::uint32_t>::max();
      std::uint32_t presentQueueFamily_ = std::numeric_limits<std::uint32_t>::max();

      GPUAllocator allocator_;
      VkPhysicalDeviceProperties properties_{};
   };

} // namespace orbital
