#pragma once

#include <vulkan/vulkan.h>

#include <array>

namespace orbital {

   struct Vertex
   {
      float position[2];
      float color[3];
      float uv[2];

      static VkVertexInputBindingDescription bindingDescription();

      static std::array<VkVertexInputAttributeDescription, 3> attributeDescriptions();
   };

} // namespace orbital
