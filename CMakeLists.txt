cmake_minimum_required(VERSION 3.16)
project(opengl_projet C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)

# Etape 1 : triangle colore
add_executable(triangle etape1_triangle.c)
target_compile_options(triangle PRIVATE -Wall -Wextra)
target_link_libraries(triangle PRIVATE OpenGL::GL glfw GLEW::GLEW)

# Etape 2 : carre texture
add_executable(carre etape2_carre.c)
target_compile_options(carre PRIVATE -Wall -Wextra)
target_compile_definitions(carre PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/textures")
target_link_libraries(carre PRIVATE OpenGL::GL glfw GLEW::GLEW)

# Etape 3 : cube 3D qui tourne
add_executable(cube etape3_cube.c)
target_compile_options(cube PRIVATE -Wall -Wextra)
target_compile_definitions(cube PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/textures")
target_link_libraries(cube PRIVATE OpenGL::GL glfw GLEW::GLEW)

# Etape 4: implementation de camera
add_executable(camera etape4_camera.c)
target_compile_options(camera PRIVATE -Wall -Wextra)
target_compile_definitions(camera PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/textures")
target_link_libraries(camera PRIVATE OpenGL::GL glfw GLEW::GLEW)

# Etape 5: implementation d'un monde
add_executable(monde etape5_monde.c)
target_compile_options(monde PRIVATE -Wall -Wextra)
target_compile_definitions(monde PRIVATE ASSETS_DIR="${CMAKE_SOURCE_DIR}/textures")
target_link_libraries(monde PRIVATE OpenGL::GL glfw GLEW::GLEW)

# Sous Linux, stb_image et math3d.h ont besoin de la bibliotheque mathematique (libm)
if(UNIX)
    target_link_libraries(carre PRIVATE m)
    target_link_libraries(cube PRIVATE m)
    target_link_libraries(camera PRIVATE m)
    target_link_libraries(monde PRIVATE m)
endif()