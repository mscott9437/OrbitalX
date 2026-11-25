#pragma once

#include <array>
#include <cmath>

namespace orbital {

   struct Vec3
   {
      float x = 0.0f;
      float y = 0.0f;
      float z = 0.0f;
   };

   struct Mat4
   {
      // Column-major layout, matching GLSL/Vulkan expectations.
      std::array<float, 16> elements{};

      static Mat4 identity();

      float &at(int row, int column);

      const float &at(int row, int column) const;
   };

   Mat4 operator*(const Mat4 &lhs, const Mat4 &rhs);

   Mat4 translation(const Vec3 &position);
   Mat4 scale(const Vec3 &scale);

   Mat4 rotationZ(float radians);
   Mat4 rotationX(float radians);
   Mat4 rotationY(float radians);

   Mat4 perspective(
      float verticalFieldOfViewRadians, float aspectRatio, float nearPlane, float farPlane);

   Mat4 inverseTranslation(const Vec3 &position);

} // namespace orbital
