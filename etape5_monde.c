/*
 * Etape 5 : un petit monde en blocs (style Minecraft)
 *
 * Ce que fait ce programme :
 *  - genere un terrain avec des collines, des plages, des lacs et de la neige
 *  - decoupe le monde en "chunks" de 16 x 16 blocs, chacun avec son propre mesh
 *  - ne dessine que les faces visibles (celles qui touchent de l'air)
 *  - se deplace a la souris et au clavier (vol libre)
 *  - permet de casser et de poser des blocs
 *
 * Commandes :
 *  Z Q S D (ou W A S D) : avancer / reculer / gauche / droite
 *  Espace / Maj gauche  : monter / descendre
 *  Ctrl gauche          : courir
 *  Souris               : regarder autour de soi
 *  Clic gauche          : casser le bloc vise
 *  Clic droit           : poser un bloc (touches 1 a 5 pour choisir le type)
 *  Echap                : quitter
 */

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "math3d.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#ifndef ASSETS_DIR
#define ASSETS_DIR "textures"
#endif

/* ====================================================================== */
/* 1. CONSTANTES                                                          */
/* ====================================================================== */

#define TAILLE_CHUNK  16                          /* un chunk : 16 x 16 blocs au sol */
#define HAUTEUR       64                          /* hauteur du monde, en blocs      */
#define NB_CHUNKS     8                           /* le monde : 8 x 8 chunks         */
#define LARGEUR_MONDE (NB_CHUNKS * TAILLE_CHUNK)  /* 128 x 128 blocs                 */
#define NIVEAU_MER    26                          /* hauteur de l'eau                */
#define NIVEAU_NEIGE  38                          /* au-dessus : sommets enneiges    */
#define NB_TUILES     7                           /* nombre d'images dans l'atlas    */
#define PORTEE        6.0f                        /* distance max pour viser un bloc */
#define SENSIBILITE   0.0025f                     /* vitesse de la souris            */

/* Couleur du ciel (aussi utilisee pour le brouillard au loin) */
#define CIEL_R 0.53f
#define CIEL_G 0.75f
#define CIEL_B 0.95f

/* Les types de blocs. AIR vaut 0 : un monde "vide" est rempli de zeros. */
enum { AIR, HERBE, TERRE, PIERRE, SABLE, NEIGE, EAU, NB_TYPES };

static const char *NOMS[NB_TYPES] = {
    "air", "herbe", "terre", "pierre", "sable", "neige", "eau"
};

/* Quelle tuile de l'atlas pour chaque bloc : { dessus, cotes, dessous } */
static const int TUILES[NB_TYPES][3] = {
    [AIR]    = {0, 0, 0},
    [HERBE]  = {0, 1, 2},
    [TERRE]  = {2, 2, 2},
    [PIERRE] = {3, 3, 3},
    [SABLE]  = {4, 4, 4},
    [NEIGE]  = {5, 5, 5},
    [EAU]    = {6, 6, 6},
};

/* Les blocs que l'on peut poser (touches 1 a 5) */
static const unsigned char PLACABLES[5] = { HERBE, TERRE, PIERRE, SABLE, NEIGE };

/* ====================================================================== */
/* 2. SHADERS                                                             */
/* ====================================================================== */

static const char *vertex_src =
    "#version 330 core\n"
    "layout (location = 0) in vec3 aPos;\n"
    "layout (location = 1) in vec2 aUV;\n"
    "layout (location = 2) in float aShade;\n"
    "out vec2 vUV;\n"
    "out float vShade;\n"
    "out float vDist;\n"
    "uniform mat4 uVP;\n"
    "uniform vec3 uCam;\n"
    "void main() {\n"
    "    vUV = aUV;\n"
    "    vShade = aShade;\n"
    "    vDist = length(aPos - uCam);   /* distance a la camera */\n"
    "    gl_Position = uVP * vec4(aPos, 1.0);\n"
    "}\n";

