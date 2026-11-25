#include "vulkan/renderer.hpp"

#include "vulkan/device.hpp"
#include "vulkan/swapchain.hpp"

#include "vulkan/command.hpp"
#include "vulkan/resource_manager.hpp"
#include "vulkan/vertex.hpp"
#include "vulkan/mesh.hpp"

#include <array>
#include <cstdint>
#include <stdexcept>
#include <fstream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <limits>

namespace orbital {

   namespace {

      std::vector<char> readShaderFile(const char *path)
      {
         std::ifstream file(path, std::ios::ate | std::ios::binary);

         if (!file)
         {
            throw std::runtime_error("Failed to open shader file");
         }

         const std::streamsize size = file.tellg();

         if (size <= 0)
         {
            throw std::runtime_error("Shader file is empty");
         }

         std::vector<char> code(static_cast<std::size_t>(size));

         file.seekg(0);

         file.read(code.data(), size);

         if (!file)
         {
            throw std::runtime_error("Failed to read shader file");
         }

         return code;
      }

      VkShaderModule createShaderModule(VkDevice device, const std::vector<char> &code)
      {
         if (code.size() % sizeof(std::uint32_t) != 0)
         {
            throw std::runtime_error("SPIR-V shader code has invalid size");
         }

         VkShaderModuleCreateInfo createInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};

         createInfo.codeSize = code.size();

         createInfo.pCode = reinterpret_cast<const std::uint32_t *>(code.data());

         VkShaderModule shaderModule = VK_NULL_HANDLE;

         if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS)
         {
            throw std::runtime_error("Failed to create shader module");
         }

