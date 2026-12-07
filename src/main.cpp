#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <VkBootstrap.h>

#include <cstdio>

int main() {
    if (!glfwInit()) {
        std::fprintf(stderr, "[SD] glfwInit failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Stardust", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "[SD] window creation failed\n");
        return 1;
    }

    auto instanceResult = vkb::InstanceBuilder{}
    .set_app_name("Stardust")
    .require_api_version(1, 4, 0)
    .request_validation_layers(true)
    .use_default_debug_messenger()
    .build();
    if (!instanceResult) {
        std::fprintf(stderr, "[SD] instance: %s\n", instanceResult.error().message().c_str());
        return 1;
    }
    vkb::Instance instance = instanceResult.value();

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(instance.instance, window, nullptr, &surface) != VK_SUCCESS) {
        std::fprintf(stderr, "[SD] surface creation failed\n");
        return 1;
    }

    // This machine enumerates four adapters, two of them virtual displays.
    // Never take index 0 — always select by device type.
    auto deviceResult = vkb::PhysicalDeviceSelector{instance}
    .set_surface(surface)
    .set_minimum_version(1, 4)
    .prefer_gpu_device_type(vkb::PreferredDeviceType::discrete)
    .select();
    if (!deviceResult) {
        std::fprintf(stderr, "[SD] device: %s\n", deviceResult.error().message().c_str());
        return 1;
    }

    std::printf("[SD] GPU: %s\n", deviceResult.value().name.c_str());

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
    }

    vkDestroySurfaceKHR(instance.instance, surface, nullptr);
    vkb::destroy_instance(instance);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}