static const char *fragment_src =
    "#version 330 core\n"
    "in vec2 vUV;\n"
    "in float vShade;\n"
    "in float vDist;\n"
    "out vec4 FragColor;\n"
    "uniform sampler2D uAtlas;\n"
    "uniform vec3 uFog;\n"
    "void main() {\n"
    "    vec3 couleur = texture(uAtlas, vUV).rgb * vShade;\n"
    "    /* brouillard : plus c'est loin, plus on se rapproche de la couleur du ciel */\n"
    "    float brume = clamp((vDist - 50.0) / 60.0, 0.0, 1.0);\n"
    "    FragColor = vec4(mix(couleur, uFog, brume), 1.0);\n"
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

/* ====================================================================== */
/* 3. TEXTURE (l'atlas : toutes les images de blocs dans un seul fichier) */
/* ====================================================================== */

static GLuint charger_atlas(const char *filename)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", ASSETS_DIR, filename);

    stbi_set_flip_vertically_on_load(1);

    int largeur, hauteur, canaux;
    unsigned char *data = stbi_load(path, &largeur, &hauteur, &canaux, 4);
    if (!data) {
        fprintf(stderr, "Impossible de charger la texture : %s\n", path);
        exit(EXIT_FAILURE);
    }
    printf("Atlas : %s (%dx%d)\n", path, largeur, hauteur);

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    /* GL_NEAREST : pas de lissage, on garde le style "pixels carres".
     * Pas de mipmaps : ils melangeraient les tuiles voisines de l'atlas. */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, largeur, hauteur, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, data);

    stbi_image_free(data);
    return texture;
}

/* ====================================================================== */
/* 4. LE MONDE : chunks et blocs                                          */
/* ====================================================================== */

typedef struct {
    unsigned char blocs[TAILLE_CHUNK][HAUTEUR][TAILLE_CHUNK];  /* x, y, z */
    GLuint vao, vbo;      /* le mesh de ce chunk sur le GPU    */
    int nb_sommets;       /* combien de sommets a dessiner     */
} Chunk;

/* Variable globale : initialisee a 0, donc tout le monde commence en AIR */
static Chunk monde[NB_CHUNKS][NB_CHUNKS];

/* Retourne le bloc aux coordonnees du monde (x, y, z), meme hors limites. */
static unsigned char get_bloc(int x, int y, int z)
{
    if (y < 0)        return PIERRE;   /* sous le monde : plein (pas de face dessous) */
    if (y >= HAUTEUR) return AIR;      /* au-dessus : vide */
    if (x < 0 || z < 0 || x >= LARGEUR_MONDE || z >= LARGEUR_MONDE)
        return AIR;                    /* hors du monde : vide */
    return monde[x / TAILLE_CHUNK][z / TAILLE_CHUNK]
                .blocs[x % TAILLE_CHUNK][y][z % TAILLE_CHUNK];
}

/* ====================================================================== */
/* 5. GENERATION DU TERRAIN (bruit de valeur)                             */
/* ====================================================================== */

/* Une "fonction de hachage" : transforme deux entiers en un nombre
 * d'allure aleatoire, mais toujours le meme pour les memes entiers. */
