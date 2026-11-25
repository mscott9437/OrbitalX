#pragma once

#include "app/application.hpp"
#include "app/window.hpp"

#include "vulkan/instance.hpp"
#include "vulkan/surface.hpp"
#include "vulkan/device.hpp"
#include "vulkan/swapchain.hpp"
#include "vulkan/resource_manager.hpp"
#include "vulkan/renderer.hpp"

namespace orbital {

   class Application
   {
  public:
      explicit Application(const EngineConfig &config = {});

      ~Application();

      Application(const Application &) = delete;
      Application &operator=(const Application &) = delete;

      void run();
      bool mouseCaptured_ = true;

  private:
      EngineConfig config_;
      Window window_;

      VulkanInstance instance_;
      VulkanSurface surface_;
      VulkanDevice device_;
      Swapchain swapchain_;

      Renderer renderer_;
      ResourceManager resourceManager_;

      static void windowFocusCallback(GLFWwindow *window, int focused);
   };

} // namespace orbital
