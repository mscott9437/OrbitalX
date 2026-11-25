#pragma once

#include "app/application.hpp"

#include <GLFW/glfw3.h>

#include <cstdint>

namespace orbital {

   class Window
   {
  public:
      Window() = default;
      ~Window();

      Window(const Window &) = delete;
      Window &operator=(const Window &) = delete;

      void create(const EngineConfig::Window &config);
      void destroy();

      void pollEvents() const;
      bool shouldClose() const;

      GLFWwindow *handle() const;

      std::uint32_t width() const;
      std::uint32_t height() const;

  private:
      GLFWwindow *handle_ = nullptr;

      std::uint32_t width_ = 0;
      std::uint32_t height_ = 0;
   };

} // namespace orbital