static unsigned int hash2(int x, int z)
{
    unsigned int h = (unsigned int)x * 374761393u + (unsigned int)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* Valeur pseudo-aleatoire entre 0 et 1 attachee a un point d'une grille */
static float valeur_grille(int x, int z)
{
    return (float)(hash2(x, z) & 0xFFFF) / 65535.0f;
}

/* Courbe qui adoucit les transitions : 0 -> 0, 1 -> 1, pente nulle aux bords */
static float lisser(float t)
{
    return t * t * (3.0f - 2.0f * t);
}

/* Bruit 2D : interpole entre les valeurs des 4 coins de la case de la grille */
static float bruit2d(float x, float z)
{
    int xi = (int)floorf(x);
    int zi = (int)floorf(z);
    float tx = lisser(x - (float)xi);
    float tz = lisser(z - (float)zi);

    float a = valeur_grille(xi,     zi);
    float b = valeur_grille(xi + 1, zi);
    float c = valeur_grille(xi,     zi + 1);
    float d = valeur_grille(xi + 1, zi + 1);

    float haut = a + (b - a) * tx;
    float bas  = c + (d - c) * tx;
    return haut + (bas - haut) * tz;
}

/* Hauteur du sol en (x, z) : on additionne 4 bruits de plus en plus fins
 * (de gros reliefs, puis des details de plus en plus petits). */
static int hauteur_terrain(int x, int z)
{
    float somme = 0.0f, amplitude = 1.0f, total = 0.0f;
    float frequence = 1.0f / 40.0f;

    for (int i = 0; i < 4; i++) {
        somme += bruit2d((float)x * frequence, (float)z * frequence) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;
        frequence *= 2.0f;
    }

    float n = somme / total;                               /* entre 0 et 1 */
    int h = (int)((float)(NIVEAU_MER + 4) + (n - 0.5f) * 44.0f);
    if (h < 2)           h = 2;
    if (h > HAUTEUR - 2) h = HAUTEUR - 2;
    return h;
}

static void generer_terrain(void)
{
    for (int wx = 0; wx < LARGEUR_MONDE; wx++) {
        for (int wz = 0; wz < LARGEUR_MONDE; wz++) {
            int h = hauteur_terrain(wx, wz);
            Chunk *c = &monde[wx / TAILLE_CHUNK][wz / TAILLE_CHUNK];
            int lx = wx % TAILLE_CHUNK;
            int lz = wz % TAILLE_CHUNK;
            int plage = (h <= NIVEAU_MER + 1);

            for (int y = 0; y <= h; y++) {
                unsigned char b;
                if (y == h)
                    b = plage ? SABLE : (h >= NIVEAU_NEIGE ? NEIGE : HERBE);
                else if (y >= h - 3)
                    b = plage ? SABLE : TERRE;
                else
                    b = PIERRE;
                c->blocs[lx][y][lz] = b;
            }
            /* de l'eau dans les creux, jusqu'au niveau de la mer */
            for (int y = h + 1; y <= NIVEAU_MER; y++)
                c->blocs[lx][y][lz] = EAU;
        }
    }
}

/* ====================================================================== */
/* 6. CONSTRUCTION DU MESH D'UN CHUNK                                     */
/* ====================================================================== */

/* Ordre des faces : 0:+X  1:-X  2:+Y(dessus)  3:-Y(dessous)  4:+Z  5:-Z */

/* Les 4 coins de chaque face d'un cube unite, dans l'ordre :
 * bas-gauche, bas-droite, haut-droite, haut-gauche (vus de l'exterieur,
 * sens inverse des aiguilles d'une montre : c'est l'avant de la face). */
static const int FACES[6][4][3] = {
    /* +X */ {{1,0,1}, {1,0,0}, {1,1,0}, {1,1,1}},
    /* -X */ {{0,0,0}, {0,0,1}, {0,1,1}, {0,1,0}},
    /* +Y */ {{0,1,1}, {1,1,1}, {1,1,0}, {0,1,0}},
    /* -Y */ {{0,0,0}, {1,0,0}, {1,0,1}, {0,0,1}},
    /* +Z */ {{0,0,1}, {1,0,1}, {1,1,1}, {0,1,1}},
    /* -Z */ {{1,0,0}, {0,0,0}, {0,1,0}, {1,1,0}},
};

/* Le bloc voisin a regarder pour chaque face */
static const int VOISIN[6][3] = {
    {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}
};

/* Luminosite de chaque face : le dessus est clair, le dessous sombre.
 * Cela donne du relief sans calcul d'eclairage. */
static const float OMBRE[6] = { 0.65f, 0.65f, 1.0f, 0.5f, 0.8f, 0.8f };

/* Un tableau de floats qui grandit automatiquement */
typedef struct {
    float *d;
    int n;      /* nombre de floats utilises */
    int cap;    /* nombre de floats disponibles */
} Tampon;

static void tampon_ajouter(Tampon *t, const float *valeurs, int nb)
{
    if (t->n + nb > t->cap) {
        int cap = t->cap ? t->cap : 4096;
        while (cap < t->n + nb)
            cap *= 2;
        float *nouveau = realloc(t->d, (size_t)cap * sizeof(float));
        if (!nouveau) {
            fprintf(stderr, "Plus de memoire\n");
            exit(EXIT_FAILURE);
        }
        t->d = nouveau;
        t->cap = cap;
    }
    memcpy(t->d + t->n, valeurs, (size_t)nb * sizeof(float));
    t->n += nb;
}

/* Ajoute une face (2 triangles = 6 sommets) pour le bloc (x, y, z).
 * Chaque sommet : x, y, z, u, v, luminosite  (6 floats). */
static void ajouter_face(Tampon *t, int x, int y, int z, int face, int tuile)
{
    /* Position de la tuile dans l'atlas. On rentre un peu a l'interieur
     * (0.02 / 0.98) pour ne jamais lire un pixel de la tuile voisine. */
    float u0 = ((float)tuile + 0.02f) / (float)NB_TUILES;
    float u1 = ((float)tuile + 0.98f) / (float)NB_TUILES;
    float v0 = 0.02f;
    float v1 = 0.98f;
    const float uv[4][2] = { {u0, v0}, {u1, v0}, {u1, v1}, {u0, v1} };

    float s[4][6];
    for (int i = 0; i < 4; i++) {
        s[i][0] = (float)(x + FACES[face][i][0]);
        s[i][1] = (float)(y + FACES[face][i][1]);
        s[i][2] = (float)(z + FACES[face][i][2]);
        s[i][3] = uv[i][0];
        s[i][4] = uv[i][1];
        s[i][5] = OMBRE[face];
    }

    /* triangle 1 : bas-gauche, bas-droite, haut-droite */
    tampon_ajouter(t, s[0], 6);
    tampon_ajouter(t, s[1], 6);
    tampon_ajouter(t, s[2], 6);
    /* triangle 2 : haut-droite, haut-gauche, bas-gauche */
    tampon_ajouter(t, s[2], 6);
    tampon_ajouter(t, s[3], 6);
    tampon_ajouter(t, s[0], 6);
}

/* Cree le VAO et le VBO d'un chunk (une seule fois) */
static void chunk_creer_gl(Chunk *c)
{
    glGenVertexArrays(1, &c->vao);
    glGenBuffers(1, &c->vbo);

    glBindVertexArray(c->vao);
    glBindBuffer(GL_ARRAY_BUFFER, c->vbo);

    const GLsizei stride = 6 * sizeof(float);
    /* attribut 0 : position */
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
    glEnableVertexAttribArray(0);
    /* attribut 1 : coordonnees de texture */
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    /* attribut 2 : luminosite de la face */
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (void *)(5 * sizeof(float)));
    glEnableVertexAttribArray(2);
}

