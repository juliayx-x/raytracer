cmake_minimum_required(VERSION 3.16)
project(raytracer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(raytracer src/main.cc
        src/vec3.h
        src/color.h
        src/ray.h
        src/rtweekend.h
        src/interval.h
        src/aabb.h
        src/hittable.h
        src/texture.h
        src/perlin.h
        src/image.h
        src/sphere.h
        src/triangle.h
        src/quad.h
        src/instance.h
        src/onb.h
        src/pdf.h
        src/obj_loader.h
        src/hittable_list.h
        src/bvh.h
        src/json.h
        src/scene_loader.h
        src/camera.h
        src/material.h
        src/thread_pool.h)
target_compile_options(raytracer PRIVATE -Wall -Wextra)

# tune for this machine's cpu. off by default: the binary may not run on other cpus.
# no -ffast-math on purpose, it breaks the nan checks and the byte-identical renders
option(NATIVE_CPU "Compile for the host cpu (-mcpu=native / -march=native)" OFF)
if(NATIVE_CPU)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm|aarch64|ARM64")
        target_compile_options(raytracer PRIVATE -mcpu=native)
    else()
        target_compile_options(raytracer PRIVATE -march=native)
    endif()
endif()

# SIMD=OFF builds the box test with the scalar fallback, for comparing against the vector one
option(SIMD "Use vector extensions for the bvh box test" ON)
if(NOT SIMD)
    target_compile_definitions(raytracer PRIVATE RT_NO_SIMD)
endif()

find_package(Threads REQUIRED)
target_link_libraries(raytracer PRIVATE Threads::Threads)

option(ENABLE_TSAN "Build with ThreadSanitizer" OFF)
if(ENABLE_TSAN)
    target_compile_options(raytracer PRIVATE -fsanitize=thread -g)
    target_link_options(raytracer PRIVATE -fsanitize=thread)
endif()

# unit tests: ctest, or run ./raytracer_tests directly
enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cc)
add_executable(raytracer_tests ${TEST_SOURCES})
target_include_directories(raytracer_tests PRIVATE src)
target_compile_options(raytracer_tests PRIVATE -Wall -Wextra)
target_link_libraries(raytracer_tests PRIVATE Threads::Threads)
add_test(NAME unit COMMAND raytracer_tests)
