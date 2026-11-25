#include "scene/math.hpp"

#include <stdexcept>

namespace orbital {

   Mat4 Mat4::identity()
   {
      Mat4 result{};

      result.at(0, 0) = 1.0f;
      result.at(1, 1) = 1.0f;
      result.at(2, 2) = 1.0f;
      result.at(3, 3) = 1.0f;

      return result;
   }

   float &Mat4::at(int row, int column)
   {
      return elements[static_cast<std::size_t>(column * 4 + row)];
   }

   const float &Mat4::at(int row, int column) const
   {
      return elements[static_cast<std::size_t>(column * 4 + row)];
   }

   Mat4 operator*(const Mat4 &lhs, const Mat4 &rhs)
   {
      Mat4 result{};

      for (int column = 0; column < 4; ++column)
      {
         for (int row = 0; row < 4; ++row)
         {
            float value = 0.0f;

            for (int i = 0; i < 4; ++i)
            {
               value += lhs.at(row, i) * rhs.at(i, column);
            }

            result.at(row, column) = value;
         }
      }

      return result;
   }

   Mat4 translation(const Vec3 &position)
   {
      Mat4 result = Mat4::identity();

      result.at(0, 3) = position.x;
      result.at(1, 3) = position.y;
      result.at(2, 3) = position.z;

      return result;
   }

   Mat4 scale(const Vec3 &scaleValue)
   {
      Mat4 result{};

      result.at(0, 0) = scaleValue.x;
      result.at(1, 1) = scaleValue.y;
      result.at(2, 2) = scaleValue.z;
      result.at(3, 3) = 1.0f;

      return result;
   }

   Mat4 rotationZ(float radians)
   {
      Mat4 result = Mat4::identity();

      const float cosine = std::cos(radians);
      const float sine = std::sin(radians);

      result.at(0, 0) = cosine;
      result.at(1, 0) = sine;
      result.at(0, 1) = -sine;
      result.at(1, 1) = cosine;

      return result;
   }

   Mat4 rotationX(float radians)
   {
      Mat4 result = Mat4::identity();

      const float cosine = std::cos(radians);
      const float sine = std::sin(radians);

      result.at(1, 1) = cosine;
      result.at(2, 1) = sine;
      result.at(1, 2) = -sine;
      result.at(2, 2) = cosine;

      return result;
   }

   Mat4 rotationY(float radians)
   {
      Mat4 result = Mat4::identity();

      const float cosine = std::cos(radians);
      const float sine = std::sin(radians);

      result.at(0, 0) = cosine;
      result.at(2, 0) = -sine;
      result.at(0, 2) = sine;
      result.at(2, 2) = cosine;

      return result;
   }

   Mat4 perspective(
      float verticalFieldOfViewRadians, float aspectRatio, float nearPlane, float farPlane)
   {
      if (aspectRatio <= 0.0f)
      {
         throw std::runtime_error("Perspective projection requires a positive aspect ratio");
      }

      if (nearPlane <= 0.0f || farPlane <= nearPlane)
      {
         throw std::runtime_error("Perspective projection requires valid near/far planes");
      }

      const float tangent = std::tan(verticalFieldOfViewRadians * 0.5f);

      Mat4 result{};

      result.at(0, 0) = 1.0f / (aspectRatio * tangent);
      result.at(1, 1) = 1.0f / tangent;

      result.at(2, 2) = farPlane / (nearPlane - farPlane);
      result.at(2, 3) = (farPlane * nearPlane) / (nearPlane - farPlane);

      result.at(3, 2) = -1.0f;

      return result;
   }

   Mat4 inverseTranslation(const Vec3 &position)
   {
      return translation({-position.x, -position.y, -position.z});
   }

} // namespace orbital