/* (Re)construit le mesh d'un chunk : on parcourt tous ses blocs et on
 * ne garde que les faces qui touchent de l'air. C'est LA optimisation
 * qui rend un monde de blocs possible. */
static void chunk_construire(int cx, int cz)
{
    Chunk *c = &monde[cx][cz];
    Tampon t = { NULL, 0, 0 };

    for (int x = 0; x < TAILLE_CHUNK; x++) {
        for (int y = 0; y < HAUTEUR; y++) {
            for (int z = 0; z < TAILLE_CHUNK; z++) {
                unsigned char bloc = c->blocs[x][y][z];
                if (bloc == AIR)
                    continue;

                int wx = cx * TAILLE_CHUNK + x;   /* coordonnees dans le monde */
                int wz = cz * TAILLE_CHUNK + z;

                for (int f = 0; f < 6; f++) {
                    int nx = wx + VOISIN[f][0];
                    int ny = y  + VOISIN[f][1];
                    int nz = wz + VOISIN[f][2];
                    if (get_bloc(nx, ny, nz) != AIR)
                        continue;                 /* face cachee : on la saute */

                    int zone = (f == 2) ? 0 : (f == 3) ? 2 : 1;  /* dessus, dessous, cote */
                    ajouter_face(&t, wx, y, wz, f, TUILES[bloc][zone]);
                }
            }
        }
    }

    glBindVertexArray(c->vao);
    glBindBuffer(GL_ARRAY_BUFFER, c->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)t.n * sizeof(float)),
                 t.d, GL_DYNAMIC_DRAW);
    c->nb_sommets = t.n / 6;
    free(t.d);
}

