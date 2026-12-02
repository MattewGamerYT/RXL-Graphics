# RXL Graphics

RXL Graphics is a small, easy-to-use, cross-platform C++ graphics-rendering project. Its first backend uses **Vulkan**, which runs on Windows and Linux. This repository is an early starter implementation: it opens a resizable window and clears the display to a configurable color.

> **Performance note:** RXL is not currently more optimized than Vulkan. Vulkan is the low-level graphics API used by this project, and performance depends on the GPU, driver, workload, and renderer implementation. This project aims to make Vulkan easier to use while keeping the API small; performance claims should only be made after reproducible benchmarks.

## Features

- Simple C++20 API with sensible defaults.
- Vulkan presentation on Windows and Linux.
- Swapchain presentation, resize handling, and two frames in flight.
- CMake build; GLFW is fetched automatically.
- No claim of feature or performance parity with mature engines yet.

## Requirements

- CMake 3.20 or newer.
- A C++20 compiler (MSVC, GCC, or Clang).
- Vulkan SDK/loader and a Vulkan-capable graphics driver.
- Internet access for the first configure, to download GLFW.
- On Linux, a desktop session with the Vulkan development package and the window-system development libraries required by GLFW (for example X11/Wayland packages for your distribution).

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Run the example:

```sh
./build/rxl-clear
```

On Windows, run `build\Release\rxl-clear.exe` (or the executable in your selected configuration directory). Make sure the Vulkan SDK is installed and `Vulkan_DIR` is available to CMake if it is not found automatically.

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

The current API only clears the window; it does not yet draw meshes, textures, or shaders. Those are planned areas for future development, not implemented features.

## Project layout

- `include/rxl/graphics.hpp` — public API.
- `src/graphics.cpp` — Vulkan and window-system implementation.
- `examples/clear.cpp` — minimal runnable example.

## License

MIT. See [LICENSE](LICENSE).
