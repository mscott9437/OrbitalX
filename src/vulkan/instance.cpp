#include "vulkan/instance.hpp"

#include "app/window.hpp"

#include <GLFW/glfw3.h>

#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace orbital {

   namespace {

      constexpr const char *validationLayer = "VK_LAYER_KHRONOS_validation";

      constexpr std::uint32_t targetApiVersion = VK_API_VERSION_1_4;

      VkResult createDebugUtilsMessenger(VkInstance instance,
         const VkDebugUtilsMessengerCreateInfoEXT *info, const VkAllocationCallbacks *allocator,
         VkDebugUtilsMessengerEXT *messenger)
      {
         const auto function = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));

         if (function == nullptr)
         {
            return VK_ERROR_EXTENSION_NOT_PRESENT;
         }

         return function(instance, info, allocator, messenger);
      }

      void destroyDebugUtilsMessenger(VkInstance instance, VkDebugUtilsMessengerEXT messenger,
         const VkAllocationCallbacks *allocator)
      {
         const auto function = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));

         if (function != nullptr)
         {
            function(instance, messenger, allocator);
         }
      }

   } // namespace

   VulkanInstance::~VulkanInstance()
   {
      destroy();
   }

   void VulkanInstance::create(const EngineConfig::Renderer &config, const Window &window)
   {
      if (instance_ != VK_NULL_HANDLE)
      {
         return;
      }

      validationEnabled_ = config.validation;

      if (validationEnabled_ && !checkValidationLayerSupport())
      {
         throw std::runtime_error("Validation layers requested but unavailable");
      }

      createInstance(window);

      if (validationEnabled_)
      {
         setupDebugMessenger();
      }
   }

   void VulkanInstance::destroy()
   {
      if (instance_ == VK_NULL_HANDLE)
      {
         return;
      }

      if (debugMessenger_ != VK_NULL_HANDLE)
      {
         destroyDebugUtilsMessenger(instance_, debugMessenger_, nullptr);

         debugMessenger_ = VK_NULL_HANDLE;
      }

      vkDestroyInstance(instance_, nullptr);

      instance_ = VK_NULL_HANDLE;
   }

   VkInstance VulkanInstance::handle() const
   {
      return instance_;
   }

   void VulkanInstance::createInstance(const Window &window)
   {
      VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};

      appInfo.pApplicationName = "OrbitalOps";
      appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
      appInfo.pEngineName = "OrbitalOps Engine";
      appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
      appInfo.apiVersion = targetApiVersion;

      const auto extensions = requiredExtensions();

      // Keep the layer-name array alive until vkCreateInstance returns.
      const char *enabledLayers[] = {validationLayer};

      VkInstanceCreateInfo createInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};

      createInfo.pApplicationInfo = &appInfo;

      createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());

      createInfo.ppEnabledExtensionNames = extensions.data();
      createInfo.enabledLayerCount = 0;
      createInfo.ppEnabledLayerNames = nullptr;

      VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{
         VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};

      if (validationEnabled_)
      {
         createInfo.enabledLayerCount = 1;
         createInfo.ppEnabledLayerNames = enabledLayers;

         populateDebugMessengerCreateInfo(debugCreateInfo);

         createInfo.pNext = &debugCreateInfo;
      }

      if (vkCreateInstance(&createInfo, nullptr, &instance_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create Vulkan instance");
      }
   }

   void VulkanInstance::setupDebugMessenger()
   {
      VkDebugUtilsMessengerCreateInfoEXT createInfo{
         VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};

      populateDebugMessengerCreateInfo(createInfo);

      if (createDebugUtilsMessenger(instance_, &createInfo, nullptr, &debugMessenger_) !=
         VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create Vulkan debug messenger");
      }
   }

   bool VulkanInstance::checkValidationLayerSupport() const
   {
      std::uint32_t layerCount = 0;

      if (vkEnumerateInstanceLayerProperties(&layerCount, nullptr) != VK_SUCCESS)
      {
         return false;
      }

      std::vector<VkLayerProperties> availableLayers(layerCount);

      if (vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data()) != VK_SUCCESS)
      {
         return false;
      }

      for (const auto &layer : availableLayers)
      {
         if (std::strcmp(validationLayer, layer.layerName) == 0)
         {
            return true;
         }
      }

      return false;
   }

   std::vector<const char *> VulkanInstance::requiredExtensions() const
   {
      std::uint32_t glfwExtensionCount = 0;

      const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

      if (glfwExtensions == nullptr)
      {
         throw std::runtime_error("GLFW did not provide Vulkan extensions");
      }

      std::vector<const char *> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

      if (validationEnabled_)
      {
         extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
      }

      return extensions;
   }

   void VulkanInstance::populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT &info)
   {
      info = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};

      info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
         VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;

      info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
         VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
         VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;

      info.pfnUserCallback = debugCallback;
   }

   VKAPI_ATTR VkBool32 VKAPI_CALL VulkanInstance::debugCallback(
      VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
      VkDebugUtilsMessageTypeFlagsEXT messageType,
      const VkDebugUtilsMessengerCallbackDataEXT *callbackData, void *)
   {
      const char *severity = "INFO";

      if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
      {
         severity = "ERROR";
      }
      else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
      {
         severity = "WARNING";
      }

      std::cerr << "[Vulkan][" << severity << "] " << callbackData->pMessage << '\n';

      return VK_FALSE;
   }

} // namespace orbital