/* ====================================================================== */
/* 7. CASSER ET POSER DES BLOCS                                           */
/* ====================================================================== */

/* Change un bloc, puis reconstruit le chunk (et les voisins si on est au bord) */
static void changer_bloc(int x, int y, int z, unsigned char type)
{
    if (y < 0 || y >= HAUTEUR || x < 0 || z < 0 ||
        x >= LARGEUR_MONDE || z >= LARGEUR_MONDE)
        return;

    int cx = x / TAILLE_CHUNK, lx = x % TAILLE_CHUNK;
    int cz = z / TAILLE_CHUNK, lz = z % TAILLE_CHUNK;
    monde[cx][cz].blocs[lx][y][lz] = type;

    chunk_construire(cx, cz);
    /* Un bloc au bord d'un chunk peut changer les faces visibles du voisin */
    if (lx == 0 && cx > 0)                       chunk_construire(cx - 1, cz);
    if (lx == TAILLE_CHUNK - 1 && cx < NB_CHUNKS - 1) chunk_construire(cx + 1, cz);
    if (lz == 0 && cz > 0)                       chunk_construire(cx, cz - 1);
    if (lz == TAILLE_CHUNK - 1 && cz < NB_CHUNKS - 1) chunk_construire(cx, cz + 1);
}

/* Lance un "rayon" depuis la camera dans la direction du regard, par petits
 * pas, jusqu'a trouver un bloc plein. Retourne 1 si on en a trouve un :
 *  - cible : le bloc touche
 *  - avant : la case vide juste devant (la ou on poserait un bloc) */
static int viser(const float pos[3], const float dir[3], int cible[3], int avant[3])
{
    int prec[3] = { (int)floorf(pos[0]), (int)floorf(pos[1]), (int)floorf(pos[2]) };

    for (float t = 0.0f; t < PORTEE; t += 0.02f) {
        int x = (int)floorf(pos[0] + dir[0] * t);
        int y = (int)floorf(pos[1] + dir[1] * t);
        int z = (int)floorf(pos[2] + dir[2] * t);

        if (x == prec[0] && y == prec[1] && z == prec[2])
            continue;                             /* meme case que tout a l'heure */

        unsigned char b = get_bloc(x, y, z);
        if (b != AIR && b != EAU) {               /* on vise a travers l'eau */
            cible[0] = x;     cible[1] = y;     cible[2] = z;
            avant[0] = prec[0]; avant[1] = prec[1]; avant[2] = prec[2];
            return 1;
        }
        prec[0] = x; prec[1] = y; prec[2] = z;
    }
    return 0;
}

/* ====================================================================== */
/* 8. AFFICHAGE DU VISEUR                                                 */
/* ====================================================================== */

/* Astuce rapide : on "efface" deux petits rectangles blancs au centre de
 * l'ecran (glScissor limite l'effacement a un rectangle). */
static void dessiner_viseur(int largeur, int hauteur)
{
    int cx = largeur / 2;
    int cy = hauteur / 2;

    glEnable(GL_SCISSOR_TEST);
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glScissor(cx - 10, cy - 1, 20, 2);
    glClear(GL_COLOR_BUFFER_BIT);
    glScissor(cx - 1, cy - 10, 2, 20);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
}

static void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

/* ====================================================================== */
/* 9. PROGRAMME PRINCIPAL                                                 */
/* ====================================================================== */

