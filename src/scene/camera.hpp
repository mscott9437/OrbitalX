#pragma once

#include "scene/math.hpp"

namespace orbital {

   class Camera
   {
  public:
      Vec3 position{0.0f, 0.0f, 2.0f};

      float yaw = 0.0f;
      float pitch = 0.0f;

      float fieldOfViewRadians = 60.0f * 3.14159265358979323846f / 180.0f;

      float nearPlane = 0.1f;
      float farPlane = 100.0f;

      Mat4 view() const;

      Mat4 projection(float aspectRatio) const;
      Mat4 viewProjection(float aspectRatio) const;
   };

} // namespace orbital
