#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace rxl {

struct Color {
    float r{0.08F};
    float g{0.10F};
    float b{0.16F};
    float a{1.0F};
};

struct RendererConfig {
    std::uint32_t width{1280};
    std::uint32_t height{720};
    std::string title{"RXL Graphics"};
    Color clearColor{};
};

// A small cross-platform Vulkan renderer. The current starter backend clears the
// presentation surface; higher-level drawing APIs can be layered on this class.
class Renderer {
public:
    explicit Renderer(RendererConfig config = {});
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) noexcept;
    Renderer& operator=(Renderer&&) noexcept;

    // Opens a window and renders until it is closed.
    void run();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rxl
