// =============================================================================
//  textures.cpp  -  Procedural textures (no image files needed)      (Omar)
//
//  loadTextures() generates 4 seamless 256x256 textures with value noise and
//  uploads them with mipmaps. getTexture(id) returns the OpenGL texture name.
//  The textures are grey-ish detail maps: they are multiplied by the current
//  colour (GL_MODULATE), so the scene keeps its colour palette.
//
//  This file never leaves GL_TEXTURE_2D enabled or a texture bound.
// =============================================================================
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <cmath>
#include <vector>
#include "modules.h"

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT     0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace {

    const int TEX_SIZE = 256;
    GLuint g_tex[TEX_COUNT] = { 0 };
    bool   g_loaded = false;

    // ---- noise ------------------------------------------------------------------
    unsigned hash32(unsigned x) {
        x ^= x >> 16; x *= 0x7feb352dU;
        x ^= x >> 15; x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }

    // random value in [0,1] for an integer lattice point
    float rnd(int x, int y, unsigned seed) {
        unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (seed * 83492791u);
        return (hash32(h) & 0xFFFFu) / 65535.0f;
    }

    float smooth(float t) { return t * t * (3.0f - 2.0f * t); }

    // periodic value noise, u and v in [0,1): the tile repeats without seams
    float vnoise(float u, float v, int pu, int pv, unsigned seed) {
        float x = u * pu, y = v * pv;
        int   x0 = (int)floorf(x), y0 = (int)floorf(y);
        float fx = smooth(x - x0), fy = smooth(y - y0);
        int xa = ((x0 % pu) + pu) % pu, xb = (xa + 1) % pu;
        int ya = ((y0 % pv) + pv) % pv, yb = (ya + 1) % pv;
        float a = rnd(xa, ya, seed), b = rnd(xb, ya, seed);
        float c = rnd(xa, yb, seed), d = rnd(xb, yb, seed);
        float top = a + (b - a) * fx;
        float bot = c + (d - c) * fx;
        return top + (bot - top) * fy;
    }

    // fractal noise (several octaves), result in [0,1]
    float fbm(float u, float v, int period, int octaves, unsigned seed) {
        float sum = 0.0f, amp = 0.5f, norm = 0.0f;
        for (int i = 0; i < octaves; i++) {
            int p = period << i;
            sum += amp * vnoise(u, v, p, p, seed + (unsigned)i * 7u);
            norm += amp;
            amp *= 0.5f;
        }
        return sum / norm;
    }

    float pixelNoise(float u, float v, unsigned seed) {      // one random value per texel
        return rnd((int)(u * TEX_SIZE), (int)(v * TEX_SIZE), seed);
    }

    float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

    // ---- generators: (u, v) -> rgb ------------------------------------------------

    // Concrete facade. One tile = one building face wide (6 units) and two floors
    // high (4.4 units). Horizontal grooves between the floors (v = 0, 0.5) and
    // vertical panel lines every quarter (u = k/4) line up with the windows.
    void genBuilding(float u, float v, float* c) {
        float n = fbm(u, v, 8, 4, 11);
        float grain = pixelNoise(u, v, 12);
        float g = 0.80f + (n - 0.5f) * 0.26f + (grain - 0.5f) * 0.06f;

        float streak = vnoise(u, v, 40, 2, 13);              // vertical weathering streaks
        g += (streak - 0.5f) * 0.16f;

        float t = fmodf(v * 2.0f, 1.0f);                    // floor grooves
        float dv = fminf(t, 1.0f - t) * 0.5f;
        if (dv < 0.006f) g -= 0.22f;
        else if (dv < 0.012f) g -= 0.10f;

        float tu = fmodf(u * 4.0f, 1.0f);                    // panel lines
        float du = fminf(tu, 1.0f - tu) * 0.25f;
        if (du < 0.003f) g -= 0.14f;

        c[0] = g * 0.97f; c[1] = g * 0.98f; c[2] = g;
    }

    // Asphalt: fine grain, light aggregate specks and a few hairline cracks.
    void genAsphalt(float u, float v, float* c) {
        float n = fbm(u, v, 6, 4, 21);
        float fine = pixelNoise(u, v, 22);
        float g = 0.62f + (n - 0.5f) * 0.42f + (fine - 0.5f) * 0.34f;
        if (fine > 0.985f) g += 0.28f;                       // aggregate

        float ridge = fabsf(vnoise(u, v, 5, 5, 23) - 0.5f) * 2.0f;
        float mask = vnoise(u, v, 3, 3, 24);
        if (ridge < 0.035f && mask > 0.52f) g *= 0.55f;      // cracks

        c[0] = g; c[1] = g; c[2] = g * 1.03f;
    }

    // Pavement: 2 x 2 slabs per tile (a slab is 1 world unit), dark joints.
    void genSidewalk(float u, float v, float* c) {
        int   sx = (int)(u * 2.0f), sy = (int)(v * 2.0f);
        float slab = 0.90f + 0.15f * rnd(sx, sy, 31);
        float fu = fmodf(u * 2.0f, 1.0f), fv = fmodf(v * 2.0f, 1.0f);
        float d = fminf(fminf(fu, 1.0f - fu), fminf(fv, 1.0f - fv));

        float n = fbm(u, v, 10, 3, 41);
        float grain = pixelNoise(u, v, 42);
        float g = 0.80f * slab + (n - 0.5f) * 0.20f + (grain - 0.5f) * 0.10f;

        if (d < 0.012f) g *= 0.35f;                     // joint
        else if (d < 0.022f) g *= 0.75f;                     // soft edge

        c[0] = g; c[1] = g; c[2] = g * 1.02f;
    }

    // Ground outside the street: dark blotchy surface.
    void genGround(float u, float v, float* c) {
        float n = fbm(u, v, 5, 5, 51);
        float grain = pixelNoise(u, v, 52);
        float g = 0.70f + (n - 0.5f) * 0.55f + (grain - 0.5f) * 0.12f;
        c[0] = g; c[1] = g * 0.97f; c[2] = g * 0.95f;
    }

    // ---- upload -------------------------------------------------------------------
    void buildTexture(int id, void (*gen)(float, float, float*)) {
        std::vector<unsigned char> px((size_t)TEX_SIZE * TEX_SIZE * 3);
        for (int y = 0; y < TEX_SIZE; y++)
            for (int x = 0; x < TEX_SIZE; x++) {
                float c[3];
                gen((x + 0.5f) / TEX_SIZE, (y + 0.5f) / TEX_SIZE, c);
                unsigned char* p = &px[((size_t)y * TEX_SIZE + x) * 3];
                for (int k = 0; k < 3; k++) p[k] = (unsigned char)(clamp01(c[k]) * 255.0f + 0.5f);
            }

        glGenTextures(1, &g_tex[id]);
        glBindTexture(GL_TEXTURE_2D, g_tex[id]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);

        // anisotropic filtering (sharper road / sidewalk at grazing angles) if available
        GLfloat maxAniso = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
        glGetError();                                        // ignore "unsupported" errors
        if (maxAniso > 1.0f)
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT,
                maxAniso < 8.0f ? maxAniso : 8.0f);

        glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, TEX_SIZE, TEX_SIZE,
            GL_RGB, GL_UNSIGNED_BYTE, px.data());
    }

} // namespace

// =============================================================================
//  Public API (declared in modules.h)
// =============================================================================
void loadTextures()
{
    if (g_loaded) return;

    buildTexture(TEX_BUILDING, genBuilding);
    buildTexture(TEX_ASPHALT, genAsphalt);
    buildTexture(TEX_SIDEWALK, genSidewalk);
    buildTexture(TEX_GROUND, genGround);

    glBindTexture(GL_TEXTURE_2D, 0);                     // leave nothing bound
    g_loaded = true;
}

unsigned int getTexture(int id)
{
    return (id >= 0 && id < TEX_COUNT) ? (unsigned int)g_tex[id] : 0u;
}
