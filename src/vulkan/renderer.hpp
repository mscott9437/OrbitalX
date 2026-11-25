#pragma once

#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>

#include "vulkan/command.hpp"
#include "vulkan/resources.hpp"
#include "vulkan/frame_context.hpp"
#include "vulkan/mesh.hpp"
#include "vulkan/texture.hpp"

#include "scene/camera.hpp"
#include "scene/transform.hpp"

#include <vector>
#include <cstdint>

namespace orbital {

   class ResourceManager;

   class VulkanDevice;
   class Swapchain;

   struct MeshInstance
   {
      MeshHandle mesh;
      TextureHandle texture;

      Transform transform;
   };

   class Renderer
   {
  public:
      Renderer() = default;
      ~Renderer();

      Renderer(const Renderer &) = delete;

      Renderer &operator=(const Renderer &) = delete;

      void initialize(VulkanDevice &device, Swapchain &swapchain, ResourceManager &resourceManager,
         std::uint32_t framesInFlight);

      bool render();

      void recreateSwapchain(VkSurfaceKHR surface, GLFWwindow *window, bool vsync);

      void shutdown();

      struct MeshPushConstants
      {
         Mat4 model;
         Mat4 viewProjection;
      };

      void updateCamera(GLFWwindow *window, float deltaTime, bool mouseCaptured);

      double lastMouseX_ = 0.0;
      double lastMouseY_ = 0.0;

      bool mouseInitialized_ = false;

  private:
      VulkanDevice *device_ = nullptr;
      Swapchain *swapchain_ = nullptr;
      ResourceManager *resourceManager_ = nullptr;

      std::vector<MeshInstance> meshInstances_;
      std::vector<FrameContext> frames_;

      CommandContext graphicsCommands_;

      VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
      VkPipeline graphicsPipeline_ = VK_NULL_HANDLE;

      std::uint32_t currentFrame_ = 0;

      bool initialized_ = false;

      void createGraphicsPipeline();
      void destroyGraphicsPipeline();

      Camera camera_;

      VkFormat findDepthFormat() const;

      std::vector<Image> depthImages_;

      VkFormat depthFormat_ = VK_FORMAT_UNDEFINED;

      std::uint64_t nextSubmissionSerial_ = 0;
   };

} // namespace orbital
