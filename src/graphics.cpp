#include "rxl/graphics.hpp"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace rxl {
namespace {

void check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(operation) + " failed (VkResult " + std::to_string(result) + ")");
    }
}

struct QueueFamilies {
    std::optional<std::uint32_t> graphics;
    std::optional<std::uint32_t> present;
    bool complete() const { return graphics.has_value() && present.has_value(); }
};

} // namespace

class Renderer::Impl {
public:
    explicit Impl(RendererConfig config) : config_(std::move(config)) {
        if (glfwInit() != GLFW_TRUE) throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
        window_ = glfwCreateWindow(static_cast<int>(config_.width), static_cast<int>(config_.height), config_.title.c_str(), nullptr, nullptr);
        if (!window_) {
            glfwTerminate();
            throw std::runtime_error("Window creation failed");
        }
        glfwSetWindowUserPointer(window_, this);
        glfwSetFramebufferSizeCallback(window_, [](GLFWwindow* window, int, int) {
            static_cast<Impl*>(glfwGetWindowUserPointer(window))->framebufferResized_ = true;
        });
        try {
            createInstance();
            check(glfwCreateWindowSurface(instance_, window_, nullptr, &surface_), "glfwCreateWindowSurface");
            choosePhysicalDevice();
            createDevice();
            createSwapchain();
            createCommandPool();
            createSync();
        } catch (...) {
            cleanup();
            throw;
        }
    }

    ~Impl() { cleanup(); }

    void run() {
        while (glfwWindowShouldClose(window_) == GLFW_FALSE) {
            glfwPollEvents();
            drawFrame();
        }
        check(vkDeviceWaitIdle(device_), "vkDeviceWaitIdle");
    }

private:
    static constexpr std::size_t framesInFlight_ = 2;
    RendererConfig config_;
    GLFWwindow* window_{};
    VkInstance instance_{};
    VkSurfaceKHR surface_{};
    VkPhysicalDevice physicalDevice_{};
    VkDevice device_{};
    VkQueue graphicsQueue_{};
    VkQueue presentQueue_{};
    VkSwapchainKHR swapchain_{};
    VkFormat swapchainFormat_{};
    VkExtent2D extent_{};
    std::vector<VkImage> images_;
    std::vector<bool> imageInitialized_;
    VkCommandPool commandPool_{};
    std::array<VkCommandBuffer, framesInFlight_> commandBuffers_{};
    std::array<VkSemaphore, framesInFlight_> imageAvailable_{};
    std::array<VkSemaphore, framesInFlight_> renderFinished_{};
    std::array<VkFence, framesInFlight_> inFlight_{};
    std::vector<VkFence> imagesInFlight_;
    std::size_t currentFrame_{};
    bool framebufferResized_{};

    void createInstance() {
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = config_.title.c_str();
        app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
        app.pEngineName = "RXL Graphics";
        app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
        app.apiVersion = VK_API_VERSION_1_0;
        std::uint32_t count = 0;
        const char** extensions = glfwGetRequiredInstanceExtensions(&count);
        if (!extensions || count == 0) throw std::runtime_error("GLFW did not provide Vulkan instance extensions");
        VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.pApplicationInfo = &app;
        info.enabledExtensionCount = count;
        info.ppEnabledExtensionNames = extensions;
        check(vkCreateInstance(&info, nullptr, &instance_), "vkCreateInstance");
    }

