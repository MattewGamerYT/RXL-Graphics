# RXL Graphics

RXL Graphics is an early C++20 rendering-library starter focused on a small, approachable API and support for **Windows and Linux**. The current implementation uses Vulkan on both systems and opens a resizable window that clears to a configurable color.

## About Vulkan, DirectX, and Metal

Vulkan, Direct3D 12, and Metal are separate graphics APIs; they cannot be combined into one native graphics device. A cross-platform renderer can present one shared API to applications and select a platform backend underneath it:

| Platform | Intended backend | Current status |
| --- | --- | --- |
| Windows | Vulkan now; Direct3D 12 could be added as an optional backend | Vulkan implemented; Direct3D 12 not implemented |
| Linux | Vulkan | Vulkan implemented |
| macOS | Metal could be added as an optional backend | Not implemented; macOS is not a current target |

Metal is an Apple platform API and is not a backend for Linux or Windows. Direct3D 12 is Windows-specific. For the project's stated Windows/Linux focus, Vulkan is the common backend today. Adding native backends would require separate implementations behind a shared rendering interface; it would not automatically make rendering faster. Performance depends on the workload, driver, GPU, and measured implementation. **RXL does not currently claim to outperform Vulkan or other graphics libraries.**

## Current features

- Small C++20 renderer API with sensible defaults.
- Vulkan window presentation on Windows and Linux.
- Swapchain presentation, resize handling, and two frames in flight.
- CMake build; GLFW is downloaded automatically during the first configure.
- Example application that clears the window to a chosen color.

The current release is a **starter**, not a complete graphics engine: it does not yet draw meshes, textures, or user shaders. Those capabilities and additional platform backends need to be implemented and tested before being advertised as supported.

## Requirements

- CMake 3.20 or newer.
- A C++20 compiler: MSVC, GCC, or Clang.
- Vulkan development files and a Vulkan-capable graphics driver.
- Internet access for the first configure to download GLFW.
- Linux: a desktop session and GLFW's X11 or Wayland development dependencies. Package names vary by distribution.

## Build and run

### Linux

Install the Vulkan and GLFW build dependencies using your distribution's package manager. For example, on Debian/Ubuntu:

```sh
sudo apt update
sudo apt install build-essential cmake git libvulkan-dev mesa-vulkan-drivers xorg-dev
```

Then build and run:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/rxl-clear
```

For Wayland-only environments, install the Wayland development packages required by GLFW as well. A compatible GPU driver/runtime is still required to run the application.

### Windows

Install Visual Studio 2022 (or another C++20 compiler), CMake, Git, and the [Vulkan SDK](https://www.lunarg.com/vulkan-sdk/). Then run in a Developer PowerShell:

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\rxl-clear.exe
```

If CMake cannot locate Vulkan, set `Vulkan_DIR` to the Vulkan SDK's CMake directory or configure from a shell where the SDK environment is initialized.

## Use the library

```cpp
#include <rxl/graphics.hpp>

int main() {
    rxl::RendererConfig config;
    config.title = "My RXL app";
    config.width = 1280;
    config.height = 720;
    config.clearColor = {0.02F, 0.03F, 0.08F, 1.0F};

    rxl::Renderer renderer(config);
    renderer.run(); // Displays the clear color until the window closes.
}
```

## Project layout

- `include/rxl/graphics.hpp` — public API.
- `src/graphics.cpp` — current Vulkan and window-system implementation.
- `examples/clear.cpp` — minimal runnable example.
- `docs/backend-strategy.md` — notes on a safe path to additional native backends.

## License

MIT. See [LICENSE](LICENSE).
