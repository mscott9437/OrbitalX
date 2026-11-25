#include "vulkan/resource_manager.hpp"

#include "vulkan/device.hpp"
#include "vulkan/texture.hpp"

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace orbital {

   ResourceManager::~ResourceManager()
   {
      shutdown();
   }

   void ResourceManager::initialize(VulkanDevice &device)
   {
      if (device_ != nullptr)
      {
         if (device_ != &device)
         {
            throw std::runtime_error("ResourceManager is already initialized with another device");
         }

         return;
      }

      device_ = &device;

      uploadCommands_.create(device, CommandQueue::Graphics);

      createTextureDescriptorResources();

      completedSubmissionSerial_ = 0;
   }

   void ResourceManager::shutdown()
   {
      if (device_ == nullptr)
      {
         return;
      }

      vkDeviceWaitIdle(device_->logicalDevice());

      destroyAllMeshes();
      destroyAllTextures();

      collectGarbage(std::numeric_limits<std::uint64_t>::max());

      uploadCommands_.destroy();

      destroyTextureDescriptorResources();

      device_ = nullptr;
   }

   void ResourceManager::uploadBuffer(
      Buffer &destination, const void *data, VkDeviceSize size, VkBufferUsageFlags finalUsage)
   {
      if (device_ == nullptr)
      {
         throw std::runtime_error("ResourceManager has not been initialized");
      }

      if (data == nullptr || size == 0)
      {
         throw std::runtime_error("Cannot upload an empty buffer");
      }

      Buffer staging;

      staging.create(*device_, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

      staging.write(data, static_cast<std::size_t>(size));

      destination.create(*device_, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT | finalUsage,
         VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

      destination.copyFrom(uploadCommands_, staging, size);
   }

   MeshHandle ResourceManager::createMesh(const std::string &name, const void *vertices,
      VkDeviceSize vertexDataSize, std::uint32_t vertexCount, const std::uint32_t *indices,
      std::uint32_t indexCount)
   {
      if (device_ == nullptr)
      {
         throw std::runtime_error("ResourceManager::createMesh called before initialize()");
      }

      if (name.empty())
      {
         throw std::runtime_error("Mesh name cannot be empty");
      }

      if (vertices == nullptr || vertexDataSize == 0 || vertexCount == 0)
      {
         throw std::runtime_error("Mesh requires valid vertex data");
      }

      if ((indices == nullptr) != (indexCount == 0))
      {
         throw std::runtime_error("Index data and index count must be provided together");
      }

      if (meshesByName_.find(name) != meshesByName_.end())
      {
         throw std::runtime_error("A mesh with this name already exists: " + name);
      }

      // Construct and upload before registering the mesh.
      // If an upload fails, the local Mesh cleans up its own buffers.
      Mesh mesh;

      uploadBuffer(mesh.vertexBuffer_, vertices, vertexDataSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);

      mesh.vertexCount_ = vertexCount;

      if (indexCount > 0)
      {
         const VkDeviceSize indexDataSize =
            static_cast<VkDeviceSize>(indexCount) * sizeof(std::uint32_t);

         uploadBuffer(mesh.indexBuffer_, indices, indexDataSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

         mesh.indexCount_ = indexCount;
      }

      std::uint32_t slotIndex = 0;

      if (!freeMeshSlots_.empty())
      {
         slotIndex = freeMeshSlots_.back();
         freeMeshSlots_.pop_back();
      }
      else
      {
         if (meshSlots_.size() >= std::numeric_limits<std::uint32_t>::max())
         {
            throw std::runtime_error("Mesh slot capacity exhausted");
         }

         slotIndex = static_cast<std::uint32_t>(meshSlots_.size());

         meshSlots_.emplace_back();
      }

      MeshSlot &slot = meshSlots_[slotIndex];

      slot.mesh = std::move(mesh);
      slot.name = name;
      slot.lastUsedSerial = 0;
      slot.occupied = true;

      const MeshHandle handle{.index = slotIndex, .generation = slot.generation};

      try
      {
         meshesByName_.emplace(name, handle);
      } catch (...)
      {
         slot.mesh = Mesh{};
         slot.name.clear();
         slot.lastUsedSerial = 0;
         slot.occupied = false;

         freeMeshSlots_.push_back(slotIndex);

         throw;
      }

      return handle;
   }

   Mesh *ResourceManager::findMesh(const std::string &name)
   {
      const auto iterator = meshesByName_.find(name);

      if (iterator == meshesByName_.end())
      {
         return nullptr;
      }

      return getMesh(iterator->second);
   }

   const Mesh *ResourceManager::findMesh(const std::string &name) const
   {
      const auto iterator = meshesByName_.find(name);

      if (iterator == meshesByName_.end())
      {
         return nullptr;
      }

      return getMesh(iterator->second);
   }

   Mesh *ResourceManager::getMesh(MeshHandle handle)
   {
      if (!handle.isValid() || handle.index >= meshSlots_.size())
      {
         return nullptr;
      }

      MeshSlot &slot = meshSlots_[handle.index];

      if (!slot.occupied || slot.generation != handle.generation)
      {
         return nullptr;
      }

      return &slot.mesh;
   }

   const Mesh *ResourceManager::getMesh(MeshHandle handle) const
   {
      if (!handle.isValid() || handle.index >= meshSlots_.size())
      {
         return nullptr;
      }

      const MeshSlot &slot = meshSlots_[handle.index];

      if (!slot.occupied || slot.generation != handle.generation)
      {
         return nullptr;
      }

      return &slot.mesh;
   }

   bool ResourceManager::destroyMesh(const std::string &name)
   {
      const auto iterator = meshesByName_.find(name);

      if (iterator == meshesByName_.end())
      {
         return false;
      }

      return destroyMesh(iterator->second);
   }

   bool ResourceManager::destroyMesh(MeshHandle handle)
   {
      if (!handle.isValid() || handle.index >= meshSlots_.size())
      {
         return false;
      }

      MeshSlot &slot = meshSlots_[handle.index];

      if (!slot.occupied || slot.generation != handle.generation)
      {
         return false;
      }

      // Move ownership to the retirement list. Do not destroy the
      // buffers until the GPU has completed their last submission.
      retiredMeshes_.push_back({std::move(slot.mesh), slot.lastUsedSerial});

      meshesByName_.erase(slot.name);

      slot.name.clear();
      slot.lastUsedSerial = 0;
      slot.occupied = false;

      // Invalidate all existing handles for this slot.
      ++slot.generation;

      // Reserve generation zero as invalid.
      if (slot.generation == 0)
      {
         ++slot.generation;
      }

      freeMeshSlots_.push_back(handle.index);

      // Resources that were never submitted can be released now.
      collectGarbage(completedSubmissionSerial_);

      return true;
   }

   void ResourceManager::destroyAllMeshes()
   {
      meshesByName_.clear();
      freeMeshSlots_.clear();

      for (std::uint32_t index = 0; index < meshSlots_.size(); ++index)
      {
         MeshSlot &slot = meshSlots_[index];

         if (slot.occupied)
         {
            retiredMeshes_.push_back({std::move(slot.mesh), slot.lastUsedSerial});

            slot.name.clear();
            slot.lastUsedSerial = 0;
            slot.occupied = false;

            ++slot.generation;

            if (slot.generation == 0)
            {
               ++slot.generation;
            }
         }

         freeMeshSlots_.push_back(index);
      }

      collectGarbage(completedSubmissionSerial_);
   }

   void ResourceManager::markMeshUsed(MeshHandle handle, std::uint64_t submissionSerial)
   {
      Mesh *mesh = getMesh(handle);

      if (mesh == nullptr)
      {
         return;
      }

      MeshSlot &slot = meshSlots_[handle.index];

      slot.lastUsedSerial = std::max(slot.lastUsedSerial, submissionSerial);
   }

   void ResourceManager::collectGarbage(std::uint64_t completedSubmissionSerial)
   {
      completedSubmissionSerial_ = std::max(completedSubmissionSerial_, completedSubmissionSerial);

      const auto isRetired = [this](const RetiredMesh &retired) {
         return retired.retireAfterSerial <= completedSubmissionSerial_;
      };

      retiredMeshes_.erase(std::remove_if(retiredMeshes_.begin(), retiredMeshes_.end(), isRetired),
         retiredMeshes_.end());

      auto textureIterator = retiredTextures_.begin();

      while (textureIterator != retiredTextures_.end())
      {
         if (textureIterator->retireAfterSerial > completedSubmissionSerial_)
         {
            ++textureIterator;

            continue;
         }

         // Free the descriptor set before destroying its referenced
         // sampler and image view.
         if (textureIterator->descriptorSet != VK_NULL_HANDLE)
         {
            vkFreeDescriptorSets(device_->logicalDevice(), textureDescriptorPool_, 1,
               &textureIterator->descriptorSet);

            textureIterator->descriptorSet = VK_NULL_HANDLE;
         }

         if (textureIterator->sampler != VK_NULL_HANDLE)
         {
            vkDestroySampler(device_->logicalDevice(), textureIterator->sampler, nullptr);

            textureIterator->sampler = VK_NULL_HANDLE;
         }

         textureIterator->image.destroy();
         textureIterator = retiredTextures_.erase(textureIterator);
      }
   }

   void ResourceManager::createTextureDescriptorResources()
   {
      VkDescriptorSetLayoutBinding samplerBinding{};

      samplerBinding.binding = 0;

      samplerBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;

      samplerBinding.descriptorCount = 1;

      samplerBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

      VkDescriptorSetLayoutCreateInfo layoutInfo{
         VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};

      layoutInfo.bindingCount = 1;
      layoutInfo.pBindings = &samplerBinding;

      if (vkCreateDescriptorSetLayout(device_->logicalDevice(), &layoutInfo, nullptr,
             &textureDescriptorSetLayout_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create texture descriptor set layout");
      }

      constexpr std::uint32_t maxTextures = 2048;

      VkDescriptorPoolSize poolSize{};

      poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;

      poolSize.descriptorCount = maxTextures;

      VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};

      poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;

      poolInfo.maxSets = maxTextures;
      poolInfo.poolSizeCount = 1;
      poolInfo.pPoolSizes = &poolSize;

      if (vkCreateDescriptorPool(
             device_->logicalDevice(), &poolInfo, nullptr, &textureDescriptorPool_) != VK_SUCCESS)
      {
         vkDestroyDescriptorSetLayout(
            device_->logicalDevice(), textureDescriptorSetLayout_, nullptr);

         textureDescriptorSetLayout_ = VK_NULL_HANDLE;

         throw std::runtime_error("Failed to create texture descriptor pool");
      }
   }

   void ResourceManager::destroyTextureDescriptorResources()
   {
      if (device_ == nullptr)
      {
         return;
      }

      VkDevice device = device_->logicalDevice();

      if (textureDescriptorPool_ != VK_NULL_HANDLE)
      {
         vkDestroyDescriptorPool(device, textureDescriptorPool_, nullptr);

         textureDescriptorPool_ = VK_NULL_HANDLE;
      }

      if (textureDescriptorSetLayout_ != VK_NULL_HANDLE)
      {
         vkDestroyDescriptorSetLayout(device, textureDescriptorSetLayout_, nullptr);

         textureDescriptorSetLayout_ = VK_NULL_HANDLE;
      }
   }

   TextureHandle ResourceManager::createTexture(const std::string &name,
      const std::uint8_t *rgbaPixels, std::size_t byteCount, VkExtent2D extent)
   {
      if (device_ == nullptr)
      {
         throw std::runtime_error("ResourceManager has not been initialized");
      }

      if (name.empty())
      {
         throw std::runtime_error("Texture name cannot be empty");
      }

      if (texturesByName_.find(name) != texturesByName_.end())
      {
         throw std::runtime_error("A texture with this name already exists: " + name);
      }

      if (rgbaPixels == nullptr || extent.width == 0 || extent.height == 0)
      {
         throw std::runtime_error("Texture requires valid RGBA pixel data and dimensions");
      }

      constexpr VkDeviceSize bytesPerPixel = 4;

      const VkDeviceSize maxSize = std::numeric_limits<VkDeviceSize>::max();

      if (static_cast<VkDeviceSize>(extent.width) > maxSize / extent.height / bytesPerPixel)
      {
         throw std::runtime_error("Texture dimensions overflow the supported size");
      }

      const VkDeviceSize imageSize =
         static_cast<VkDeviceSize>(extent.width) * extent.height * bytesPerPixel;

      if (imageSize != byteCount)
      {
         throw std::runtime_error("RGBA texture byte count does not match its dimensions");
      }

      Image image;

      image.create(*device_, extent, VK_FORMAT_R8G8B8A8_SRGB,
         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

      Buffer staging;

      staging.create(*device_, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

      staging.write(rgbaPixels, byteCount);

      // ---------------------------------------------------------
      // Image layout: UNDEFINED -> TRANSFER_DST_OPTIMAL
      // ---------------------------------------------------------

      VkCommandBuffer commandBuffer = uploadCommands_.beginSingleTime();

      VkImageMemoryBarrier2 toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};

      toTransfer.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
      toTransfer.srcAccessMask = VK_ACCESS_2_NONE;
      toTransfer.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
      toTransfer.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

      toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;

      toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

      toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
      toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

      toTransfer.image = image.handle();

      toTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

      toTransfer.subresourceRange.baseMipLevel = 0;
      toTransfer.subresourceRange.levelCount = 1;
      toTransfer.subresourceRange.baseArrayLayer = 0;
      toTransfer.subresourceRange.layerCount = 1;

      VkDependencyInfo toTransferDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      toTransferDependency.imageMemoryBarrierCount = 1;

      toTransferDependency.pImageMemoryBarriers = &toTransfer;

      vkCmdPipelineBarrier2(commandBuffer, &toTransferDependency);

      // ---------------------------------------------------------
      // Copy staging buffer into the image
      // ---------------------------------------------------------

      VkBufferImageCopy2 copyRegion{VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2};

      copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

      copyRegion.imageSubresource.mipLevel = 0;
      copyRegion.imageSubresource.baseArrayLayer = 0;
      copyRegion.imageSubresource.layerCount = 1;

      copyRegion.imageOffset = {0, 0, 0};

      copyRegion.imageExtent = {extent.width, extent.height, 1};

      VkCopyBufferToImageInfo2 copyInfo{VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2};

      copyInfo.srcBuffer = staging.handle();
      copyInfo.dstImage = image.handle();

      copyInfo.dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

      copyInfo.regionCount = 1;
      copyInfo.pRegions = &copyRegion;

      vkCmdCopyBufferToImage2(commandBuffer, &copyInfo);

      // ---------------------------------------------------------
      // Image layout: TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY
      // ---------------------------------------------------------

      VkImageMemoryBarrier2 toShaderRead{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};

      toShaderRead.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;

      toShaderRead.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

      toShaderRead.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;

      toShaderRead.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;

      toShaderRead.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

      toShaderRead.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

      toShaderRead.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

      toShaderRead.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

      toShaderRead.image = image.handle();

      toShaderRead.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

      toShaderRead.subresourceRange.baseMipLevel = 0;
      toShaderRead.subresourceRange.levelCount = 1;
      toShaderRead.subresourceRange.baseArrayLayer = 0;
      toShaderRead.subresourceRange.layerCount = 1;

      VkDependencyInfo toShaderReadDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      toShaderReadDependency.imageMemoryBarrierCount = 1;

      toShaderReadDependency.pImageMemoryBarriers = &toShaderRead;

      vkCmdPipelineBarrier2(commandBuffer, &toShaderReadDependency);

      // This helper waits for the graphics queue to become idle.
      // The staging buffer can therefore be destroyed safely.
      uploadCommands_.endSingleTime(commandBuffer);

      // ---------------------------------------------------------
      // Create texture sampler
      // ---------------------------------------------------------

      VkSamplerCreateInfo samplerInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};

      samplerInfo.magFilter = VK_FILTER_NEAREST;
      samplerInfo.minFilter = VK_FILTER_NEAREST;

      samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;

      samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;

      samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;

      samplerInfo.anisotropyEnable = VK_FALSE;

      samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;

      samplerInfo.unnormalizedCoordinates = VK_FALSE;

      samplerInfo.compareEnable = VK_FALSE;
      samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;

      samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;

      samplerInfo.minLod = 0.0f;
      samplerInfo.maxLod = 0.0f;

      VkSampler sampler = VK_NULL_HANDLE;

      if (vkCreateSampler(device_->logicalDevice(), &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create texture sampler");
      }

      // ---------------------------------------------------------
      // Allocate texture descriptor set
      // ---------------------------------------------------------

      VkDescriptorSetAllocateInfo descriptorAllocateInfo{
         VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};

      descriptorAllocateInfo.descriptorPool = textureDescriptorPool_;

      descriptorAllocateInfo.descriptorSetCount = 1;

      descriptorAllocateInfo.pSetLayouts = &textureDescriptorSetLayout_;

      VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

      if (vkAllocateDescriptorSets(
             device_->logicalDevice(), &descriptorAllocateInfo, &descriptorSet) != VK_SUCCESS)
      {
         vkDestroySampler(device_->logicalDevice(), sampler, nullptr);

         throw std::runtime_error("Failed to allocate texture descriptor set");
      }

      VkDescriptorImageInfo imageInfo{};

      imageInfo.sampler = sampler;
      imageInfo.imageView = image.view();

      imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

      VkWriteDescriptorSet descriptorWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};

      descriptorWrite.dstSet = descriptorSet;
      descriptorWrite.dstBinding = 0;
      descriptorWrite.dstArrayElement = 0;

      descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;

      descriptorWrite.descriptorCount = 1;
      descriptorWrite.pImageInfo = &imageInfo;

      vkUpdateDescriptorSets(device_->logicalDevice(), 1, &descriptorWrite, 0, nullptr);

      // ---------------------------------------------------------
      // Register texture in a generation-based slot
      // ---------------------------------------------------------

      std::uint32_t slotIndex = 0;

      if (!freeTextureSlots_.empty())
      {
         slotIndex = freeTextureSlots_.back();
         freeTextureSlots_.pop_back();
      }
      else
      {
         if (textureSlots_.size() >= std::numeric_limits<std::uint32_t>::max())
         {
            vkFreeDescriptorSets(
               device_->logicalDevice(), textureDescriptorPool_, 1, &descriptorSet);

            vkDestroySampler(device_->logicalDevice(), sampler, nullptr);

            throw std::runtime_error("Texture slot capacity exhausted");
         }

         slotIndex = static_cast<std::uint32_t>(textureSlots_.size());

         textureSlots_.emplace_back();
      }

      TextureSlot &slot = textureSlots_[slotIndex];

      slot.image = std::move(image);
      slot.sampler = sampler;
      slot.descriptorSet = descriptorSet;
      slot.name = name;
      slot.lastUsedSerial = 0;
      slot.occupied = true;

      const TextureHandle handle{.index = slotIndex, .generation = slot.generation};

      try
      {
         texturesByName_.emplace(name, handle);
      } catch (...)
      {
         // The texture has not been submitted to the renderer.
         // Retire it at serial zero and collect it immediately.
         retiredTextures_.push_back({std::move(slot.image), slot.sampler, slot.descriptorSet, 0});

         slot.sampler = VK_NULL_HANDLE;
         slot.descriptorSet = VK_NULL_HANDLE;
         slot.name.clear();
         slot.occupied = false;

         ++slot.generation;

         if (slot.generation == 0)
         {
            ++slot.generation;
         }

         freeTextureSlots_.push_back(slotIndex);

         collectGarbage(completedSubmissionSerial_);

         throw;
      }

      return handle;
   }

   VkDescriptorSetLayout ResourceManager::textureDescriptorSetLayout() const
   {
      return textureDescriptorSetLayout_;
   }

   VkDescriptorSet ResourceManager::getTextureDescriptorSet(TextureHandle handle) const
   {
      if (!handle.isValid() || handle.index >= textureSlots_.size())
      {
         return VK_NULL_HANDLE;
      }

      const TextureSlot &slot = textureSlots_[handle.index];

      if (!slot.occupied || slot.generation != handle.generation)
      {
         return VK_NULL_HANDLE;
      }

      return slot.descriptorSet;
   }

   bool ResourceManager::destroyTexture(const std::string &name)
   {
      const auto iterator = texturesByName_.find(name);

      if (iterator == texturesByName_.end())
      {
         return false;
      }

      return destroyTexture(iterator->second);
   }

   bool ResourceManager::destroyTexture(TextureHandle handle)
   {
      if (!handle.isValid() || handle.index >= textureSlots_.size())
      {
         return false;
      }

      TextureSlot &slot = textureSlots_[handle.index];

      if (!slot.occupied || slot.generation != handle.generation)
      {
         return false;
      }

      // Allocate the retirement entry before moving any resource.
      retiredTextures_.emplace_back();

      RetiredTexture &retired = retiredTextures_.back();

      retired.image = std::move(slot.image);
      retired.sampler = slot.sampler;
      retired.descriptorSet = slot.descriptorSet;
      retired.retireAfterSerial = slot.lastUsedSerial;

      texturesByName_.erase(slot.name);

      slot.sampler = VK_NULL_HANDLE;
      slot.descriptorSet = VK_NULL_HANDLE;
      slot.name.clear();
      slot.lastUsedSerial = 0;
      slot.occupied = false;

      ++slot.generation;

      if (slot.generation == 0)
      {
         ++slot.generation;
      }

      freeTextureSlots_.push_back(handle.index);

      collectGarbage(completedSubmissionSerial_);

      return true;
   }

   void ResourceManager::destroyAllTextures()
   {
      texturesByName_.clear();
      freeTextureSlots_.clear();

      for (std::uint32_t index = 0; index < textureSlots_.size(); ++index)
      {
         TextureSlot &slot = textureSlots_[index];

         if (slot.occupied)
         {
            retiredTextures_.emplace_back();

            RetiredTexture &retired = retiredTextures_.back();

            retired.image = std::move(slot.image);
            retired.sampler = slot.sampler;
            retired.descriptorSet = slot.descriptorSet;
            retired.retireAfterSerial = slot.lastUsedSerial;

            slot.sampler = VK_NULL_HANDLE;
            slot.descriptorSet = VK_NULL_HANDLE;
            slot.name.clear();
            slot.lastUsedSerial = 0;
            slot.occupied = false;

            ++slot.generation;

            if (slot.generation == 0)
            {
               ++slot.generation;
            }
         }

         freeTextureSlots_.push_back(index);
      }

      collectGarbage(completedSubmissionSerial_);
   }

   void ResourceManager::markTextureUsed(TextureHandle handle, std::uint64_t submissionSerial)
   {
      if (!handle.isValid() || handle.index >= textureSlots_.size())
      {
         return;
      }

      TextureSlot &slot = textureSlots_[handle.index];

      if (!slot.occupied || slot.generation != handle.generation)
      {
         return;
      }

      slot.lastUsedSerial = std::max(slot.lastUsedSerial, submissionSerial);
   }

} // namespace orbital
