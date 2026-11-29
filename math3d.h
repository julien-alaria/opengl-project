/*
 * math3d.h : un tout petit module de maths 3D (matrices 4x4)
 *
 * Les matrices sont stockees "par colonnes", comme OpenGL l'attend :
 * l'element ligne r, colonne c est m[c * 4 + r].
 *
 * Utilisation typique :
 *   mat4 mvp = mat4_mul(projection, mat4_mul(vue, modele));
 */

#ifndef MATH3D_H
#define MATH3D_H

#include <math.h>

#define MATH3D_PI 3.14159265358979f

typedef struct {
    float m[16];
} mat4;

static inline float radians(float degres)
{
    return degres * MATH3D_PI / 180.0f;
}

/* Matrice identite : ne change rien (comme multiplier par 1) */
static inline mat4 mat4_identity(void)
{
    mat4 r = {{0}};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

/* Produit a * b : applique b d'abord, puis a */
static inline mat4 mat4_mul(mat4 a, mat4 b)
{
    mat4 r = {{0}};
    for (int c = 0; c < 4; c++)
        for (int l = 0; l < 4; l++)
            for (int k = 0; k < 4; k++)
                r.m[c * 4 + l] += a.m[k * 4 + l] * b.m[c * 4 + k];
    return r;
}

/* Deplacement de (x, y, z) */
static inline mat4 mat4_translate(float x, float y, float z)
{
    mat4 r = mat4_identity();
    r.m[12] = x;
    r.m[13] = y;
    r.m[14] = z;
    return r;
}

/* Changement d'echelle (agrandir / reduire) */
static inline mat4 mat4_scale(float x, float y, float z)
{
    mat4 r = mat4_identity();
    r.m[0] = x;
    r.m[5] = y;
    r.m[10] = z;
    return r;
}

/* Rotation d'un angle (en radians) autour de l'axe (x, y, z) */
static inline mat4 mat4_rotate(float angle, float x, float y, float z)
{
    float longueur = sqrtf(x * x + y * y + z * z);
    x /= longueur;
    y /= longueur;
    z /= longueur;

    float c = cosf(angle);
    float s = sinf(angle);
    float t = 1.0f - c;

    mat4 r = mat4_identity();
    r.m[0]  = t * x * x + c;
    r.m[1]  = t * x * y + s * z;
    r.m[2]  = t * x * z - s * y;

    r.m[4]  = t * x * y - s * z;
    r.m[5]  = t * y * y + c;
    r.m[6]  = t * y * z + s * x;

    r.m[8]  = t * x * z + s * y;
    r.m[9]  = t * y * z - s * x;
    r.m[10] = t * z * z + c;
    return r;
}

/*
 * Perspective : les objets lointains paraissent plus petits.
 *  fov    : angle de vision vertical (en radians)
 *  aspect : largeur / hauteur de la fenetre
 *  proche, loin : limites de ce qui est visible
 */
static inline mat4 mat4_perspective(float fov, float aspect, float proche, float loin)
{
    float f = 1.0f / tanf(fov / 2.0f);

    mat4 r = {{0}};
    r.m[0]  = f / aspect;
    r.m[5]  = f;
    r.m[10] = (loin + proche) / (proche - loin);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * loin * proche) / (proche - loin);
    return r;
}

#endif /* MATH3D_H */