         return shaderModule;
      }

   } // namespace

   Renderer::~Renderer()
   {
      shutdown();
   }

   void Renderer::createGraphicsPipeline()
   {
      VkDevice device = device_->logicalDevice();

      const auto vertexCode = readShaderFile(ORBITALOPS_SHADER_DIR "/raster/mesh.vert.spv");

      const auto fragmentCode = readShaderFile(ORBITALOPS_SHADER_DIR "/raster/mesh.frag.spv");

      VkShaderModule vertexShader = createShaderModule(device, vertexCode);

      VkShaderModule fragmentShader = VK_NULL_HANDLE;

      try
      {
         fragmentShader = createShaderModule(device, fragmentCode);
      } catch (...)
      {
         vkDestroyShaderModule(device, vertexShader, nullptr);

         throw;
      }

      VkPipelineShaderStageCreateInfo shaderStages[2]{};

      shaderStages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;

      shaderStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
      shaderStages[0].module = vertexShader;
      shaderStages[0].pName = "main";

      shaderStages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;

      shaderStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
      shaderStages[1].module = fragmentShader;

      shaderStages[1].pName = "main";

      VkVertexInputBindingDescription binding = Vertex::bindingDescription();

      auto attributes = Vertex::attributeDescriptions();

      VkPipelineVertexInputStateCreateInfo vertexInput{
         VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};

      vertexInput.vertexBindingDescriptionCount = 1;
      vertexInput.pVertexBindingDescriptions = &binding;

      vertexInput.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size());

      vertexInput.pVertexAttributeDescriptions = attributes.data();

      VkPipelineInputAssemblyStateCreateInfo inputAssembly{
         VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};

      inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
      inputAssembly.primitiveRestartEnable = VK_FALSE;

      VkPipelineViewportStateCreateInfo viewportState{
         VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};

      viewportState.viewportCount = 1;
      viewportState.scissorCount = 1;

      VkPipelineRasterizationStateCreateInfo rasterization{
         VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};

      rasterization.depthClampEnable = VK_FALSE;
      rasterization.rasterizerDiscardEnable = VK_FALSE;
      rasterization.polygonMode = VK_POLYGON_MODE_FILL;

      rasterization.lineWidth = 1.0f;

      rasterization.cullMode = VK_CULL_MODE_NONE;
      rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

      VkPipelineMultisampleStateCreateInfo multisample{
         VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};

      multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

      VkPipelineDepthStencilStateCreateInfo depthStencil{
         VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};

      depthStencil.depthTestEnable = VK_TRUE;
      depthStencil.depthWriteEnable = VK_TRUE;
      depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
      depthStencil.depthBoundsTestEnable = VK_FALSE;

      depthStencil.stencilTestEnable = VK_FALSE;

      VkPipelineColorBlendAttachmentState colorBlendAttachment{};

      colorBlendAttachment.blendEnable = VK_FALSE;

      colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

      VkPipelineColorBlendStateCreateInfo colorBlend{
         VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};

      colorBlend.logicOpEnable = VK_FALSE;
      colorBlend.attachmentCount = 1;

      colorBlend.pAttachments = &colorBlendAttachment;

      VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};

      VkPipelineDynamicStateCreateInfo dynamicState{
         VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};

      dynamicState.dynamicStateCount = 2;
      dynamicState.pDynamicStates = dynamicStates;

      VkPipelineRenderingCreateInfo renderingInfo{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};

      const VkFormat colorFormat = swapchain_->imageFormat();

      renderingInfo.colorAttachmentCount = 1;
      renderingInfo.pColorAttachmentFormats = &colorFormat;
      renderingInfo.depthAttachmentFormat = depthFormat_;

      VkPushConstantRange pushConstantRange{};

      pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
      pushConstantRange.offset = 0;

      pushConstantRange.size = sizeof(MeshPushConstants);

      VkDescriptorSetLayout textureLayout = resourceManager_->textureDescriptorSetLayout();

      VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};

      layoutInfo.setLayoutCount = 1;
      layoutInfo.pSetLayouts = &textureLayout;

      layoutInfo.pushConstantRangeCount = 1;
      layoutInfo.pPushConstantRanges = &pushConstantRange;

      if (vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout_) != VK_SUCCESS)
      {
         vkDestroyShaderModule(device, fragmentShader, nullptr);

         vkDestroyShaderModule(device, vertexShader, nullptr);

         throw std::runtime_error("Failed to create graphics pipeline layout");
      }

      VkGraphicsPipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};

      pipelineInfo.pNext = &renderingInfo;
      pipelineInfo.stageCount = 2;
      pipelineInfo.pStages = shaderStages;

      pipelineInfo.pVertexInputState = &vertexInput;
      pipelineInfo.pInputAssemblyState = &inputAssembly;
      pipelineInfo.pViewportState = &viewportState;
      pipelineInfo.pRasterizationState = &rasterization;
      pipelineInfo.pMultisampleState = &multisample;
      pipelineInfo.pDepthStencilState = &depthStencil;
      pipelineInfo.pColorBlendState = &colorBlend;
      pipelineInfo.pDynamicState = &dynamicState;

      pipelineInfo.layout = pipelineLayout_;
      pipelineInfo.renderPass = VK_NULL_HANDLE;
      pipelineInfo.subpass = 0;

      if (vkCreateGraphicsPipelines(
             device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline_) != VK_SUCCESS)
      {
         vkDestroyPipelineLayout(device, pipelineLayout_, nullptr);

         pipelineLayout_ = VK_NULL_HANDLE;

         vkDestroyShaderModule(device, fragmentShader, nullptr);

         vkDestroyShaderModule(device, vertexShader, nullptr);

         throw std::runtime_error("Failed to create graphics pipeline");
      }

      vkDestroyShaderModule(device, fragmentShader, nullptr);

      vkDestroyShaderModule(device, vertexShader, nullptr);
   }

   void Renderer::destroyGraphicsPipeline()
   {
      if (device_ == nullptr)
      {
         return;
      }

      VkDevice device = device_->logicalDevice();

      if (graphicsPipeline_ != VK_NULL_HANDLE)
      {
         vkDestroyPipeline(device, graphicsPipeline_, nullptr);

         graphicsPipeline_ = VK_NULL_HANDLE;
      }

      if (pipelineLayout_ != VK_NULL_HANDLE)
      {
         vkDestroyPipelineLayout(device, pipelineLayout_, nullptr);

         pipelineLayout_ = VK_NULL_HANDLE;
      }
   }

   void Renderer::initialize(VulkanDevice &device, Swapchain &swapchain,
      ResourceManager &resourceManager, std::uint32_t framesInFlight)
   {
      if (initialized_)
      {
         return;
      }

      if (framesInFlight == 0)
      {
         throw std::runtime_error("Renderer requires at least one frame in flight");
      }

      device_ = &device;
      swapchain_ = &swapchain;
      resourceManager_ = &resourceManager;

      frames_.resize(framesInFlight);

      for (auto &frame : frames_)
      {
         frame.create(device_->logicalDevice(), device_->graphicsQueueFamily());
      }

      // ---------------------------------------------------------
      // Create a small procedural checker texture
      // ---------------------------------------------------------

      const std::array<std::uint8_t, 16> checkerPixels = {// Top-left: white
         255, 255, 255, 255,

         // Top-right: blue
         30, 80, 220, 255,

         // Bottom-left: blue
         30, 80, 220, 255,

         // Bottom-right: white
         255, 255, 255, 255};

      TextureHandle checkerTexture = resourceManager_->createTexture(
         "checker", checkerPixels.data(), checkerPixels.size(), {2, 2});

      // ---------------------------------------------------------
      // Create managed meshes
      // ---------------------------------------------------------

      const std::array<Vertex, 4> quadVertices = {
         {{{-0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
            {{0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
            {{0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
            {{-0.5f, 0.5f}, {1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}}}};

      const std::array<std::uint32_t, 6> quadIndices = {0, 1, 2, 2, 3, 0};

      MeshHandle quadMesh = resourceManager_->createMesh("quad", quadVertices.data(),
         sizeof(quadVertices), static_cast<std::uint32_t>(quadVertices.size()), quadIndices.data(),
         static_cast<std::uint32_t>(quadIndices.size()));

      const std::array<Vertex, 3> triangleVertices = {
         {{{-0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
            {{0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
            {{0.0f, 0.5f}, {0.0f, 0.0f, 1.0f}, {0.5f, 1.0f}}}};

      const std::array<std::uint32_t, 3> triangleIndices = {0, 1, 2};

      MeshHandle triangleMesh = resourceManager_->createMesh("triangle", triangleVertices.data(),
         sizeof(triangleVertices), static_cast<std::uint32_t>(triangleVertices.size()),
         triangleIndices.data(), static_cast<std::uint32_t>(triangleIndices.size()));

      // ---------------------------------------------------------
      // Create mesh instances
      // ---------------------------------------------------------

      meshInstances_.clear();
      meshInstances_.reserve(3);

      MeshInstance quadLeft{};
      quadLeft.mesh = quadMesh;

      quadLeft.transform.position = {-0.8f, 0.0f, 0.0f};

      quadLeft.transform.rotation = {0.0f, 0.0f, 0.35f};

      quadLeft.transform.scale = {1.0f, 1.0f, 1.0f};

      MeshInstance quadRight{};
      quadRight.mesh = quadMesh;

      quadRight.transform.position = {0.8f, 0.0f, 0.0f};

      quadRight.transform.rotation = {0.0f, 0.0f, -0.35f};

      quadRight.transform.scale = {1.0f, 1.0f, 1.0f};

      MeshInstance triangle{};
      triangle.mesh = triangleMesh;

      triangle.transform.position = {0.0f, 0.8f, 0.0f};

      triangle.transform.rotation = {0.0f, 0.0f, 0.0f};

      triangle.transform.scale = {0.8f, 0.8f, 0.8f};

      // Assign textures before copying instances into the vector.
      quadLeft.texture = checkerTexture;
      quadRight.texture = checkerTexture;
      triangle.texture = checkerTexture;

      // Now store the fully initialized instances.
      meshInstances_.push_back(quadLeft);
      meshInstances_.push_back(quadRight);
      meshInstances_.push_back(triangle);

      // Create the graphics command context.
      graphicsCommands_.create(device, CommandQueue::Graphics);

      depthFormat_ = findDepthFormat();
      depthImages_.resize(frames_.size());

      for (auto &depthImage : depthImages_)
      {
         depthImage.create(device, swapchain_->extent(), depthFormat_,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
      }

      createGraphicsPipeline();

      currentFrame_ = 0;
      nextSubmissionSerial_ = 0;

      initialized_ = true;
   }

   bool Renderer::render()
   {
      if (!initialized_)
      {
         throw std::runtime_error("Renderer has not been initialized");
      }

      FrameContext &frame = frames_[currentFrame_];
      VkDevice device = device_->logicalDevice();
      VkFence frameFence = frame.inFlight();

      if (vkWaitForFences(device, 1, &frameFence, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to wait for frame fence");
      }

      // This frame's previous submission has completed.
      // Since all rendering submissions use one graphics queue,
      // all earlier submission serials have completed too.
      resourceManager_->collectGarbage(frame.submissionSerial());

      // Use the depth image belonging to this frame.
      Image &depthImage = depthImages_[currentFrame_];

      std::uint32_t imageIndex = 0;

      VkResult acquireResult = vkAcquireNextImageKHR(device, swapchain_->handle(), UINT64_MAX,
         frame.imageAvailable(), VK_NULL_HANDLE, &imageIndex);

      if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
      {
         return true;
      }

      if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR)
      {
         throw std::runtime_error("Failed to acquire swapchain image");
      }

      const bool acquireSuboptimal = acquireResult == VK_SUBOPTIMAL_KHR;

      if (vkResetFences(device, 1, &frameFence) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to reset frame fence");
      }

      if (vkResetCommandBuffer(frame.commandBuffer(), 0) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to reset frame command buffer");
      }

      VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};

      if (vkBeginCommandBuffer(frame.commandBuffer(), &beginInfo) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to begin frame command buffer");
      }

      // ---------------------------------------------------------
      // Swapchain image:
      // UNDEFINED -> COLOR_ATTACHMENT_OPTIMAL
      // ---------------------------------------------------------

      VkImageMemoryBarrier2 toColor{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};

      toColor.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
      toColor.srcAccessMask = VK_ACCESS_2_NONE;

      toColor.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

      toColor.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

      toColor.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;

      toColor.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

      toColor.image = swapchain_->images()[imageIndex];

      toColor.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

      toColor.subresourceRange.baseMipLevel = 0;
      toColor.subresourceRange.levelCount = 1;
      toColor.subresourceRange.baseArrayLayer = 0;

      toColor.subresourceRange.layerCount = 1;

      VkDependencyInfo toColorDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      toColorDependency.imageMemoryBarrierCount = 1;
      toColorDependency.pImageMemoryBarriers = &toColor;

      vkCmdPipelineBarrier2(frame.commandBuffer(), &toColorDependency);

      VkImageMemoryBarrier2 toDepth{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};

      toDepth.srcStageMask = VK_PIPELINE_STAGE_2_NONE;

      toDepth.srcAccessMask = VK_ACCESS_2_NONE;

      toDepth.dstStageMask =
         VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;

      toDepth.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
         VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

      toDepth.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
      toDepth.newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

      toDepth.image = depthImage.handle();

      toDepth.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;

      toDepth.subresourceRange.baseMipLevel = 0;
      toDepth.subresourceRange.levelCount = 1;
      toDepth.subresourceRange.baseArrayLayer = 0;
      toDepth.subresourceRange.layerCount = 1;

      VkDependencyInfo toDepthDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      toDepthDependency.imageMemoryBarrierCount = 1;
      toDepthDependency.pImageMemoryBarriers = &toDepth;

      vkCmdPipelineBarrier2(frame.commandBuffer(), &toDepthDependency);

      // ---------------------------------------------------------
      // Dynamic rendering
      // ---------------------------------------------------------

      VkClearValue clearValue{};

      clearValue.color.float32[0] = 0.005f;
      clearValue.color.float32[1] = 0.01f;
      clearValue.color.float32[2] = 0.02f;
      clearValue.color.float32[3] = 1.0f;

      VkRenderingAttachmentInfo colorAttachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};

      colorAttachment.imageView = swapchain_->imageViews()[imageIndex];

      colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

      colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;

      colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

      colorAttachment.clearValue = clearValue;

      VkClearValue depthClearValue{};

      depthClearValue.depthStencil.depth = 1.0f;
      depthClearValue.depthStencil.stencil = 0;

      VkRenderingAttachmentInfo depthAttachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};

      depthAttachment.imageView = depthImage.view();

      depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

      depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;

      depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

      depthAttachment.clearValue = depthClearValue;

      VkRenderingInfo renderingInfo{VK_STRUCTURE_TYPE_RENDERING_INFO};

      renderingInfo.renderArea.offset = {0, 0};
      renderingInfo.renderArea.extent = swapchain_->extent();

      renderingInfo.layerCount = 1;
      renderingInfo.colorAttachmentCount = 1;

      renderingInfo.pColorAttachments = &colorAttachment;
      renderingInfo.pDepthAttachment = &depthAttachment;

      vkCmdBeginRendering(frame.commandBuffer(), &renderingInfo);

      VkViewport viewport{};

      viewport.x = 0.0f;
      viewport.y = 0.0f;

      viewport.width = static_cast<float>(swapchain_->extent().width);

      viewport.height = static_cast<float>(swapchain_->extent().height);

      viewport.minDepth = 0.0f;
      viewport.maxDepth = 1.0f;

      vkCmdSetViewport(frame.commandBuffer(), 0, 1, &viewport);

      VkRect2D scissor{};

      scissor.offset = {0, 0};
      scissor.extent = swapchain_->extent();

      vkCmdSetScissor(frame.commandBuffer(), 0, 1, &scissor);

      vkCmdBindPipeline(frame.commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline_);

      const VkExtent2D extent = swapchain_->extent();

      const float aspectRatio =
         static_cast<float>(extent.width) / static_cast<float>(extent.height);

      std::vector<MeshHandle> usedMeshes;
      usedMeshes.reserve(meshInstances_.size());

      std::vector<TextureHandle> usedTextures;
      usedTextures.reserve(meshInstances_.size());

      for (const MeshInstance &instance : meshInstances_)
      {
         Mesh *meshPointer = resourceManager_->getMesh(instance.mesh);

         // A destroyed or stale handle is ignored safely.
         if (meshPointer == nullptr)
         {
            continue;
         }

         VkDescriptorSet textureDescriptor =
            resourceManager_->getTextureDescriptorSet(instance.texture);

         // Skip instances whose texture handle is stale or invalid.
         if (textureDescriptor == VK_NULL_HANDLE)
         {
            continue;
         }

         Mesh &mesh = *meshPointer;

         if (!mesh.isValid())
         {
            throw std::runtime_error("Renderer encountered an invalid mesh");
         }

         usedMeshes.push_back(instance.mesh);
         usedTextures.push_back(instance.texture);

         VkBuffer vertexBuffer = mesh.vertexBuffer().handle();
         VkDeviceSize vertexOffset = 0;

         vkCmdBindVertexBuffers(frame.commandBuffer(), 0, 1, &vertexBuffer, &vertexOffset);

         MeshPushConstants pushConstants{};

         pushConstants.model = instance.transform.matrix();

         pushConstants.viewProjection = camera_.viewProjection(aspectRatio);

         vkCmdPushConstants(frame.commandBuffer(), pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0,
            sizeof(MeshPushConstants), &pushConstants);

         vkCmdBindDescriptorSets(frame.commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS,
            pipelineLayout_, 0, 1, &textureDescriptor, 0, nullptr);

         if (mesh.isIndexed())
         {
            vkCmdBindIndexBuffer(
               frame.commandBuffer(), mesh.indexBuffer().handle(), 0, VK_INDEX_TYPE_UINT32);

            vkCmdDrawIndexed(frame.commandBuffer(), mesh.indexCount(), 1, 0, 0, 0);
         }
         else
         {
            vkCmdDraw(frame.commandBuffer(), mesh.vertexCount(), 1, 0, 0);
         }
      }

      vkCmdEndRendering(frame.commandBuffer());

      // ---------------------------------------------------------
      // Swapchain image:
      // COLOR_ATTACHMENT_OPTIMAL -> PRESENT_SRC_KHR
      // ---------------------------------------------------------

      VkImageMemoryBarrier2 toPresent{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};

      toPresent.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

      toPresent.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

      toPresent.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
      toPresent.dstAccessMask = VK_ACCESS_2_NONE;

      toPresent.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

      toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

      toPresent.image = swapchain_->images()[imageIndex];

      toPresent.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

      toPresent.subresourceRange.baseMipLevel = 0;
      toPresent.subresourceRange.levelCount = 1;
      toPresent.subresourceRange.baseArrayLayer = 0;
      toPresent.subresourceRange.layerCount = 1;

      VkDependencyInfo toPresentDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};

      toPresentDependency.imageMemoryBarrierCount = 1;

      toPresentDependency.pImageMemoryBarriers = &toPresent;

      vkCmdPipelineBarrier2(frame.commandBuffer(), &toPresentDependency);

      if (vkEndCommandBuffer(frame.commandBuffer()) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to end frame command buffer");
      }

      // ---------------------------------------------------------
      // Submit
      // ---------------------------------------------------------

      VkSemaphoreSubmitInfo waitSemaphore{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};

      waitSemaphore.semaphore = frame.imageAvailable();

      waitSemaphore.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

      VkCommandBufferSubmitInfo commandBufferSubmit{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};

      commandBufferSubmit.commandBuffer = frame.commandBuffer();

      VkSemaphoreSubmitInfo signalSemaphore{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};

      signalSemaphore.semaphore = swapchain_->renderFinishedSemaphores()[imageIndex];

      signalSemaphore.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;

      VkSubmitInfo2 submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};

      submitInfo.waitSemaphoreInfoCount = 1;
      submitInfo.pWaitSemaphoreInfos = &waitSemaphore;

      submitInfo.commandBufferInfoCount = 1;
      submitInfo.pCommandBufferInfos = &commandBufferSubmit;

      submitInfo.signalSemaphoreInfoCount = 1;
      submitInfo.pSignalSemaphoreInfos = &signalSemaphore;

      if (nextSubmissionSerial_ == std::numeric_limits<std::uint64_t>::max())
      {
         throw std::runtime_error("Graphics submission serial exhausted");
      }

      const std::uint64_t submissionSerial = nextSubmissionSerial_ + 1;

      if (vkQueueSubmit2(device_->graphicsQueue(), 1, &submitInfo, frameFence) != VK_SUCCESS)
      {
         throw std::runtime_error("Failed to submit frame");
      }

      for (MeshHandle handle : usedMeshes)
      {
         resourceManager_->markMeshUsed(handle, submissionSerial);
      }

      for (TextureHandle handle : usedTextures)
      {
         resourceManager_->markTextureUsed(handle, submissionSerial);
      }

      frame.setSubmissionSerial(submissionSerial);
      nextSubmissionSerial_ = submissionSerial;

      // ---------------------------------------------------------
      // Present
      // ---------------------------------------------------------

      VkSemaphore presentSemaphore = swapchain_->renderFinishedSemaphores()[imageIndex];

      VkPresentInfoKHR presentInfo{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};

      presentInfo.waitSemaphoreCount = 1;
      presentInfo.pWaitSemaphores = &presentSemaphore;

      VkSwapchainKHR swapchain = swapchain_->handle();

      presentInfo.swapchainCount = 1;
      presentInfo.pSwapchains = &swapchain;

      presentInfo.pImageIndices = &imageIndex;

      VkResult presentResult = vkQueuePresentKHR(device_->presentQueue(), &presentInfo);

      if (presentResult != VK_SUCCESS && presentResult != VK_SUBOPTIMAL_KHR &&
         presentResult != VK_ERROR_OUT_OF_DATE_KHR)
      {
         throw std::runtime_error("Failed to present swapchain image");
      }

      currentFrame_ = (currentFrame_ + 1) % frames_.size();

      return acquireSuboptimal || presentResult == VK_SUBOPTIMAL_KHR ||
         presentResult == VK_ERROR_OUT_OF_DATE_KHR;
   }

   void Renderer::recreateSwapchain(VkSurfaceKHR surface, GLFWwindow *window, bool vsync)
   {
      int width = 0;
      int height = 0;

      glfwGetFramebufferSize(window, &width, &height);

      // A minimized window can have a zero-sized framebuffer.
      while (width == 0 || height == 0)
      {
         glfwWaitEvents();

         glfwGetFramebufferSize(window, &width, &height);
      }

      vkDeviceWaitIdle(device_->logicalDevice());
      const VkFormat previousFormat = swapchain_->imageFormat();

      // Destroy all old depth images.
      // The device is idle, so none are still in use.
      for (auto &depthImage : depthImages_)
      {
         depthImage.destroy();
      }

      // Recreate the swapchain with its new extent.
      swapchain_->recreate(*device_, surface, static_cast<std::uint32_t>(width),
         static_cast<std::uint32_t>(height), vsync);

      // Recreate one depth image for every frame in flight.
      for (auto &depthImage : depthImages_)
      {
         depthImage.create(*device_, swapchain_->extent(), depthFormat_,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
      }

      // The graphics pipeline embeds the swapchain color format.
      // Rebuild it if that format changed.
      if (previousFormat != swapchain_->imageFormat())
      {
         destroyGraphicsPipeline();
         createGraphicsPipeline();
      }
   }

   void Renderer::shutdown()
   {
      if (!initialized_)
      {
         return;
      }

      vkDeviceWaitIdle(device_->logicalDevice());

      destroyGraphicsPipeline();

      for (auto &depthImage : depthImages_)
      {
         depthImage.destroy();
      }

      depthImages_.clear();
      depthFormat_ = VK_FORMAT_UNDEFINED;

      graphicsCommands_.destroy();

      for (auto &frame : frames_)
      {
         frame.destroy(device_->logicalDevice());
      }

      frames_.clear();

      device_ = nullptr;
      swapchain_ = nullptr;
      resourceManager_ = nullptr;

      meshInstances_.clear();
      currentFrame_ = 0;

      initialized_ = false;
   }

   void Renderer::updateCamera(GLFWwindow *window, float deltaTime, bool mouseCaptured)
   {
      constexpr float moveSpeed = 3.0f;
      constexpr float mouseSensitivity = 0.0025f;

      const float distance = moveSpeed * deltaTime;

      if (!mouseCaptured)
      {
         mouseInitialized_ = false;
         return;
      }

      const float forwardX = -std::sin(camera_.yaw);
      const float forwardZ = -std::cos(camera_.yaw);

      const float rightX = std::cos(camera_.yaw);
      const float rightZ = -std::sin(camera_.yaw);

      float moveX = 0.0f;
      float moveY = 0.0f;
      float moveZ = 0.0f;

      if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
      {
         moveX += forwardX;
         moveZ += forwardZ;
      }

      if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
      {
         moveX -= forwardX;
         moveZ -= forwardZ;
      }

      if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
      {
         moveX -= rightX;
         moveZ -= rightZ;
      }

      if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
      {
         moveX += rightX;
         moveZ += rightZ;
      }

      if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
      {
         moveY += 1.0f;
      }

      if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
      {
         moveY -= 1.0f;
      }

      const float moveLength = std::sqrt(moveX * moveX + moveY * moveY + moveZ * moveZ);

      if (moveLength > 0.0f)
      {
         moveX /= moveLength;
         moveY /= moveLength;
         moveZ /= moveLength;

         camera_.position.x += moveX * distance;
         camera_.position.y += moveY * distance;
         camera_.position.z += moveZ * distance;
      }

      double mouseX = 0.0;
      double mouseY = 0.0;

      glfwGetCursorPos(window, &mouseX, &mouseY);

      if (!mouseInitialized_)
      {
         lastMouseX_ = mouseX;
         lastMouseY_ = mouseY;
         mouseInitialized_ = true;

         return;
      }

      const double deltaX = mouseX - lastMouseX_;
      const double deltaY = mouseY - lastMouseY_;

      lastMouseX_ = mouseX;
      lastMouseY_ = mouseY;

      camera_.yaw -= static_cast<float>(deltaX * mouseSensitivity);

      camera_.pitch -= static_cast<float>(deltaY * mouseSensitivity);

      constexpr float halfPi = 1.5707963267948966f;

      camera_.pitch = std::clamp(camera_.pitch, -halfPi, halfPi);
   }

   VkFormat Renderer::findDepthFormat() const
   {
      constexpr VkFormat candidates[] = {
         VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};

      for (const VkFormat format : candidates)
      {
         VkFormatProperties properties{};

         vkGetPhysicalDeviceFormatProperties(device_->physicalDevice(), format, &properties);

         if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
         {
            return format;
         }
      }

      throw std::runtime_error("Failed to find supported depth format");
   }

} // namespace orbital
