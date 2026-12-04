cmake_minimum_required(VERSION 3.18)

# ---------- CUDA 架构（放在 project 之前，提前固定算力，避免工具链探测滞后导致架构未生效）----------
set(CMAKE_CUDA_ARCHITECTURES 87)

project(task1_array_square LANGUAGES CXX CUDA)

# ---------- 语言标准 ----------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CUDA_STANDARD 17)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)

# ---------- 默认 Release ----------
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---------- 编译选项 ----------
set(CMAKE_CXX_FLAGS_RELEASE "-O3")
set(CMAKE_CUDA_FLAGS_RELEASE "-O3")

# ---------- 依赖 ----------
find_package(CUDAToolkit REQUIRED)

# ---------- 目标 ----------
add_executable(array_square
    main.cpp
    square.cu
)

target_include_directories(array_square PRIVATE ${PROJECT_SOURCE_DIR})

target_link_libraries(array_square PRIVATE
    CUDA::cudart
)
