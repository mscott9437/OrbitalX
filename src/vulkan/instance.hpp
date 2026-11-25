#pragma once

#include "app/application.hpp"

#include <vulkan/vulkan.h>

#include <vector>

namespace orbital {

   class Window;

   class VulkanInstance
   {
  public:
      VulkanInstance() = default;
      ~VulkanInstance();

      VulkanInstance(const VulkanInstance &) = delete;

      VulkanInstance &operator=(const VulkanInstance &) = delete;

      void create(const EngineConfig::Renderer &config, const Window &window);

      void destroy();

      VkInstance handle() const;

  private:
      bool validationEnabled_ = false;

      VkInstance instance_ = VK_NULL_HANDLE;
      VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;

      void createInstance(const Window &window);
      void setupDebugMessenger();

      bool checkValidationLayerSupport() const;

      std::vector<const char *> requiredExtensions() const;

      static void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT &info);

      static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
         VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
         VkDebugUtilsMessageTypeFlagsEXT messageType,
         const VkDebugUtilsMessengerCallbackDataEXT *callbackData, void *userData);
   };

} // namespace orbital
