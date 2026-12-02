#include "rxl/graphics.hpp"

#include <exception>
#include <iostream>

int main() {
    try {
        rxl::RendererConfig config;
        config.title = "RXL Graphics — Vulkan clear example";
        config.clearColor = {0.025F, 0.045F, 0.09F, 1.0F};
        rxl::Renderer renderer(config);
        renderer.run();
    } catch (const std::exception& error) {
        std::cerr << "RXL Graphics: " << error.what() << '\n';
        return 1;
    }
}
