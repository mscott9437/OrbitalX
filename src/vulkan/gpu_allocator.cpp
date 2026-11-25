#define VMA_IMPLEMENTATION
#include "vulkan/gpu_allocator.hpp"

#include <stdexcept>

namespace orbital {

   GPUAllocator::~GPUAllocator()
   {
      destroy();
   }

   void GPUAllocator::initialize(VkInstance instance, VkPhysicalDevice physicalDevice,
      VkDevice device, std::uint32_t apiVersion)
   {
      if (allocator_ != VK_NULL_HANDLE)
      {
         return;
      }

      if (instance == VK_NULL_HANDLE || physicalDevice == VK_NULL_HANDLE ||
         device == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Cannot initialize VMA with null Vulkan handles");
      }

      VmaAllocatorCreateInfo allocatorInfo{};

      allocatorInfo.instance = instance;
      allocatorInfo.physicalDevice = physicalDevice;
      allocatorInfo.device = device;

      allocatorInfo.vulkanApiVersion = apiVersion;

      const VkResult result = vmaCreateAllocator(&allocatorInfo, &allocator_);

      if (result != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create VMA allocator");
      }
   }

   void GPUAllocator::destroy()
   {
      if (allocator_ == VK_NULL_HANDLE)
      {
         return;
      }

      vmaDestroyAllocator(allocator_);

      allocator_ = VK_NULL_HANDLE;
   }

   VmaAllocator GPUAllocator::handle() const
   {
      return allocator_;
   }

} // namespace orbital
