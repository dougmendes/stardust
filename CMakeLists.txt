cmake_minimum_required(VERSION 3.25)
project(stardust LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/CPM.cmake)

find_package(Vulkan REQUIRED)

CPMAddPackage(
        NAME glfw
        GITHUB_REPOSITORY glfw/glfw
        GIT_TAG 3.5.1
        OPTIONS
        "GLFW_BUILD_DOCS OFF"
        "GLFW_BUILD_TESTS OFF"
        "GLFW_BUILD_EXAMPLES OFF"
)

CPMAddPackage(
        NAME vk-bootstrap
        GITHUB_REPOSITORY charles-lunarg/vk-bootstrap
        GIT_TAG v1.4.363
)

add_executable(stardust src/main.cpp
        src/main.cpp
)

target_link_libraries(stardust PRIVATE
        Vulkan::Vulkan
        glfw
        vk-bootstrap::vk-bootstrap
)

if(MSVC)
    target_compile_options(stardust PRIVATE /W4 /permissive- /utf-8)
endif()