cmake_minimum_required(VERSION 3.16)
project(opengl_projet C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)

add_executable(triangle main.c)
target_compile_options(triangle PRIVATE -Wall -Wextra)
target_link_libraries(triangle PRIVATE OpenGL::GL glfw GLEW::GLEW)