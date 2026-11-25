#include "app/window.hpp"

#include <stdexcept>

namespace orbital {

   Window::~Window()
   {
      destroy();
   }

   void Window::create(const EngineConfig::Window &config)
   {
      if (handle_ != nullptr)
      {
         return;
      }

      if (!glfwInit())
      {
         throw std::runtime_error("Failed to initialize GLFW");
      }

      glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

      glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

      handle_ = glfwCreateWindow(static_cast<int>(config.width), static_cast<int>(config.height),
         "OrbitalOps", nullptr, nullptr);

      if (handle_ == nullptr)
      {
         glfwTerminate();

         throw std::runtime_error("Failed to create GLFW window");
      }

      width_ = config.width;
      height_ = config.height;
   }

   void Window::destroy()
   {
      if (handle_ != nullptr)
      {
         glfwDestroyWindow(handle_);
         handle_ = nullptr;
      }

      glfwTerminate();
   }

   void Window::pollEvents() const
   {
      glfwPollEvents();
   }

   bool Window::shouldClose() const
   {
      return glfwWindowShouldClose(handle_);
   }

   GLFWwindow *Window::handle() const
   {
      return handle_;
   }

   std::uint32_t Window::width() const
   {
      return width_;
   }

   std::uint32_t Window::height() const
   {
      return height_;
   }

} // namespace orbital