    QueueFamilies findQueueFamilies(VkPhysicalDevice candidate) const {
        QueueFamilies result;
        std::uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, families.data());
        for (std::uint32_t i = 0; i < count; ++i) {
            if (families[i].queueCount && (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) result.graphics = i;
            VkBool32 supported = VK_FALSE;
            check(vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface_, &supported), "vkGetPhysicalDeviceSurfaceSupportKHR");
            if (families[i].queueCount && supported) result.present = i;
            if (result.complete()) break;
        }
        return result;
    }

    bool supportsSwapchain(VkPhysicalDevice candidate) const {
        std::uint32_t count = 0;
        check(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, nullptr), "vkEnumerateDeviceExtensionProperties");
        std::vector<VkExtensionProperties> extensions(count);
        check(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, extensions.data()), "vkEnumerateDeviceExtensionProperties");
        return std::any_of(extensions.begin(), extensions.end(), [](const auto& extension) {
            return std::string(extension.extensionName) == VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        });
    }

    void choosePhysicalDevice() {
        std::uint32_t count = 0;
        check(vkEnumeratePhysicalDevices(instance_, &count, nullptr), "vkEnumeratePhysicalDevices");
        if (!count) throw std::runtime_error("No Vulkan-capable GPU found; install a Vulkan driver/runtime");
        std::vector<VkPhysicalDevice> devices(count);
        check(vkEnumeratePhysicalDevices(instance_, &count, devices.data()), "vkEnumeratePhysicalDevices");
        for (auto candidate : devices) {
            if (findQueueFamilies(candidate).complete() && supportsSwapchain(candidate)) {
                physicalDevice_ = candidate;
                return;
            }
        }
        throw std::runtime_error("No GPU supports graphics, presentation, and VK_KHR_swapchain");
    }

    void createDevice() {
        const auto queues = findQueueFamilies(physicalDevice_);
        const std::array unique{*queues.graphics, *queues.present};
        std::vector<std::uint32_t> familyIndices(unique.begin(), unique.end());
        std::sort(familyIndices.begin(), familyIndices.end());
        familyIndices.erase(std::unique(familyIndices.begin(), familyIndices.end()), familyIndices.end());
        constexpr float priority = 1.0F;
        std::vector<VkDeviceQueueCreateInfo> queueInfos;
        for (auto family : familyIndices) {
            VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            queue.queueFamilyIndex = family;
            queue.queueCount = 1;
            queue.pQueuePriorities = &priority;
            queueInfos.push_back(queue);
        }
        const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        info.queueCreateInfoCount = static_cast<std::uint32_t>(queueInfos.size());
        info.pQueueCreateInfos = queueInfos.data();
        info.enabledExtensionCount = 1;
        info.ppEnabledExtensionNames = extensions;
        check(vkCreateDevice(physicalDevice_, &info, nullptr, &device_), "vkCreateDevice");
        vkGetDeviceQueue(device_, *queues.graphics, 0, &graphicsQueue_);
        vkGetDeviceQueue(device_, *queues.present, 0, &presentQueue_);
    }

    void createSwapchain() {
        VkSurfaceCapabilitiesKHR capabilities{};
        check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        std::uint32_t formatCount = 0;
        check(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, nullptr), "vkGetPhysicalDeviceSurfaceFormatsKHR");
        if (!formatCount) throw std::runtime_error("The display surface has no supported formats");
        std::vector<VkSurfaceFormatKHR> formats(formatCount);
        check(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, formats.data()), "vkGetPhysicalDeviceSurfaceFormatsKHR");
        auto chosen = formats.front();
        for (const auto& format : formats) {
            if (format.format == VK_FORMAT_B8G8R8A8_SRGB && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { chosen = format; break; }
        }
        swapchainFormat_ = chosen.format;
        if (capabilities.currentExtent.width != UINT32_MAX) {
            extent_ = capabilities.currentExtent;
        } else {
            int width = 0, height = 0;
            glfwGetFramebufferSize(window_, &width, &height);
            extent_.width = std::clamp(static_cast<std::uint32_t>(std::max(width, 0)), capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
            extent_.height = std::clamp(static_cast<std::uint32_t>(std::max(height, 0)), capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
        }
        std::uint32_t imageCount = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount && imageCount > capabilities.maxImageCount) imageCount = capabilities.maxImageCount;
        const auto queues = findQueueFamilies(physicalDevice_);
        const std::array familyIndices{*queues.graphics, *queues.present};
        VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        info.surface = surface_;
        info.minImageCount = imageCount;
        info.imageFormat = chosen.format;
        info.imageColorSpace = chosen.colorSpace;
        info.imageExtent = extent_;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        if (*queues.graphics != *queues.present) {
            info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            info.queueFamilyIndexCount = static_cast<std::uint32_t>(familyIndices.size());
            info.pQueueFamilyIndices = familyIndices.data();
        } else {
            info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }
        info.preTransform = capabilities.currentTransform;
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        info.clipped = VK_TRUE;
        check(vkCreateSwapchainKHR(device_, &info, nullptr, &swapchain_), "vkCreateSwapchainKHR");
        check(vkGetSwapchainImagesKHR(device_, swapchain_, &imageCount, nullptr), "vkGetSwapchainImagesKHR");
        images_.resize(imageCount);
        check(vkGetSwapchainImagesKHR(device_, swapchain_, &imageCount, images_.data()), "vkGetSwapchainImagesKHR");
        imageInitialized_.assign(imageCount, false);
        imagesInFlight_.assign(imageCount, VK_NULL_HANDLE);
    }

    void createCommandPool() {
        const auto queues = findQueueFamilies(physicalDevice_);
        VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool.queueFamilyIndex = *queues.graphics;
        check(vkCreateCommandPool(device_, &pool, nullptr, &commandPool_), "vkCreateCommandPool");
        VkCommandBufferAllocateInfo allocation{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocation.commandPool = commandPool_;
        allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocation.commandBufferCount = static_cast<std::uint32_t>(framesInFlight_);
        check(vkAllocateCommandBuffers(device_, &allocation, commandBuffers_.data()), "vkAllocateCommandBuffers");
    }

    void createSync() {
        VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        for (std::size_t i = 0; i < framesInFlight_; ++i) {
            check(vkCreateSemaphore(device_, &semaphore, nullptr, &imageAvailable_[i]), "vkCreateSemaphore");
            check(vkCreateSemaphore(device_, &semaphore, nullptr, &renderFinished_[i]), "vkCreateSemaphore");
            check(vkCreateFence(device_, &fence, nullptr, &inFlight_[i]), "vkCreateFence");
        }
    }

    void recreateSwapchain() {
        int width = 0, height = 0;
        glfwGetFramebufferSize(window_, &width, &height);
        while ((width == 0 || height == 0) && glfwWindowShouldClose(window_) == GLFW_FALSE) {
            glfwWaitEvents();
            glfwGetFramebufferSize(window_, &width, &height);
        }
        check(vkDeviceWaitIdle(device_), "vkDeviceWaitIdle");
        vkDestroySwapchainKHR(device_, swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
        images_.clear();
        imageInitialized_.clear();
        imagesInFlight_.clear();
        createSwapchain();
        framebufferResized_ = false;
    }

    void drawFrame() {
        check(vkWaitForFences(device_, 1, &inFlight_[currentFrame_], VK_TRUE, UINT64_MAX), "vkWaitForFences");
        std::uint32_t imageIndex = 0;
        VkResult acquire = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX, imageAvailable_[currentFrame_], VK_NULL_HANDLE, &imageIndex);
        if (acquire == VK_ERROR_OUT_OF_DATE_KHR) { recreateSwapchain(); return; }
        if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR) check(acquire, "vkAcquireNextImageKHR");
        if (imagesInFlight_[imageIndex] != VK_NULL_HANDLE)
            check(vkWaitForFences(device_, 1, &imagesInFlight_[imageIndex], VK_TRUE, UINT64_MAX), "vkWaitForFences(image)");
        imagesInFlight_[imageIndex] = inFlight_[currentFrame_];
        check(vkResetFences(device_, 1, &inFlight_[currentFrame_]), "vkResetFences");
        auto command = commandBuffers_[currentFrame_];
        check(vkResetCommandBuffer(command, 0), "vkResetCommandBuffer");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(command, &begin), "vkBeginCommandBuffer");
        VkImageMemoryBarrier toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        toTransfer.oldLayout = imageInitialized_[imageIndex] ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_UNDEFINED;
        toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.image = images_[imageIndex];
        toTransfer.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toTransfer);
        VkClearColorValue color{{config_.clearColor.r, config_.clearColor.g, config_.clearColor.b, config_.clearColor.a}};
        VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(command, images_[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);
        VkImageMemoryBarrier toPresent{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        toPresent.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.image = images_[imageIndex];
        toPresent.subresourceRange = range;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &toPresent);
        check(vkEndCommandBuffer(command), "vkEndCommandBuffer");
        const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &imageAvailable_[currentFrame_];
        submit.pWaitDstStageMask = &waitStage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &renderFinished_[currentFrame_];
        check(vkQueueSubmit(graphicsQueue_, 1, &submit, inFlight_[currentFrame_]), "vkQueueSubmit");
        imageInitialized_[imageIndex] = true;
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &renderFinished_[currentFrame_];
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain_;
        present.pImageIndices = &imageIndex;
        VkResult result = vkQueuePresentKHR(presentQueue_, &present);
        if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized_) recreateSwapchain();
        else check(result, "vkQueuePresentKHR");
        currentFrame_ = (currentFrame_ + 1) % framesInFlight_;
    }

    void cleanup() noexcept {
        if (device_) {
            vkDeviceWaitIdle(device_);
            for (std::size_t i = 0; i < framesInFlight_; ++i) {
                if (imageAvailable_[i]) vkDestroySemaphore(device_, imageAvailable_[i], nullptr);
                if (renderFinished_[i]) vkDestroySemaphore(device_, renderFinished_[i], nullptr);
                if (inFlight_[i]) vkDestroyFence(device_, inFlight_[i], nullptr);
            }
            if (commandPool_) vkDestroyCommandPool(device_, commandPool_, nullptr);
            if (swapchain_) vkDestroySwapchainKHR(device_, swapchain_, nullptr);
            vkDestroyDevice(device_, nullptr);
        }
        if (surface_ && instance_) vkDestroySurfaceKHR(instance_, surface_, nullptr);
        if (instance_) vkDestroyInstance(instance_, nullptr);
        if (window_) glfwDestroyWindow(window_);
        glfwTerminate();
    }
};

Renderer::Renderer(RendererConfig config) : impl_(std::make_unique<Impl>(std::move(config))) {}
Renderer::~Renderer() = default;
Renderer::Renderer(Renderer&&) noexcept = default;
Renderer& Renderer::operator=(Renderer&&) noexcept = default;
void Renderer::run() { if (!impl_) throw std::runtime_error("Renderer has been moved from"); impl_->run(); }

} // namespace rxl