int main(void)
{
    if (!glfwInit()) {
        fprintf(stderr, "Impossible d'initialiser GLFW\n");
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);              /* anti-crenelage (si disponible) */

    GLFWwindow *window = glfwCreateWindow(1280, 720, "Etape 5 : monde", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Impossible de creer la fenetre\n");
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);                          /* synchronise avec l'ecran */
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    /* La souris disparait et reste captee par la fenetre */
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        fprintf(stderr, "Impossible d'initialiser GLEW\n");
        return EXIT_FAILURE;
    }

    printf("OpenGL : %s\n", glGetString(GL_VERSION));
    printf("GPU    : %s\n", glGetString(GL_RENDERER));

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);                       /* ne pas dessiner l'arriere des faces */
    glEnable(GL_MULTISAMPLE);

    GLuint program = create_program();
    GLuint atlas = charger_atlas("atlas.png");

    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "uAtlas"), 0);
    glUniform3f(glGetUniformLocation(program, "uFog"), CIEL_R, CIEL_G, CIEL_B);
    GLint loc_vp  = glGetUniformLocation(program, "uVP");
    GLint loc_cam = glGetUniformLocation(program, "uCam");

    /* Creation du monde */
    generer_terrain();
    long total_sommets = 0;
    for (int cx = 0; cx < NB_CHUNKS; cx++) {
        for (int cz = 0; cz < NB_CHUNKS; cz++) {
            chunk_creer_gl(&monde[cx][cz]);
            chunk_construire(cx, cz);
            total_sommets += monde[cx][cz].nb_sommets;
        }
    }
    printf("Monde : %d x %d blocs, %ld triangles\n",
           LARGEUR_MONDE, LARGEUR_MONDE, total_sommets / 3);

    /* La camera */
    float pos[3] = { LARGEUR_MONDE / 2.0f, 58.0f, LARGEUR_MONDE / 2.0f };
    float yaw = 0.0f;
    float pitch = -0.3f;

    /* Etat de la souris et des touches */
    int premiere_image = 1;
    double souris_x = 0.0, souris_y = 0.0;
    int bouton_g_avant = 0, bouton_d_avant = 0;
    int selection = 0;                            /* index dans PLACABLES */

    /* Temps */
    double temps_avant = glfwGetTime();
    double temps_titre = temps_avant;
    int images = 0;

    while (!glfwWindowShouldClose(window)) {
        /* --- Le temps ecoule depuis la derniere image --- */
        double maintenant = glfwGetTime();
        float dt = (float)(maintenant - temps_avant);
        temps_avant = maintenant;
        if (dt > 0.1f)
            dt = 0.1f;                            /* evite les gros sauts apres une pause */

        /* --- Clavier --- */
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        for (int i = 0; i < 5; i++)
            if (glfwGetKey(window, GLFW_KEY_1 + i) == GLFW_PRESS)
                selection = i;

        /* --- Souris : tourner la camera --- */
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        if (premiere_image) {                     /* evite un saut au demarrage */
            souris_x = mx;
            souris_y = my;
            premiere_image = 0;
        }
        yaw   -= (float)(mx - souris_x) * SENSIBILITE;
        pitch -= (float)(my - souris_y) * SENSIBILITE;
        souris_x = mx;
        souris_y = my;
        if (pitch >  1.55f) pitch =  1.55f;       /* on ne se retourne pas la tete */
        if (pitch < -1.55f) pitch = -1.55f;

        /* --- Clavier : se deplacer --- */
        float vitesse = 8.0f;                     /* blocs par seconde */
        if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
            vitesse *= 3.0f;

        /* Directions a plat (on ignore le pitch pour avancer) */
        float avance_x = -sinf(yaw), avance_z = -cosf(yaw);
        float droite_x =  cosf(yaw), droite_z = -sinf(yaw);

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {   /* Z sur AZERTY */
            pos[0] += avance_x * vitesse * dt;
            pos[2] += avance_z * vitesse * dt;
        }
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
            pos[0] -= avance_x * vitesse * dt;
            pos[2] -= avance_z * vitesse * dt;
        }
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
            pos[0] += droite_x * vitesse * dt;
            pos[2] += droite_z * vitesse * dt;
        }
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {   /* Q sur AZERTY */
            pos[0] -= droite_x * vitesse * dt;
            pos[2] -= droite_z * vitesse * dt;
        }
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
            pos[1] += vitesse * dt;
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
            pos[1] -= vitesse * dt;

        /* --- Viser, casser, poser --- */
        float dir[3] = {                          /* ou regarde la camera */
            -cosf(pitch) * sinf(yaw),
             sinf(pitch),
            -cosf(pitch) * cosf(yaw)
        };
        int cible[3], avant[3];
        int vise = viser(pos, dir, cible, avant);

        int g = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        int d = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;

        /* On agit seulement au moment ou le bouton est enfonce
         * (pas a chaque image tant qu'il reste enfonce). */
        if (g && !bouton_g_avant && vise)
            changer_bloc(cible[0], cible[1], cible[2], AIR);

        if (d && !bouton_d_avant && vise) {
            unsigned char b = get_bloc(avant[0], avant[1], avant[2]);
            int dans_camera = avant[0] == (int)floorf(pos[0]) &&
                              avant[1] == (int)floorf(pos[1]) &&
                              avant[2] == (int)floorf(pos[2]);
            if ((b == AIR || b == EAU) && !dans_camera)
                changer_bloc(avant[0], avant[1], avant[2], PLACABLES[selection]);
        }
        bouton_g_avant = g;
        bouton_d_avant = d;

        /* --- Matrices --- */
        int largeur, hauteur;
        glfwGetFramebufferSize(window, &largeur, &hauteur);
        if (hauteur == 0)
            hauteur = 1;

        /* Meme formule qu'a l'etape 4 : vue = Rx(-pitch) * Ry(-yaw) * T(-position) */
        mat4 vue = mat4_mul(
            mat4_rotate(-pitch, 1.0f, 0.0f, 0.0f),
            mat4_mul(
                mat4_rotate(-yaw, 0.0f, 1.0f, 0.0f),
                mat4_translate(-pos[0], -pos[1], -pos[2])));
        mat4 projection = mat4_perspective(radians(70.0f),
                                           (float)largeur / (float)hauteur,
                                           0.1f, 300.0f);
        mat4 vp = mat4_mul(projection, vue);

        /* --- Dessin --- */
        glClearColor(CIEL_R, CIEL_G, CIEL_B, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(program);
        glUniformMatrix4fv(loc_vp, 1, GL_FALSE, vp.m);
        glUniform3f(loc_cam, pos[0], pos[1], pos[2]);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlas);

        for (int cx = 0; cx < NB_CHUNKS; cx++) {
            for (int cz = 0; cz < NB_CHUNKS; cz++) {
                Chunk *c = &monde[cx][cz];
                glBindVertexArray(c->vao);
                glDrawArrays(GL_TRIANGLES, 0, c->nb_sommets);
            }
        }

        dessiner_viseur(largeur, hauteur);

        glfwSwapBuffers(window);
        glfwPollEvents();

        /* --- Infos dans le titre de la fenetre (4 fois par seconde) --- */
        images++;
        if (maintenant - temps_titre >= 0.25) {
            char titre[256];
            snprintf(titre, sizeof(titre),
                     "Etape 5 : monde | %d FPS | x=%.0f y=%.0f z=%.0f | bloc a poser : %s (touches 1-5)",
                     (int)((double)images / (maintenant - temps_titre) + 0.5),
                     pos[0], pos[1], pos[2], NOMS[PLACABLES[selection]]);
            glfwSetWindowTitle(window, titre);
            temps_titre = maintenant;
            images = 0;
        }
    }

    /* Nettoyage */
    for (int cx = 0; cx < NB_CHUNKS; cx++) {
        for (int cz = 0; cz < NB_CHUNKS; cz++) {
            glDeleteVertexArrays(1, &monde[cx][cz].vao);
            glDeleteBuffers(1, &monde[cx][cz].vbo);
        }
    }
    glDeleteTextures(1, &atlas);
    glDeleteProgram(program);
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}