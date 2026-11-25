#pragma once

#include "vulkan/command.hpp"
#include "vulkan/mesh.hpp"
#include "vulkan/texture.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace orbital {

   class VulkanDevice;

   class ResourceManager
   {
  public:
      ResourceManager() = default;
      ~ResourceManager();

      ResourceManager(const ResourceManager &) = delete;
      ResourceManager &operator=(const ResourceManager &) = delete;

      void initialize(VulkanDevice &device);
      void shutdown();

      MeshHandle createMesh(const std::string &name, const void *vertices,
         VkDeviceSize vertexDataSize, std::uint32_t vertexCount,
         const std::uint32_t *indices = nullptr, std::uint32_t indexCount = 0);

      Mesh *findMesh(const std::string &name);
      const Mesh *findMesh(const std::string &name) const;

      Mesh *getMesh(MeshHandle handle);
      const Mesh *getMesh(MeshHandle handle) const;

      bool destroyMesh(const std::string &name);
      bool destroyMesh(MeshHandle handle);

      void destroyAllMeshes();

      // Called after a successful queue submission.
      void markMeshUsed(MeshHandle handle, std::uint64_t submissionSerial);

      // Called after the frame fence confirms completion.
      void collectGarbage(std::uint64_t completedSubmissionSerial);

      bool isInitialized() const
      {
         return device_ != nullptr;
      }

      TextureHandle createTexture(const std::string &name, const std::uint8_t *rgbaPixels,
         std::size_t byteCount, VkExtent2D extent);

      VkDescriptorSetLayout textureDescriptorSetLayout() const;

      VkDescriptorSet getTextureDescriptorSet(TextureHandle handle) const;

      bool destroyTexture(const std::string &name);
      bool destroyTexture(TextureHandle handle);

      void destroyAllTextures();

      void markTextureUsed(TextureHandle handle, std::uint64_t submissionSerial);

  private:
      struct MeshSlot
      {
         Mesh mesh;
         std::string name;

         std::uint32_t generation = 1;

         std::uint64_t lastUsedSerial = 0;

         bool occupied = false;
      };

      struct RetiredMesh
      {
         Mesh mesh;
         std::uint64_t retireAfterSerial = 0;
      };

      void uploadBuffer(
         Buffer &destination, const void *data, VkDeviceSize size, VkBufferUsageFlags finalUsage);

      void createTextureDescriptorResources();
      void destroyTextureDescriptorResources();

      VulkanDevice *device_ = nullptr;

      // Upload on the graphics queue to avoid queue ownership transfers.
      CommandContext uploadCommands_;

      std::vector<MeshSlot> meshSlots_;
      std::vector<std::uint32_t> freeMeshSlots_;

      std::unordered_map<std::string, MeshHandle> meshesByName_;

      // These meshes remain alive until their last GPU use completes.
      std::vector<RetiredMesh> retiredMeshes_;

      std::uint64_t completedSubmissionSerial_ = 0;

      struct TextureSlot
      {
         Image image;

         VkSampler sampler = VK_NULL_HANDLE;
         VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

         std::string name;

         std::uint32_t generation = 1;
         std::uint64_t lastUsedSerial = 0;

         bool occupied = false;
      };

      struct RetiredTexture
      {
         Image image;

         VkSampler sampler = VK_NULL_HANDLE;
         VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

         std::uint64_t retireAfterSerial = 0;
      };

      std::vector<TextureSlot> textureSlots_;
      std::vector<std::uint32_t> freeTextureSlots_;

      std::unordered_map<std::string, TextureHandle> texturesByName_;

      std::vector<RetiredTexture> retiredTextures_;

      VkDescriptorSetLayout textureDescriptorSetLayout_ = VK_NULL_HANDLE;

      VkDescriptorPool textureDescriptorPool_ = VK_NULL_HANDLE;
   };

} // namespace orbital
