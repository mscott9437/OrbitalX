
cmake_minimum_required(VERSION 3.20)

project(OrbitalOps
    VERSION 0.1.0
    LANGUAGES CXX
)

# --------------------------------------------------
# C++ Configuration
# --------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --------------------------------------------------
# Dependencies
# --------------------------------------------------

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)

find_path(VMA_INCLUDE_DIR
    NAMES vk_mem_alloc.h
    REQUIRED
)

# --------------------------------------------------
# Source Files
# --------------------------------------------------

set(ORBITALOPS_SOURCES

    # Application
    src/main.cpp
    src/app/application.cpp
    src/app/window.cpp

    # Vulkan Core
    src/vulkan/instance.cpp
    src/vulkan/surface.cpp
    src/vulkan/device.cpp
    src/vulkan/swapchain.cpp
    src/vulkan/command.cpp
    src/vulkan/frame_context.cpp
    src/vulkan/renderer.cpp

    # Scene
    src/scene/camera.cpp
    src/scene/math.cpp
    src/scene/transform.cpp

    # Vulkan Resources
    src/vulkan/resources.cpp
    src/vulkan/resource_manager.cpp
    src/vulkan/vertex.cpp

    # Memory
    src/vulkan/gpu_allocator.cpp
)

# --------------------------------------------------
# Shader Compilation
# --------------------------------------------------

find_program(GLSLANG_VALIDATOR
    NAMES glslangValidator
    REQUIRED
)

set(ORBITALOPS_SHADER_SOURCE_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders
)

set(ORBITALOPS_SHADER_BINARY_DIR
    ${CMAKE_CURRENT_BINARY_DIR}/shaders
)

set(ORBITALOPS_SHADER_OUTPUTS

    ${ORBITALOPS_SHADER_BINARY_DIR}/raster/mesh.vert.spv
    ${ORBITALOPS_SHADER_BINARY_DIR}/raster/mesh.frag.spv

)

add_custom_command(
    OUTPUT
        ${ORBITALOPS_SHADER_BINARY_DIR}/raster/mesh.vert.spv

    COMMAND
        ${CMAKE_COMMAND} -E make_directory
        ${ORBITALOPS_SHADER_BINARY_DIR}/raster

    COMMAND
        ${GLSLANG_VALIDATOR}
        -V
        ${ORBITALOPS_SHADER_SOURCE_DIR}/raster/mesh.vert
        -o
        ${ORBITALOPS_SHADER_BINARY_DIR}/raster/mesh.vert.spv

    DEPENDS
        ${ORBITALOPS_SHADER_SOURCE_DIR}/raster/mesh.vert
)

add_custom_command(
    OUTPUT
        ${ORBITALOPS_SHADER_BINARY_DIR}/raster/mesh.frag.spv

    COMMAND
        ${CMAKE_COMMAND} -E make_directory
        ${ORBITALOPS_SHADER_BINARY_DIR}/raster

    COMMAND
        ${GLSLANG_VALIDATOR}
        -V
        ${ORBITALOPS_SHADER_SOURCE_DIR}/raster/mesh.frag
        -o
        ${ORBITALOPS_SHADER_BINARY_DIR}/raster/mesh.frag.spv

    DEPENDS
        ${ORBITALOPS_SHADER_SOURCE_DIR}/raster/mesh.frag
)

add_custom_target(OrbitalOpsShaders
    DEPENDS
        ${ORBITALOPS_SHADER_OUTPUTS}
)

# --------------------------------------------------
# Executable
# --------------------------------------------------

add_executable(OrbitalOps
    ${ORBITALOPS_SOURCES}
)

add_dependencies(OrbitalOps
    OrbitalOpsShaders
)

# --------------------------------------------------
# Include Directories
# --------------------------------------------------

target_include_directories(OrbitalOps
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${VMA_INCLUDE_DIR}
)

# --------------------------------------------------
# Libraries
# --------------------------------------------------

target_link_libraries(OrbitalOps
    PRIVATE
        Vulkan::Vulkan
        glfw
)

# --------------------------------------------------
# Compile Definitions
# --------------------------------------------------

target_compile_definitions(OrbitalOps
    PRIVATE
        GLFW_INCLUDE_NONE
        ORBITALOPS_SHADER_DIR="${ORBITALOPS_SHADER_BINARY_DIR}"
)
