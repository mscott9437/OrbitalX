#include "vulkan/swapchain.hpp"

#include "vulkan/device.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orbital {

   namespace {

      struct SwapchainSupport
      {
         VkSurfaceCapabilitiesKHR capabilities{};

         std::vector<VkSurfaceFormatKHR> formats;
         std::vector<VkPresentModeKHR> presentModes;
      };

      SwapchainSupport querySwapchainSupport(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface)
      {
         SwapchainSupport support;

         if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
                physicalDevice, surface, &support.capabilities) != VK_SUCCESS)
         {
            throw std::runtime_error("Failed to query Vulkan surface capabilities");
         }

         std::uint32_t formatCount = 0;

         if (vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr) !=
            VK_SUCCESS)
         {
            throw std::runtime_error("Failed to query Vulkan surface formats");
         }

         if (formatCount != 0)
         {
            support.formats.resize(formatCount);

            if (vkGetPhysicalDeviceSurfaceFormatsKHR(
                   physicalDevice, surface, &formatCount, support.formats.data()) != VK_SUCCESS)
            {
               throw std::runtime_error("Failed to enumerate Vulkan surface formats");
            }
         }

         std::uint32_t presentModeCount = 0;

         if (vkGetPhysicalDeviceSurfacePresentModesKHR(
                physicalDevice, surface, &presentModeCount, nullptr) != VK_SUCCESS)
         {
            throw std::runtime_error("Failed to query Vulkan present modes");
         }

         if (presentModeCount != 0)
         {
            support.presentModes.resize(presentModeCount);

            if (vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface,
                   &presentModeCount, support.presentModes.data()) != VK_SUCCESS)
            {
               throw std::runtime_error("Failed to enumerate Vulkan present modes");
            }
         }

         return support;
      }

      VkSurfaceFormatKHR chooseSurfaceFormat(const std::vector<VkSurfaceFormatKHR> &formats)
      {
         for (const auto &format : formats)
         {
            if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
               format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            {
               return format;
            }
         }

         if (formats.empty())
         {
            throw std::runtime_error("No Vulkan surface formats are available");
         }

         return formats.front();
      }

      VkPresentModeKHR choosePresentMode(const std::vector<VkPresentModeKHR> &modes, bool vsync)
      {
         if (!vsync)
         {
            for (const auto mode : modes)
            {
               if (mode == VK_PRESENT_MODE_MAILBOX_KHR)
               {
                  return mode;
               }
            }

            for (const auto mode : modes)
            {
               if (mode == VK_PRESENT_MODE_IMMEDIATE_KHR)
               {
                  return mode;
               }
            }
         }

         return VK_PRESENT_MODE_FIFO_KHR;
      }

      VkExtent2D chooseExtent(
         const VkSurfaceCapabilitiesKHR &capabilities, std::uint32_t width, std::uint32_t height)
      {
         if (capabilities.currentExtent.width != std::numeric_limits<std::uint32_t>::max())
         {
            return capabilities.currentExtent;
         }

         VkExtent2D extent{width, height};

         extent.width = std::clamp(
            extent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);

         extent.height = std::clamp(
            extent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

         return extent;
      }

      std::uint32_t chooseImageCount(const VkSurfaceCapabilitiesKHR &capabilities)
      {
         std::uint32_t imageCount = capabilities.minImageCount + 1;

         if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount)
         {
            imageCount = capabilities.maxImageCount;
         }

         return imageCount;
      }

   } // namespace

   Swapchain::~Swapchain() = default;

   void Swapchain::create(VulkanDevice &device, VkSurfaceKHR surface, std::uint32_t width,
      std::uint32_t height, bool vsync)
   {
      if (swapchain_ != VK_NULL_HANDLE)
      {
         return;
      }

      const SwapchainSupport support = querySwapchainSupport(device.physicalDevice(), surface);

      if (support.formats.empty())
      {
         throw std::runtime_error("Surface has no supported formats");
      }

      if (support.presentModes.empty())
      {
         throw std::runtime_error("Surface has no supported present modes");
      }

      const VkSurfaceFormatKHR surfaceFormat = chooseSurfaceFormat(support.formats);

      const VkPresentModeKHR presentMode = choosePresentMode(support.presentModes, vsync);

      const VkExtent2D extent = chooseExtent(support.capabilities, width, height);

      const std::uint32_t imageCount = chooseImageCount(support.capabilities);

      const VkImageUsageFlags requiredUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

      if ((requiredUsage & ~support.capabilities.supportedUsageFlags) != 0)
      {
         throw std::runtime_error("Surface does not support required swapchain image usage");
      }

      VkSwapchainCreateInfoKHR createInfo{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};

      createInfo.surface = surface;
      createInfo.minImageCount = imageCount;
      createInfo.imageFormat = surfaceFormat.format;
      createInfo.imageColorSpace = surfaceFormat.colorSpace;
      createInfo.imageExtent = extent;
      createInfo.imageArrayLayers = 1;
      createInfo.imageUsage = requiredUsage;

      const std::uint32_t graphicsFamily = device.graphicsQueueFamily();
      const std::uint32_t presentFamily = device.presentQueueFamily();

      const std::uint32_t queueFamilies[] = {graphicsFamily, presentFamily};

      if (graphicsFamily == presentFamily)
      {
         createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
      }
      else
      {
         createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;

         createInfo.queueFamilyIndexCount = 2;
         createInfo.pQueueFamilyIndices = queueFamilies;
      }

      createInfo.preTransform = support.capabilities.currentTransform;

      if (support.capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
      {
         createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
      }
      else if (support.capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR)
      {
         createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
      }
      else
      {
         throw std::runtime_error("Surface does not support a usable composite alpha mode");
      }

      createInfo.presentMode = presentMode;
      createInfo.clipped = VK_TRUE;
      createInfo.oldSwapchain = VK_NULL_HANDLE;

      if (vkCreateSwapchainKHR(device.logicalDevice(), &createInfo, nullptr, &swapchain_) !=
         VK_SUCCESS)
      {
         throw std::runtime_error("Failed to create Vulkan swapchain");
      }

      imageFormat_ = surfaceFormat.format;
      extent_ = extent;

      std::uint32_t actualImageCount = 0;

      if (vkGetSwapchainImagesKHR(device.logicalDevice(), swapchain_, &actualImageCount, nullptr) !=
         VK_SUCCESS)
      {
         cleanup(device.logicalDevice());

         throw std::runtime_error("Failed to query swapchain images");
      }

      images_.resize(actualImageCount);

      if (vkGetSwapchainImagesKHR(
             device.logicalDevice(), swapchain_, &actualImageCount, images_.data()) != VK_SUCCESS)
      {
         cleanup(device.logicalDevice());

         throw std::runtime_error("Failed to retrieve swapchain images");
      }

      imageViews_.resize(images_.size(), VK_NULL_HANDLE);

      for (std::size_t i = 0; i < images_.size(); ++i)
      {
         VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};

         viewInfo.image = images_[i];

         viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
         viewInfo.format = imageFormat_;

         viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;

         viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;

         viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;

         viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

         viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

         viewInfo.subresourceRange.baseMipLevel = 0;
         viewInfo.subresourceRange.levelCount = 1;
         viewInfo.subresourceRange.baseArrayLayer = 0;
         viewInfo.subresourceRange.layerCount = 1;

         if (vkCreateImageView(device.logicalDevice(), &viewInfo, nullptr, &imageViews_[i]) !=
            VK_SUCCESS)
         {
            cleanup(device.logicalDevice());

            throw std::runtime_error("Failed to create swapchain image view");
         }
      }

      renderFinishedSemaphores_.resize(images_.size(), VK_NULL_HANDLE);

      VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};

      for (std::size_t i = 0; i < renderFinishedSemaphores_.size(); ++i)
      {
         if (vkCreateSemaphore(device.logicalDevice(), &semaphoreInfo, nullptr,
                &renderFinishedSemaphores_[i]) != VK_SUCCESS)
         {
            cleanup(device.logicalDevice());

            throw std::runtime_error("Failed to create swapchain render-finished semaphore");
         }
      }
   }

   void Swapchain::destroy(VkDevice device)
   {
      cleanup(device);
   }

   void Swapchain::recreate(VulkanDevice &device, VkSurfaceKHR surface, std::uint32_t width,
      std::uint32_t height, bool vsync)
   {
      cleanup(device.logicalDevice());

      create(device, surface, width, height, vsync);
   }

   void Swapchain::cleanup(VkDevice device)
   {
      if (device == VK_NULL_HANDLE)
      {
         return;
      }

      for (VkImageView imageView : imageViews_)
      {
         if (imageView != VK_NULL_HANDLE)
         {
            vkDestroyImageView(device, imageView, nullptr);
         }
      }

      for (VkSemaphore semaphore : renderFinishedSemaphores_)
      {
         if (semaphore != VK_NULL_HANDLE)
         {
            vkDestroySemaphore(device, semaphore, nullptr);
         }
      }

      renderFinishedSemaphores_.clear();

      imageViews_.clear();
      images_.clear();

      if (swapchain_ != VK_NULL_HANDLE)
      {
         vkDestroySwapchainKHR(device, swapchain_, nullptr);

         swapchain_ = VK_NULL_HANDLE;
      }

      imageFormat_ = VK_FORMAT_UNDEFINED;

      extent_ = {};
   }

   VkSwapchainKHR Swapchain::handle() const
   {
      return swapchain_;
   }

   VkFormat Swapchain::imageFormat() const
   {
      return imageFormat_;
   }

   VkExtent2D Swapchain::extent() const
   {
      return extent_;
   }

   const std::vector<VkImage> &Swapchain::images() const
   {
      return images_;
   }

   const std::vector<VkImageView> &Swapchain::imageViews() const
   {
      return imageViews_;
   }

   const std::vector<VkSemaphore> &Swapchain::renderFinishedSemaphores() const
   {
      return renderFinishedSemaphores_;
   }

} // namespace orbital
