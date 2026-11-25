#include "scene/transform.hpp"

namespace orbital {

   Mat4 Transform::matrix() const
   {
      return translation(position) * rotationZ(rotation.z) * orbital::scale(this->scale);
   }

} // namespace orbital
