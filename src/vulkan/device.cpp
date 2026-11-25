#include "vulkan/device.hpp"

#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace orbital {

   namespace {

      struct QueueFamilyIndices
      {
         std::optional<std::uint32_t> graphics;
         std::optional<std::uint32_t> present;
         std::optional<std::uint32_t> compute;
         std::optional<std::uint32_t> transfer;

         bool complete() const
         {
            return graphics.has_value() && present.has_value() && compute.has_value() &&
               transfer.has_value();
         }
      };

      QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface)
      {
         QueueFamilyIndices indices;

         std::uint32_t queueFamilyCount = 0;

         vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

         std::vector<VkQueueFamilyProperties> families(queueFamilyCount);

         vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, families.data());

         for (std::uint32_t i = 0; i < queueFamilyCount; ++i)
         {
            const auto &family = families[i];

            if (family.queueCount == 0)
            {
               continue;
            }

            if (family.queueFlags & VK_QUEUE_GRAPHICS_BIT)
            {
               if (!indices.graphics.has_value())
               {
                  indices.graphics = i;
               }
            }

            if (family.queueFlags & VK_QUEUE_COMPUTE_BIT)
            {
               if (!indices.compute.has_value() && !(family.queueFlags & VK_QUEUE_GRAPHICS_BIT))
               {
                  indices.compute = i;
               }
            }

            if (family.queueFlags & VK_QUEUE_TRANSFER_BIT)
            {
               if (!indices.transfer.has_value() && !(family.queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
                  !(family.queueFlags & VK_QUEUE_COMPUTE_BIT))
               {
                  indices.transfer = i;
               }
            }

            VkBool32 presentSupport = VK_FALSE;

            if (vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport) !=
               VK_SUCCESS)
            {
               continue;
            }

            if (presentSupport)
            {
               if (!indices.present.has_value())
               {
                  indices.present = i;
               }
            }
         }

         // Fall back to graphics for compute/transfer when
         // dedicated queues aren't available.
         if (!indices.compute.has_value())
         {
            indices.compute = indices.graphics;
         }

         if (!indices.transfer.has_value())
         {
            indices.transfer = indices.compute;
         }

         return indices;
      }

      bool checkDeviceExtensions(VkPhysicalDevice device)
      {
         std::uint32_t extensionCount = 0;

         vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

         std::vector<VkExtensionProperties> available(extensionCount);

         vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, available.data());

         std::set<std::string> required = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

         for (const auto &extension : available)
         {
            required.erase(extension.extensionName);
         }

         return required.empty();
      }

      bool checkRayTracingExtensions(VkPhysicalDevice device)
      {
         std::uint32_t extensionCount = 0;

         vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

         std::vector<VkExtensionProperties> available(extensionCount);

         vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, available.data());

         bool accelerationStructure = false;
         bool rayQuery = false;

         for (const auto &extension : available)
         {
            if (std::string_view(extension.extensionName) ==
               VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)
            {
               accelerationStructure = true;
            }

            if (std::string_view(extension.extensionName) == VK_KHR_RAY_QUERY_EXTENSION_NAME)
            {
               rayQuery = true;
            }
         }

         return accelerationStructure && rayQuery;
      }

      bool isDeviceSuitable(
         VkPhysicalDevice device, VkSurfaceKHR surface, const DeviceRequirements &requirements)
      {
         const QueueFamilyIndices indices = findQueueFamilies(device, surface);

         if (requirements.graphics && !indices.graphics.has_value())
         {
            return false;
         }

         if (requirements.presentation && !indices.present.has_value())
         {
            return false;
         }

         if (!checkDeviceExtensions(device))
         {
            return false;
         }

         VkPhysicalDeviceFeatures supportedFeatures{};

         vkGetPhysicalDeviceFeatures(device, &supportedFeatures);

         if (requirements.samplerAnisotropy && !supportedFeatures.samplerAnisotropy)
         {
            return false;
         }

         if (requirements.rayQuery && requirements.accelerationStructure &&
            !checkRayTracingExtensions(device))
         {
            return false;
         }

         VkPhysicalDeviceDynamicRenderingFeatures dynamicRenderingFeatures{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};

         VkPhysicalDeviceSynchronization2Features synchronization2Features{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES};

         dynamicRenderingFeatures.pNext = &synchronization2Features;

         VkPhysicalDeviceFeatures2 supportedFeatures2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};

         supportedFeatures2.pNext = &dynamicRenderingFeatures;

         vkGetPhysicalDeviceFeatures2(device, &supportedFeatures2);

         if (requirements.dynamicRendering && !dynamicRenderingFeatures.dynamicRendering)
         {
            return false;
         }

         if (requirements.synchronization2 && !synchronization2Features.synchronization2)
         {
            return false;
         }

         return true;
      }

   } // namespace

   void VulkanDevice::initialize(
      VkInstance instance, VkSurfaceKHR surface, const DeviceRequirements &requirements)
   {
      std::uint32_t deviceCount = 0;

      if (vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr) != VK_SUCCESS ||
         deviceCount == 0)
      {
         throw std::runtime_error("Failed to find Vulkan physical devices");
      }

      std::vector<VkPhysicalDevice> devices(deviceCount);

      if (vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data()) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to enumerate Vulkan physical devices");
      }

      for (VkPhysicalDevice candidate : devices)
      {
         if (isDeviceSuitable(candidate, surface, requirements))
         {
            physicalDevice_ = candidate;
            break;
         }
      }

      if (physicalDevice_ == VK_NULL_HANDLE)
      {
         throw std::runtime_error("Could not find a suitable Vulkan GPU");
      }

      vkGetPhysicalDeviceProperties(physicalDevice_, &properties_);

      const QueueFamilyIndices indices = findQueueFamilies(physicalDevice_, surface);

      graphicsQueueFamily_ = indices.graphics.value();
      computeQueueFamily_ = indices.compute.value();
      transferQueueFamily_ = indices.transfer.value();
      presentQueueFamily_ = indices.present.value();

      std::set<std::uint32_t> uniqueFamilies = {
         graphicsQueueFamily_, presentQueueFamily_, computeQueueFamily_, transferQueueFamily_};

      constexpr float queuePriority = 1.0f;

      std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

      for (std::uint32_t family : uniqueFamilies)
      {
         VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};

         queueInfo.queueFamilyIndex = family;
         queueInfo.queueCount = 1;
         queueInfo.pQueuePriorities = &queuePriority;

         queueCreateInfos.push_back(queueInfo);
      }

      VkPhysicalDeviceFeatures features{};

      features.samplerAnisotropy = requirements.samplerAnisotropy ? VK_TRUE : VK_FALSE;

      VkPhysicalDeviceDynamicRenderingFeatures dynamicRenderingFeatures{
         VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};

      dynamicRenderingFeatures.dynamicRendering =
         requirements.dynamicRendering ? VK_TRUE : VK_FALSE;

      VkPhysicalDeviceSynchronization2Features synchronization2Features{
         VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES};

      synchronization2Features.synchronization2 =
         requirements.synchronization2 ? VK_TRUE : VK_FALSE;

      dynamicRenderingFeatures.pNext = &synchronization2Features;

      std::vector<const char *> extensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

      if (requirements.rayQuery && requirements.accelerationStructure)
      {
         extensions.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);

         extensions.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);

         extensions.push_back(VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME);

         extensions.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
      }

      VkDeviceCreateInfo createInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};

      createInfo.pNext = &dynamicRenderingFeatures;

      createInfo.queueCreateInfoCount = static_cast<std::uint32_t>(queueCreateInfos.size());

      createInfo.pQueueCreateInfos = queueCreateInfos.data();
      createInfo.pEnabledFeatures = &features;

      createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());

      createInfo.ppEnabledExtensionNames = extensions.data();

      if (vkCreateDevice(physicalDevice_, &createInfo, nullptr, &device_) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create Vulkan logical device");
      }

      vkGetDeviceQueue(device_, graphicsQueueFamily_, 0, &graphicsQueue_);

      vkGetDeviceQueue(device_, presentQueueFamily_, 0, &presentQueue_);

      vkGetDeviceQueue(device_, computeQueueFamily_, 0, &computeQueue_);

      vkGetDeviceQueue(device_, transferQueueFamily_, 0, &transferQueue_);

      allocator_.initialize(instance, physicalDevice_, device_, VK_API_VERSION_1_4);
   }

   void VulkanDevice::shutdown()
   {
      if (device_ != VK_NULL_HANDLE)
      {
         vkDeviceWaitIdle(device_);

         // All buffers and images must be destroyed before this point.
         allocator_.destroy();

         vkDestroyDevice(device_, nullptr);

         device_ = VK_NULL_HANDLE;
      }

      physicalDevice_ = VK_NULL_HANDLE;

      graphicsQueue_ = VK_NULL_HANDLE;
      presentQueue_ = VK_NULL_HANDLE;
      computeQueue_ = VK_NULL_HANDLE;
      transferQueue_ = VK_NULL_HANDLE;

      graphicsQueueFamily_ = UINT32_MAX;
      computeQueueFamily_ = UINT32_MAX;
      transferQueueFamily_ = UINT32_MAX;
      presentQueueFamily_ = UINT32_MAX;
   }

   VulkanDevice::~VulkanDevice()
   {
      shutdown();
   }

   VkPhysicalDevice VulkanDevice::physicalDevice() const
   {
      return physicalDevice_;
   }

   VkDevice VulkanDevice::logicalDevice() const
   {
      return device_;
   }

   VkQueue VulkanDevice::graphicsQueue() const
   {
      return graphicsQueue_;
   }

   VkQueue VulkanDevice::presentQueue() const
   {
      return presentQueue_;
   }

   VkQueue VulkanDevice::computeQueue() const
   {
      return computeQueue_;
   }

   VkQueue VulkanDevice::transferQueue() const
   {
      return transferQueue_;
   }

   std::uint32_t VulkanDevice::graphicsQueueFamily() const
   {
      return graphicsQueueFamily_;
   }

   std::uint32_t VulkanDevice::computeQueueFamily() const
   {
      return computeQueueFamily_;
   }

   std::uint32_t VulkanDevice::transferQueueFamily() const
   {
      return transferQueueFamily_;
   }

   std::uint32_t VulkanDevice::presentQueueFamily() const
   {
      return presentQueueFamily_;
   }

   const VkPhysicalDeviceProperties &VulkanDevice::properties() const
   {
      return properties_;
   }

   VmaAllocator VulkanDevice::allocator() const
   {
      return allocator_.handle();
   }

} // namespace orbital
