{
  description = "OrbitalOps IDE";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:

  let
    system = "x86_64-linux";

    pkgs = import nixpkgs {
      inherit system;
      config.allowUnfree = true;
    };

  in {
    devShells.${system}.default =
      pkgs.mkShell {
        packages = with pkgs; [
          clang_22
          clang-tools

          cmake
          ninja

          pkg-config

          gdb

          vulkan-tools
          shaderc

          spirv-tools
          spirv-headers

          vulkan-loader
          vulkan-headers
          vulkan-validation-layers

          vulkan-memory-allocator

          mesa
          glfw
          glm

          sqlite

          freetype
          nlohmann_json
        ];

        shellHook = ''
          export CC=clang
          export CXX=clang++

          export VK_LAYER_PATH="${pkgs.vulkan-validation-layers}/share/vulkan/explicit_layer.d"
          export LD_LIBRARY_PATH="/run/opengl-driver/lib:$LD_LIBRARY_PATH"

          echo ""
          echo "=========================================="
          echo " OrbitalOps IDE"
          echo "=========================================="
          echo ""
        '';
      };
  };
}
