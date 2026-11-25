#pragma once

#include "scene/math.hpp"

namespace orbital {

   struct Transform
   {
      Vec3 position{};
      Vec3 rotation{};

      Vec3 scale{1.0f, 1.0f, 1.0f};

      Mat4 matrix() const;
   };

} // namespace orbital
