/*
 * Etape 3 : un cube 3D texture qui tourne
 *
 * Nouveautes par rapport a l'etape 2 :
 *  - des matrices (modele, vue, projection) pour passer du monde 3D a l'ecran
 *  - le test de profondeur (depth test) : les faces proches cachent les lointaines
 *  - l'animation : on utilise le temps ecoule pour faire tourner le cube
 */

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>

#include "math3d.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#ifndef ASSETS_DIR
#define ASSETS_DIR "textures"
#endif

/* ---------- Shaders ---------- */

static const char *vertex_src =
    "#version 330 core\n"
    "layout (location = 0) in vec3 aPos;\n"
    "layout (location = 1) in vec2 aTexCoord;\n"
    "out vec2 vTexCoord;\n"
    "uniform mat4 uMVP;\n"
    "void main() {\n"
    "    vTexCoord = aTexCoord;\n"
    "    /* la matrice MVP transforme la position 3D en position a l'ecran */\n"
    "    gl_Position = uMVP * vec4(aPos, 1.0);\n"
    "}\n";

static const char *fragment_src =
    "#version 330 core\n"
    "in vec2 vTexCoord;\n"
    "out vec4 FragColor;\n"
    "uniform sampler2D uTexture;\n"
    "void main() {\n"
    "    FragColor = texture(uTexture, vTexCoord);\n"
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

static GLuint load_texture(const char *filename)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", ASSETS_DIR, filename);

    stbi_set_flip_vertically_on_load(1);

    int width, height, channels;
    unsigned char *data = stbi_load(path, &width, &height, &channels, 4);
    if (!data) {
        fprintf(stderr, "Impossible de charger la texture : %s\n", path);
        exit(EXIT_FAILURE);
    }
    printf("Texture : %s (%dx%d)\n", path, width, height);

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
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

    GLFWwindow *window = glfwCreateWindow(800, 600, "Etape 3 : cube 3D", NULL, NULL);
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

    /* Sans ceci, les faces sont dessinees dans l'ordre du tableau,
     * et une face lointaine peut recouvrir une face proche. */
    glEnable(GL_DEPTH_TEST);

    GLuint program = create_program();
    GLuint texture = load_texture("brique.png");

    /* Un cube = 6 faces x 2 triangles x 3 sommets = 36 sommets.
     * Chaque sommet : position (x, y, z) + coordonnees de texture (u, v). */
    float vertices[] = {
        /* face avant (z = +0.5) */
        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f,

        /* face arriere (z = -0.5) */
         0.5f, -0.5f, -0.5f,  0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f, 0.0f,

        /* face gauche (x = -0.5) */
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,  1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,

        /* face droite (x = +0.5) */
         0.5f, -0.5f,  0.5f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  0.0f, 0.0f,

        /* face dessus (y = +0.5) */
        -0.5f,  0.5f,  0.5f,  0.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f, 0.0f,

        /* face dessous (y = -0.5) */
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  1.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f
    };

    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    const GLsizei stride = 5 * sizeof(float);
    /* attribut 0 : position */
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
    glEnableVertexAttribArray(0);
    /* attribut 1 : coordonnees de texture */
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "uTexture"), 0);
    GLint loc_mvp = glGetUniformLocation(program, "uMVP");

    float yaw = 0.0f;
    float pitch = 0.5f;
    float position[3] = {0.0f, 0.0f, 3.0f};

    while (!glfwWindowShouldClose(window)) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        /* Taille actuelle de la fenetre (pour garder les bonnes proportions) */
        int largeur, hauteur;
        glfwGetFramebufferSize(window, &largeur, &hauteur);
        if (hauteur == 0)
            hauteur = 1; /* fenetre reduite : evite une division par zero */

        float temps = (float)glfwGetTime();

        /* MODELE : place et oriente le cube dans le monde.
         * Le cube tourne a 50 degres par seconde autour d'un axe incline. */
        mat4 modele = mat4_rotate(radians(50.0f) * temps, 0.5f, 1.0f, 0.0f);

        /* VUE : la camera. Au lieu de deplacer la camera vers l'arriere,
         * on recule tout le monde de 3 unites (c'est equivalent). */
        mat4 vue = mat4_mul(
        mat4_rotate(-pitch, 1.0f, 0.0f, 0.0f),
        mat4_mul(
        mat4_rotate(-yaw, 0.0f, 1.0f, 0.0f),
        mat4_translate(-position[0], -position[1], -position[2])));

        /* PROJECTION : la perspective (champ de vision de 45 degres). */
        mat4 projection = mat4_perspective(radians(45.0f),
                                           (float)largeur / (float)hauteur,
                                           0.1f, 100.0f);

        /* On combine les trois (l'ordre compte : de droite a gauche). */
        mat4 mvp = mat4_mul(projection, mat4_mul(vue, modele));

        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(program);
        glUniformMatrix4fv(loc_mvp, 1, GL_FALSE, mvp.m);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 36);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteTextures(1, &texture);
    glDeleteProgram(program);
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}