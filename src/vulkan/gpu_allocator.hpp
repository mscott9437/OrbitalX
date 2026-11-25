#pragma once

#include <vk_mem_alloc.h>

#include <cstdint>

namespace orbital {

   class GPUAllocator
   {
  public:
      GPUAllocator() = default;
      ~GPUAllocator();

      GPUAllocator(const GPUAllocator &) = delete;

      GPUAllocator &operator=(const GPUAllocator &) = delete;

      void initialize(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device,
         std::uint32_t apiVersion);

      void destroy();

      VmaAllocator handle() const;

  private:
      VmaAllocator allocator_ = VK_NULL_HANDLE;
   };

} // namespace orbital
