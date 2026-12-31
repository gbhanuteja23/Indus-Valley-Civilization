cmake_minimum_required(VERSION 3.22)
project(RealityTransformer
    VERSION 1.0.0
    DESCRIPTION "Decoupled Hybrid C++20/Python World Model, RL & OpenGL 4.6 Path-Traced Engine"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(RT_BUILD_SIM_CORE "Build headless C++20 simulation core (zero OpenGL/ImGui)" ON)
option(RT_BUILD_USD "Build zero-dependency OpenUSD (.usda) schema & state bridge library" ON)
option(RT_BUILD_TESTS "Build C++ unit, determinism, and throughput tests" ON)
option(RT_BUILD_PYTHON "Build nanobind zero-copy Python extension (_rt_core)" OFF)
option(RT_BUILD_INFERENCE "Build standalone ONNX Runtime C++ inference library" OFF)
option(RT_BUILD_RENDERER "Build OpenGL 4.6 PBR / Compute Path Tracer & ImGui Editor (Phase 4)" OFF)

# Wire locally cached FetchContent sources in third_party/deps/ for offline standalone builds
set(_RT_DEPS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/deps")
if(EXISTS "${_RT_DEPS_DIR}/joltphysics-src")
    set(FETCHCONTENT_SOURCE_DIR_JOLTPHYSICS "${_RT_DEPS_DIR}/joltphysics-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_RT_DEPS_DIR}/glfw-src")
    set(FETCHCONTENT_SOURCE_DIR_GLFW "${_RT_DEPS_DIR}/glfw-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_RT_DEPS_DIR}/glm-src")
    set(FETCHCONTENT_SOURCE_DIR_GLM "${_RT_DEPS_DIR}/glm-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_RT_DEPS_DIR}/imgui-src")
    set(FETCHCONTENT_SOURCE_DIR_IMGUI "${_RT_DEPS_DIR}/imgui-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_RT_DEPS_DIR}/tinyobjloader-src")
    set(FETCHCONTENT_SOURCE_DIR_TINYOBJLOADER "${_RT_DEPS_DIR}/tinyobjloader-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_RT_DEPS_DIR}/nlohmann_json-src")
    set(FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON "${_RT_DEPS_DIR}/nlohmann_json-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_RT_DEPS_DIR}/nanobind-src")
    set(FETCHCONTENT_SOURCE_DIR_NANOBIND "${_RT_DEPS_DIR}/nanobind-src" CACHE PATH "" FORCE)
endif()

if(RT_BUILD_TESTS)
    enable_testing()
endif()

if(RT_BUILD_SIM_CORE)
    add_subdirectory(cpp/rt_sim_core)
endif()

if(RT_BUILD_USD AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cpp/rt_usd/CMakeLists.txt")
    add_subdirectory(cpp/rt_usd)
endif()

if(RT_BUILD_PYTHON AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cpp/rt_py/CMakeLists.txt")
    add_subdirectory(cpp/rt_py)
endif()

if(RT_BUILD_INFERENCE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cpp/rt_inference/CMakeLists.txt")
    add_subdirectory(cpp/rt_inference)
endif()

if(RT_BUILD_RENDERER AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cpp/rt_renderer/CMakeLists.txt")
    add_subdirectory(cpp/rt_renderer)
endif()
