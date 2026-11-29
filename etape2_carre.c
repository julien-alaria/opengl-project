/*
 * Etape 2 : un carre texture avec OpenGL 3.3 (core profile)
 *
 * Nouveautes par rapport a l'etape 1 :
 *  - une texture (image PNG chargee avec stb_image)
 *  - des coordonnees de texture (UV) pour chaque sommet
 *  - un EBO (Element Buffer Object) : 4 sommets + 6 indices = 2 triangles
 */

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* Dossier des textures : defini par CMake (chemin absolu vers le projet) */
#ifndef ASSETS_DIR
#define ASSETS_DIR "textures"
#endif

/* ---------- Shaders ---------- */

static const char *vertex_src =
    "#version 330 core\n"
    "layout (location = 0) in vec3 aPos;\n"
    "layout (location = 1) in vec3 aColor;\n"
    "layout (location = 2) in vec2 aTexCoord;\n"
    "out vec3 vColor;\n"
    "out vec2 vTexCoord;\n"
    "void main() {\n"
    "    vColor = aColor;\n"
    "    vTexCoord = aTexCoord;\n"
    "    gl_Position = vec4(aPos, 1.0);\n"
    "}\n";

static const char *fragment_src =
    "#version 330 core\n"
    "in vec3 vColor;\n"
    "in vec2 vTexCoord;\n"
    "out vec4 FragColor;\n"
    "uniform sampler2D uTexture;\n"
    "void main() {\n"
    "    /* couleur de la texture multipliee par la couleur du sommet */\n"
    "    FragColor = texture(uTexture, vTexCoord) * vec4(vColor, 1.0);\n"
    "}\n";

static GLuint compile_shader(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "Erreur de compilation du shader :\n%s\n", log);
        exit(EXIT_FAILURE);
    }
    return shader;
}

static GLuint create_program(void)
{
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vertex_src);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fragment_src);

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(program, sizeof(log), NULL, log);
        fprintf(stderr, "Erreur de link du programme :\n%s\n", log);
        exit(EXIT_FAILURE);
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

/* Charge une image et en fait une texture OpenGL. Retourne l'identifiant. */
static GLuint load_texture(const char *filename)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", ASSETS_DIR, filename);

    /* OpenGL attend l'image "de bas en haut", les fichiers sont "de haut en bas" */
    stbi_set_flip_vertically_on_load(1);

    int width, height, channels;
    /* On force 4 canaux (RGBA) pour simplifier : meme format pour toutes les images */
    unsigned char *data = stbi_load(path, &width, &height, &channels, 4);
    if (!data) {
        fprintf(stderr, "Impossible de charger la texture : %s\n", path);
        exit(EXIT_FAILURE);
    }
    printf("Texture : %s (%dx%d)\n", path, width, height);

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    /* Que faire si les UV sortent de [0,1] : repeter l'image */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    /* Filtrage : lisse quand on agrandit, mipmaps quand on reduit */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(data);
    return texture;
}

static void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

int main(void)
{
    if (!glfwInit()) {
        fprintf(stderr, "Impossible d'initialiser GLFW\n");
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(800, 600, "Etape 2 : carre texture", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Impossible de creer la fenetre\n");
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        fprintf(stderr, "Impossible d'initialiser GLEW\n");
        return EXIT_FAILURE;
    }

    printf("OpenGL : %s\n", glGetString(GL_VERSION));
    printf("GPU    : %s\n", glGetString(GL_RENDERER));

    GLuint program = create_program();
    GLuint texture = load_texture("brique.png");

    /* 4 sommets : position (x,y,z) + couleur (r,g,b) + coordonnees texture (u,v)
     * Couleur blanche = la texture garde ses couleurs d'origine.
     * Essaie de changer ces couleurs pour teinter la texture ! */
    float vertices[] = {
        /* position            couleur           UV        */
         0.5f,  0.5f, 0.0f,    1.0f, 1.0f, 1.0f, 1.0f, 1.0f,   /* haut droite  */
         0.5f, -0.5f, 0.0f,    1.0f, 1.0f, 1.0f, 1.0f, 0.0f,   /* bas droite   */
        -0.5f, -0.5f, 0.0f,    1.0f, 1.0f, 1.0f, 0.0f, 0.0f,   /* bas gauche   */
        -0.5f,  0.5f, 0.0f,    1.0f, 1.0f, 1.0f, 0.0f, 1.0f    /* haut gauche  */
    };

    /* Le carre = 2 triangles, qui partagent 2 sommets */
    unsigned int indices[] = {
        0, 1, 3,   /* premier triangle  */
        1, 2, 3    /* deuxieme triangle */
    };

    GLuint vao, vbo, ebo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    /* L'EBO est memorise dans le VAO : ne pas le "unbind" avant le VAO */
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    const GLsizei stride = 8 * sizeof(float);
    /* attribut 0 : position */
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
    glEnableVertexAttribArray(0);
    /* attribut 1 : couleur */
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    /* attribut 2 : coordonnees de texture */
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void *)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    /* Le sampler "uTexture" lit l'unite de texture 0 */
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "uTexture"), 0);

    while (!glfwWindowShouldClose(window)) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);

        glUseProgram(program);
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteBuffers(1, &ebo);
    glDeleteTextures(1, &texture);
    glDeleteProgram(program);
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}