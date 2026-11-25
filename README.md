# OrbitalOps

**OrbitalOps** is a visualization engine for digital twin infrastructure which provides a foundation for rendering, exploring, and interacting with virtual representations of real-world systems.

Built with **C++** and **Vulkan**, it presents a modular rendering architecture with GPU resource management to support the development and real-time monitoring of industrial infrastructure.

## Technology

- C++20
- Vulkan
- GLFW
- CMake
- GLSL / SPIR-V

## Features

- **Vulkan rendering pipeline** — Instance, device, surface, and swapchain setup, with dynamic rendering.
- **GPU resource management** — Resource handling for mesh and texture data, including GPU buffer and image allocation.
- **Mesh rendering** — Indexed geometry rendering with vertex and index buffers.
- **Texture rendering** — Texture image resources, image views, samplers, and descriptor-based binding.
- **Camera and scene transforms** — Basic scene math, transform handling, and perspective camera support.
- **Camera controls** — WASD movement and mouse-look navigation.
- **Frame synchronization** — Per-frame rendering resources and synchronization using Vulkan synchronization primitives.
- **Depth testing** — Depth-buffer support for 3D geometry.
- **Shader pipeline** — GLSL shaders compiled to SPIR-V as part of the CMake build.

The next phase of development includes 3D geometry and file-based assets.

## Build

```bash
cmake -B build -G Ninja
cmake --build build
```

## Run

```bash
./build/OrbitalOps
```

## License

MIT
