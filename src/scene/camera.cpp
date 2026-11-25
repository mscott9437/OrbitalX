#include "scene/camera.hpp"

namespace orbital {

   Mat4 Camera::view() const
   {
      const Mat4 rotation = rotationY(-yaw) * rotationX(-pitch);

      return rotation * inverseTranslation(position);
   }

   Mat4 Camera::projection(float aspectRatio) const
   {
      return orbital::perspective(fieldOfViewRadians, aspectRatio, nearPlane, farPlane);
   }

   Mat4 Camera::viewProjection(float aspectRatio) const
   {
      return projection(aspectRatio) * view();
   }

} // namespace orbital
