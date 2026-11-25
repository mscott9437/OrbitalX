#pragma once

#include <cstdint>

namespace orbital {

   struct EngineConfig
   {
      struct Window
      {
         std::uint32_t width = 1920;
         std::uint32_t height = 1080;
      };

      struct Renderer
      {
         bool validation = true;
         bool vsync = true;
         bool rayTracing = false;

         std::uint32_t framesInFlight = 3;
      };

      Window window;
      Renderer renderer;
   };

} // namespace orbital
