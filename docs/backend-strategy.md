# Native backend strategy

RXL should expose one small, backend-neutral application-facing API while keeping native graphics code in separate backend modules. The renderer should select a backend explicitly or use a documented automatic policy. Resource lifetime, synchronization, presentation, and shader formats must be handled by each backend; they cannot be made interchangeable just by linking all three APIs.

## Platform plan

- **Linux:** Vulkan is the native rendering backend and remains the primary target.
- **Windows:** Vulkan remains available; Direct3D 12 can be added as an optional backend behind the same public interface.
- **macOS (future, optional):** Metal can be added in its own Objective-C++ backend. It does not provide Linux or Windows support.

The first practical milestone for another backend should be a small feature-parity slice (window/surface creation, device selection, swapchain, clear, resize, and clean shutdown), followed by CI and real hardware testing. Avoid adding backend-specific types to the public API unless a capability genuinely cannot be expressed portably.

## Performance and stability

A backend is not inherently faster because it is newer or lower-level. Measure representative workloads, frame time, CPU submission cost, and GPU time on supported hardware before making comparisons. Keep a working backend as the fallback; report unavailable backends clearly rather than silently pretending they work. Validate synchronization and resize/device-loss paths with Vulkan validation layers and platform-specific diagnostics.

## Current state

Only the Vulkan backend's window-clear path is implemented. Direct3D 12 and Metal are not implemented or selectable. There are no benchmark results or performance guarantees yet.
