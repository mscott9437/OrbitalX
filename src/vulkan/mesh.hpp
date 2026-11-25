#pragma once

#include "vulkan/resources.hpp"

#include <cstdint>
#include <limits>

namespace orbital {

   struct MeshHandle
   {
      std::uint32_t index = std::numeric_limits<std::uint32_t>::max();

      std::uint32_t generation = 0;

      bool isValid() const
      {
         return generation != 0 && index != std::numeric_limits<std::uint32_t>::max();
      }
   };

   class Mesh
   {
  public:
      Mesh() = default;

      Mesh(const Mesh &) = delete;

      Mesh &operator=(const Mesh &) = delete;

      Mesh(Mesh &&) noexcept = default;

      Mesh &operator=(Mesh &&) noexcept = default;

      bool isValid() const
      {
         return vertexBuffer_.isCreated() && vertexCount_ > 0;
      }

      bool isIndexed() const
      {
         return indexBuffer_.isCreated() && indexCount_ > 0;
      }

      std::uint32_t vertexCount() const
      {
         return vertexCount_;
      }

      std::uint32_t indexCount() const
      {
         return indexCount_;
      }

      Buffer &vertexBuffer()
      {
         return vertexBuffer_;
      }

      const Buffer &vertexBuffer() const
      {
         return vertexBuffer_;
      }

      Buffer &indexBuffer()
      {
         return indexBuffer_;
      }

      const Buffer &indexBuffer() const
      {
         return indexBuffer_;
      }

  private:
      friend class ResourceManager;

      Buffer vertexBuffer_;
      Buffer indexBuffer_;

      std::uint32_t vertexCount_ = 0;
      std::uint32_t indexCount_ = 0;
   };

} // namespace orbital
