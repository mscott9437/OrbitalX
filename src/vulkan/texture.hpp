#pragma once

#include <cstdint>
#include <limits>

namespace orbital {

   struct TextureHandle
   {
      std::uint32_t index = std::numeric_limits<std::uint32_t>::max();

      std::uint32_t generation = 0;

      bool isValid() const
      {
         return generation != 0 && index != std::numeric_limits<std::uint32_t>::max();
      }
   };

} // namespace orbital
