#include "main.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

namespace orbital {

   Application::Application(const EngineConfig &config) : config_(config) {}

   Application::~Application() = default;

   void Application::windowFocusCallback(GLFWwindow *window, int focused)
   {
      if (focused == GLFW_FALSE)
      {
         auto *application = static_cast<Application *>(glfwGetWindowUserPointer(window));

         if (application != nullptr)
         {
            application->mouseCaptured_ = false;
         }

         glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
      }
   }

   void Application::run()
   {
      window_.create(config_.window);

      glfwSetWindowUserPointer(window_.handle(), this);

      glfwSetWindowFocusCallback(window_.handle(), windowFocusCallback);

      glfwSetInputMode(window_.handle(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);

      instance_.create(config_.renderer, window_);

      surface_.create(instance_.handle(), window_);

      device_.initialize(instance_.handle(), surface_.handle(),
         {.graphics = true,
            .presentation = true,
            .samplerAnisotropy = true,
            .dynamicRendering = true,
            .synchronization2 = true,
            .rayQuery = config_.renderer.rayTracing,
            .accelerationStructure = config_.renderer.rayTracing});

      swapchain_.create(
         device_, surface_.handle(), window_.width(), window_.height(), config_.renderer.vsync);

      resourceManager_.initialize(device_);

      renderer_.initialize(device_, swapchain_, resourceManager_, config_.renderer.framesInFlight);

      double previousTime = glfwGetTime();
      bool escapeWasDown = false;

      using Clock = std::chrono::steady_clock;

      constexpr auto targetFrameDuration =
         std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / 60.0));

      auto nextFrameTime = Clock::now();

      while (!window_.shouldClose())
      {
         window_.pollEvents();

         const bool escapeDown = glfwGetKey(window_.handle(), GLFW_KEY_ESCAPE) == GLFW_PRESS;

         const bool escapeJustPressed = escapeDown && !escapeWasDown;

         escapeWasDown = escapeDown;

         if (escapeJustPressed)
         {
            if (mouseCaptured_)
            {
               mouseCaptured_ = false;

               glfwSetInputMode(window_.handle(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            }
            else
            {
               glfwSetWindowShouldClose(window_.handle(), GLFW_TRUE);
            }
         }
         else if (!mouseCaptured_ &&
            glfwGetWindowAttrib(window_.handle(), GLFW_FOCUSED) == GLFW_TRUE &&
            glfwGetMouseButton(window_.handle(), GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
         {
            glfwSetInputMode(window_.handle(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);

            mouseCaptured_ = true;
         }

         const double currentTime = glfwGetTime();

         const float rawDeltaTime = static_cast<float>(currentTime - previousTime);

         previousTime = currentTime;

         // Prevent large camera jumps after window-system stalls.
         const float deltaTime = std::clamp(rawDeltaTime, 0.0f, 0.05f);

         renderer_.updateCamera(window_.handle(), deltaTime, mouseCaptured_);

         const bool needsRecreation = renderer_.render();

         if (needsRecreation)
         {
            renderer_.recreateSwapchain(
               surface_.handle(), window_.handle(), config_.renderer.vsync);
         }

         // Limit application rendering to approximately 60 FPS
         nextFrameTime += targetFrameDuration;

         // sleep_until() can occasionally wake slightly later than its target, and combining a 60
         // FPS cap with VSync on a 120 Hz or 144 Hz display can produce uneven frame pacing
         std::this_thread::sleep_until(nextFrameTime);

         if (Clock::now() > nextFrameTime)
         {
            nextFrameTime = Clock::now();
         }
      }

      renderer_.shutdown();
      resourceManager_.shutdown();

      swapchain_.destroy(device_.logicalDevice());

      device_.shutdown();

      surface_.destroy(instance_.handle());

      instance_.destroy();
      window_.destroy();
   }

} // namespace orbital
