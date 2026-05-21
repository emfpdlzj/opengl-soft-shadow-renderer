cmake_minimum_required(VERSION 3.16)

project(SoftShadowRenderer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

add_executable(soft-shadow-renderer
    src/main.cpp
    src/j3a.cpp
)

target_include_directories(soft-shadow-renderer PRIVATE src)
target_link_libraries(soft-shadow-renderer PRIVATE glfw glm::glm OpenGL::GL)

if(APPLE)
    target_compile_definitions(soft-shadow-renderer PRIVATE GL_SILENCE_DEPRECATION)
endif()

add_custom_command(TARGET soft-shadow-renderer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:soft-shadow-renderer>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/shaders
            $<TARGET_FILE_DIR:soft-shadow-renderer>/shaders
)
