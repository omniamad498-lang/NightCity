// =============================================================================
//  NightCity.cpp  -  Main scene, camera, input and main loop   (Owner: Omnia)
// =============================================================================
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include "modules.h"

#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

// -----------------------------------------------------------------------------
//  Configuration
// -----------------------------------------------------------------------------
namespace cfg {
    constexpr int   WINDOW_W = 1000;
    constexpr int   WINDOW_H = 650;
    constexpr float FOV = 60.0f;
    constexpr float NEAR_PLANE = 0.5f;
    constexpr float FAR_PLANE = 250.0f;
    constexpr float PI = 3.14159265f;

    // World layout (shared with Props.cpp / cars.cpp - keep in sync)
    constexpr float STREET_HALF = 100.0f;  // street runs z = -100 .. +100
    constexpr float GROUND_HALF = 180.0f;
    constexpr float ROAD_HALF_W = 4.0f;    // road: x = -4 .. +4
    constexpr float SIDEWALK_W = 3.0f;    // sidewalk: |x| = 4 .. 7
    constexpr float SIDEWALK_H = 0.12f;
    constexpr float CROSSWALK_Z0 = 0.0f;
    constexpr float CROSSWALK_Z1 = -40.0f;

    // Camera
    constexpr float CAM_X_LIMIT = 6.5f;    // stay on the street / sidewalk
    constexpr float MOVE_SPEED = 8.0f;    // units / second
    constexpr float SPRINT_MULT = 2.0f;
    constexpr float TURN_SPEED = 1.8f;    // radians / second
    constexpr float PITCH_LIMIT = 1.2f;    // radians
    constexpr float MAX_DT = 0.1f;    // clamp to avoid huge jumps
    constexpr float DRAW_DISTANCE = 140.0f;  // skip buildings farther than this

    // Buildings
    constexpr int   BUILDING_ROWS = 19;
    constexpr float BUILDING_Z0 = -99.0f;
    constexpr float BUILDING_STEP = 11.0f;
    constexpr float BUILDING_X = 10.0f;
    constexpr float BUILDING_W = 6.0f;
    constexpr float BUILDING_D = 6.0f;
}

// -----------------------------------------------------------------------------
//  Camera
// -----------------------------------------------------------------------------
struct Camera {
    float x = 0.0f, y = 3.0f, z = 12.0f;
    float yaw = 0.0f;       // radians, 0 = looking toward -Z
    float pitch = -0.15f;   // radians
} cam;

// Camera right / up vectors in world space (used for glow billboards)
static float g_right[3] = { 1, 0, 0 };
static float g_up[3] = { 0, 1, 0 };

// -----------------------------------------------------------------------------
//  Input state (polled every frame for smooth movement)
// -----------------------------------------------------------------------------
static bool g_keys[256] = { false };
static bool g_special[256] = { false };
static bool g_shift = false;
static int  g_lastTime = 0;

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// -----------------------------------------------------------------------------
//  Small utilities
// -----------------------------------------------------------------------------
static unsigned hash32(unsigned x) {
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
static float rand01(unsigned s) { return (hash32(s) & 0xFFFFu) / 65535.0f; }

static void drawBox(float x, float y, float z, float sx, float sy, float sz) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    glutSolidCube(1.0);
    glPopMatrix();
}

static void drawQuadXZ(float x0, float z0, float x1, float z1, float y) {
    glNormal3f(0.0f, 1.0f, 0.0f);
    glBegin(GL_QUADS);
    glVertex3f(x0, y, z0);
    glVertex3f(x0, y, z1);
    glVertex3f(x1, y, z1);
    glVertex3f(x1, y, z0);
    glEnd();
}

static void bindTexture2D(int id) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, getTexture(id));
}
static void unbindTexture2D() {
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

// Horizontal quad with world-scaled texture coordinates (one repeat per `tile` units)
static void drawTexQuadXZ(float x0, float z0, float x1, float z1, float y, float tile) {
    glNormal3f(0.0f, 1.0f, 0.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(x0 / tile, z0 / tile); glVertex3f(x0, y, z0);
    glTexCoord2f(x0 / tile, z1 / tile); glVertex3f(x0, y, z1);
    glTexCoord2f(x1 / tile, z1 / tile); glVertex3f(x1, y, z1);
    glTexCoord2f(x1 / tile, z0 / tile); glVertex3f(x1, y, z0);
    glEnd();
}

// Soft round glow that always faces the camera (use with additive blending)
static void drawHalo(float x, float y, float z, float R,
    float r, float g, float b, float a) {
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(r, g, b, a);
    glVertex3f(x, y, z);
    glColor4f(r, g, b, 0.0f);
    for (int i = 0; i <= 18; i++) {
        float t = i * (2.0f * cfg::PI / 18.0f);
        float c = cosf(t) * R, s = sinf(t) * R;
        glVertex3f(x + g_right[0] * c + g_up[0] * s,
            y + g_right[1] * c + g_up[1] * s,
            z + g_right[2] * c + g_up[2] * s);
    }
    glEnd();
}

static void captureCameraBasis() {
    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    g_right[0] = m[0]; g_right[1] = m[4]; g_right[2] = m[8];
    g_up[0] = m[1]; g_up[1] = m[5]; g_up[2] = m[9];
}

// -----------------------------------------------------------------------------
//  Buildings (generated once, deterministic)
// -----------------------------------------------------------------------------
struct Building {
    float x, z, w, h, d;
    float r, g, b;
    int   side;          // -1 = left of the street, +1 = right
    unsigned seed;
    bool  hasSign;
    int   signColor;
    float signY, signZ;
    bool  beacon;
    bool  roofUnit;
};

static const int MAX_BUILDINGS = cfg::BUILDING_ROWS * 2;
static Building  g_buildings[MAX_BUILDINGS];
static int       g_buildingCount = 0;

static const float NEON[4][3] = {
    { 1.00f, 0.10f, 0.60f },   // pink
    { 0.10f, 0.90f, 1.00f },   // cyan
    { 1.00f, 0.55f, 0.10f },   // orange
    { 0.40f, 1.00f, 0.30f }    // green
};

static void initScene() {
    static const float palette[4][3] = {
        { 0.20f, 0.22f, 0.30f },{ 0.24f, 0.20f, 0.28f },
        { 0.16f, 0.22f, 0.26f },{ 0.26f, 0.25f, 0.30f }
    };
    g_buildingCount = 0;
    for (int i = 0; i < cfg::BUILDING_ROWS; i++) {
        for (int s = 0; s < 2; s++) {
            Building& b = g_buildings[g_buildingCount++];
            b.side = (s == 0) ? -1 : 1;
            b.seed = hash32((unsigned)(i * 2 + s) + 1234u);
            b.x = b.side * cfg::BUILDING_X;
            b.z = cfg::BUILDING_Z0 + i * cfg::BUILDING_STEP;
            b.w = cfg::BUILDING_W;
            b.d = cfg::BUILDING_D;

            float base = (s == 0) ? 8.0f + (i % 3) * 5.0f
                : 10.0f + ((i + 1) % 3) * 5.0f;
            b.h = base + rand01(b.seed + 1) * 6.0f;

            const float* p = palette[hash32(b.seed + 2) % 4];
            float k = 0.85f + rand01(b.seed + 3) * 0.25f;
            b.r = p[0] * k; b.g = p[1] * k; b.b = p[2] * k;

            b.hasSign = (b.h >= 11.0f) && (rand01(b.seed + 4) < 0.55f);
            b.signColor = (int)(hash32(b.seed + 5) % 4);
            b.signY = 4.5f + rand01(b.seed + 6) * (b.h - 9.0f);
            b.signZ = b.z + (rand01(b.seed + 7) - 0.5f) * 1.4f;
            b.beacon = (b.h >= 16.0f);
            b.roofUnit = (rand01(b.seed + 8) < 0.6f);
        }
    }
}

static inline float streetNormalX(const Building& b) { return (float)(-b.side); }
static inline float streetFaceX(const Building& b) { return b.x + streetNormalX(b) * b.w * 0.5f; }

static bool tooFar(float z) { return fabsf(z - cam.z) > cfg::DRAW_DISTANCE; }

// Four wall faces of a building with texture coordinates.
// u = 0..1 across a face (one tile = one face), v = height / 4.4 (two floors).
static void drawBuildingBody(const Building& b) {
    const float x0 = b.x - b.w * 0.5f, x1 = b.x + b.w * 0.5f;
    const float z0 = b.z - b.d * 0.5f, z1 = b.z + b.d * 0.5f;
    const float vt = b.h / 4.4f;
    glBegin(GL_QUADS);
    glNormal3f(1, 0, 0);
    glTexCoord2f(0, 0);  glVertex3f(x1, 0.0f, z0);
    glTexCoord2f(1, 0);  glVertex3f(x1, 0.0f, z1);
    glTexCoord2f(1, vt); glVertex3f(x1, b.h, z1);
    glTexCoord2f(0, vt); glVertex3f(x1, b.h, z0);
    glNormal3f(-1, 0, 0);
    glTexCoord2f(0, 0);  glVertex3f(x0, 0.0f, z0);
    glTexCoord2f(1, 0);  glVertex3f(x0, 0.0f, z1);
    glTexCoord2f(1, vt); glVertex3f(x0, b.h, z1);
    glTexCoord2f(0, vt); glVertex3f(x0, b.h, z0);
    glNormal3f(0, 0, 1);
    glTexCoord2f(0, 0);  glVertex3f(x0, 0.0f, z1);
    glTexCoord2f(1, 0);  glVertex3f(x1, 0.0f, z1);
    glTexCoord2f(1, vt); glVertex3f(x1, b.h, z1);
    glTexCoord2f(0, vt); glVertex3f(x0, b.h, z1);
    glNormal3f(0, 0, -1);
    glTexCoord2f(0, 0);  glVertex3f(x0, 0.0f, z0);
    glTexCoord2f(1, 0);  glVertex3f(x1, 0.0f, z0);
    glTexCoord2f(1, vt); glVertex3f(x1, b.h, z0);
    glTexCoord2f(0, vt); glVertex3f(x0, b.h, z0);
    glEnd();
}

// Solid parts of the buildings (lit by the scene lights)
static void drawBuildings() {
    // walls (textured concrete)
    bindTexture2D(TEX_BUILDING);
    for (int i = 0; i < g_buildingCount; i++) {
        const Building& b = g_buildings[i];
        if (tooFar(b.z)) continue;
        glColor3f(b.r * 1.25f, b.g * 1.25f, b.b * 1.25f);   // texture averages ~0.8
        drawBuildingBody(b);
    }
    unbindTexture2D();

    // everything else (untextured)
    for (int i = 0; i < g_buildingCount; i++) {
        const Building& b = g_buildings[i];
        if (tooFar(b.z)) continue;

        // dark shop level
        glColor3f(0.08f, 0.08f, 0.10f);
        drawBox(b.x, 1.1f, b.z, b.w + 0.12f, 2.2f, b.d + 0.12f);

        // roof parapet
        glColor3f(b.r * 0.6f, b.g * 0.6f, b.b * 0.6f);
        drawBox(b.x, b.h + 0.15f, b.z, b.w + 0.12f, 0.3f, b.d + 0.12f);

        if (b.roofUnit) {
            glColor3f(0.35f, 0.36f, 0.38f);
            drawBox(b.x + 0.8f, b.h + 0.7f, b.z - 0.6f, 1.6f, 0.8f, 1.2f);
        }
        if (b.beacon) {                       // antenna mast
            glColor3f(0.2f, 0.2f, 0.22f);
            drawBox(b.x, b.h + 2.0f, b.z, 0.12f, 3.4f, 0.12f);
        }
        if (b.hasSign) {                      // sign board
            float nx = streetNormalX(b);
            glColor3f(0.03f, 0.03f, 0.05f);
            drawBox(streetFaceX(b) + nx * 0.07f, b.signY, b.signZ, 0.14f, 0.9f, 2.8f);
        }
    }
}

// Windows of one face. face 0 = street side, 1 = +z side, 2 = -z side
static void drawWindowFace(const Building& b, int face, bool night) {
    float nx = 0, nz = 0, ux = 0, uz = 0, ox = 0, oz = 0, len = 0;
    switch (face) {
    case 0: nx = streetNormalX(b); ux = 0; uz = 1;
        ox = streetFaceX(b); oz = b.z - b.d * 0.5f; len = b.d; break;
    case 1: nz = 1;  ux = 1; uz = 0;
        ox = b.x - b.w * 0.5f; oz = b.z + b.d * 0.5f; len = b.w; break;
    default: nz = -1; ux = 1; uz = 0;
        ox = b.x - b.w * 0.5f; oz = b.z - b.d * 0.5f; len = b.w; break;
    }
    const int   cols = 4;
    const float cw = len / cols, ww = 0.85f, off = 0.02f;

    glBegin(GL_QUADS);
    for (int row = 0; ; row++) {
        float y0 = 2.6f + row * 2.2f, y1 = y0 + 1.2f;
        if (y1 > b.h - 0.7f) break;
        for (int col = 0; col < cols; col++) {
            unsigned h = hash32(b.seed * 131u + (unsigned)face * 17u +
                (unsigned)row * 31u + (unsigned)col * 7u);
            int   r = (int)(h % 100u);
            float f = 0.8f + 0.2f * ((h >> 8) % 100u) / 100.0f;

            if (night) {
                if (r < 40) glColor3f(1.00f * f, 0.82f * f, 0.45f * f);   // warm light
                else if (r < 58) glColor3f(0.55f * f, 0.85f * f, 1.00f * f);   // cool light
                else if (r < 65) glColor3f(0.90f * f, 0.40f * f, 0.90f * f);   // screen glow
                else             glColor3f(0.04f, 0.05f, 0.09f);               // dark
            }
            else {
                float g = (r % 10) * 0.012f;
                glColor3f(0.30f + g, 0.42f + g, 0.52f + g);                    // daytime glass
            }
            float s0 = col * cw + (cw - ww) * 0.5f, s1 = s0 + ww;
            float ax = ox + ux * s0 + nx * off, az = oz + uz * s0 + nz * off;
            float bx = ox + ux * s1 + nx * off, bz = oz + uz * s1 + nz * off;
            glVertex3f(ax, y0, az);
            glVertex3f(bx, y0, bz);
            glVertex3f(bx, y1, bz);
            glVertex3f(ax, y1, az);
        }
    }
    glEnd();
}

// Self-lit parts: windows, shop fronts, neon bars, roof beacons
static void drawBuildingLights() {
    const bool night = isNight();
    const int  ms = glutGet(GLUT_ELAPSED_TIME);
    const bool blink = ((ms / 700) % 2) == 0;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_LIGHTING);

    for (int i = 0; i < g_buildingCount; i++) {
        const Building& b = g_buildings[i];
        if (tooFar(b.z)) continue;
        float nx = streetNormalX(b);

        for (int f = 0; f < 3; f++) drawWindowFace(b, f, night);

        // shop front on the street side
        {
            unsigned h = hash32(b.seed + 40u);
            if (night) {
                switch (h % 3) {
                case 0:  glColor3f(1.00f, 0.80f, 0.45f); break;
                case 1:  glColor3f(0.50f, 0.85f, 1.00f); break;
                default: glColor3f(1.00f, 0.55f, 0.75f); break;
                }
            }
            else {
                glColor3f(0.25f, 0.35f, 0.42f);
            }
            float fx = streetFaceX(b) + nx * 0.075f;
            float z0 = b.z - b.d * 0.5f + 0.6f, z1 = b.z + b.d * 0.5f - 0.6f;
            glBegin(GL_QUADS);
            glVertex3f(fx, 0.35f, z0); glVertex3f(fx, 0.35f, z1);
            glVertex3f(fx, 1.90f, z1); glVertex3f(fx, 1.90f, z0);
            glEnd();
        }

        if (night && b.hasSign) {            // neon bars on the sign board
            const float* c = NEON[b.signColor];
            glColor3f(c[0], c[1], c[2]);
            float sx = streetFaceX(b) + nx * 0.15f;
            for (int k = 0; k < 3; k++) {
                float hl = 1.15f * (0.45f + 0.55f * rand01(b.seed + 20u + (unsigned)k));
                float y = b.signY + 0.28f - k * 0.28f;
                glBegin(GL_QUADS);
                glVertex3f(sx, y - 0.06f, b.signZ - hl);
                glVertex3f(sx, y - 0.06f, b.signZ + hl);
                glVertex3f(sx, y + 0.06f, b.signZ + hl);
                glVertex3f(sx, y + 0.06f, b.signZ - hl);
                glEnd();
            }
        }

        if (night && b.beacon && blink) {    // red aircraft beacon
            glColor3f(1.0f, 0.1f, 0.1f);
            glPushMatrix();
            glTranslatef(b.x, b.h + 3.8f, b.z);
            glutSolidSphere(0.14, 8, 6);
            glPopMatrix();
        }
    }
    glPopAttrib();
}

// Additive glow (neon halos, beacons) - drawn last so it is never overdrawn
static void drawSceneGlow() {
    if (!isNight()) return;
    const int  ms = glutGet(GLUT_ELAPSED_TIME);
    const bool blink = ((ms / 700) % 2) == 0;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    const GLfloat black[4] = { 0, 0, 0, 1 };
    glFogfv(GL_FOG_COLOR, black);          // additive + fog: fade to black

    for (int i = 0; i < g_buildingCount; i++) {
        const Building& b = g_buildings[i];
        if (tooFar(b.z)) continue;
        float nx = streetNormalX(b);
        if (b.hasSign) {
            const float* c = NEON[b.signColor];
            drawHalo(streetFaceX(b) + nx * 0.6f, b.signY, b.signZ, 2.8f,
                c[0], c[1], c[2], 0.35f);
        }
        if (b.beacon && blink)
            drawHalo(b.x, b.h + 3.8f, b.z, 1.1f, 1.0f, 0.1f, 0.1f, 0.8f);
    }
    glPopAttrib();
}

// -----------------------------------------------------------------------------
//  Ground, street, sidewalks, markings
// -----------------------------------------------------------------------------
static void drawGround() {
    bindTexture2D(TEX_GROUND);
    glColor3f(0.14f, 0.14f, 0.18f);
    drawTexQuadXZ(-cfg::GROUND_HALF, -cfg::GROUND_HALF,
        cfg::GROUND_HALF, cfg::GROUND_HALF, 0.0f, 8.0f);
    unbindTexture2D();
}

static void drawStreet() {
    bindTexture2D(TEX_ASPHALT);
    glColor3f(0.08f, 0.08f, 0.09f);
    drawTexQuadXZ(-cfg::ROAD_HALF_W, -cfg::STREET_HALF,
        cfg::ROAD_HALF_W, cfg::STREET_HALF, 0.02f, 4.0f);
    unbindTexture2D();
}

static void drawSidewalks() {
    const float H = cfg::STREET_HALF, top = cfg::SIDEWALK_H;

    for (int s = -1; s <= 1; s += 2) {
        float xi = s * cfg::ROAD_HALF_W;
        float xo = s * (cfg::ROAD_HALF_W + cfg::SIDEWALK_W);
        float lo = fminf(xi, xo), hi = fmaxf(xi, xo);

        // curb face (vertical, facing the street)
        glColor3f(0.42f, 0.42f, 0.45f);
        glNormal3f((float)-s, 0.0f, 0.0f);
        glBegin(GL_QUADS);
        glVertex3f(xi, 0.02f, -H); glVertex3f(xi, 0.02f, H);
        glVertex3f(xi, top, H);  glVertex3f(xi, top, -H);
        glEnd();

        // paving (textured: slabs and joints are in the texture, 2 units per tile)
        bindTexture2D(TEX_SIDEWALK);
        glColor3f(0.38f, 0.38f, 0.42f);
        drawTexQuadXZ(lo, -H, hi, H, top, 2.0f);
        unbindTexture2D();

        // lighter strip along the curb
        glColor3f(0.50f, 0.50f, 0.52f);
        float cx = xi + s * 0.18f;
        drawQuadXZ(fminf(xi, cx), -H, fmaxf(xi, cx), H, top + 0.003f);
    }
}

static void drawRoadMarkings() {
    const float H = cfg::STREET_HALF;

    glColor3f(0.85f, 0.65f, 0.10f);                   // double yellow line
    drawQuadXZ(-0.20f, -H, -0.08f, H, 0.04f);
    drawQuadXZ(0.08f, -H, 0.20f, H, 0.04f);

    glColor3f(0.80f, 0.80f, 0.80f);                   // edge lines
    drawQuadXZ(-3.75f, -H, -3.63f, H, 0.04f);
    drawQuadXZ(3.63f, -H, 3.75f, H, 0.04f);

    const float cz[2] = { cfg::CROSSWALK_Z0, cfg::CROSSWALK_Z1 };
    glColor3f(0.85f, 0.85f, 0.85f);                   // zebra crossings
    for (int c = 0; c < 2; c++)
        for (int k = 0; k < 8; k++) {
            float x = -3.5f + k;
            drawQuadXZ(x - 0.275f, cz[c] - 1.5f, x + 0.275f, cz[c] + 1.5f, 0.05f);
        }
}

// -----------------------------------------------------------------------------
//  Atmosphere (fog + clear colour follow day / night)
// -----------------------------------------------------------------------------
static void applyAtmosphere() {
    GLfloat c[4];
    float density;
    if (isNight()) { c[0] = 0.02f; c[1] = 0.03f; c[2] = 0.08f; density = 0.016f; }
    else { c[0] = 0.62f; c[1] = 0.72f; c[2] = 0.85f; density = 0.009f; }
    c[3] = 1.0f;
    glClearColor(c[0], c[1], c[2], 1.0f);
    glFogfv(GL_FOG_COLOR, c);
    glFogf(GL_FOG_DENSITY, density);
}

// -----------------------------------------------------------------------------
//  Update (called every frame from idle)
// -----------------------------------------------------------------------------
static void updateCamera(float dt) {
    if (g_special[GLUT_KEY_LEFT])  cam.yaw -= cfg::TURN_SPEED * dt;
    if (g_special[GLUT_KEY_RIGHT]) cam.yaw += cfg::TURN_SPEED * dt;
    if (g_special[GLUT_KEY_UP])    cam.pitch += cfg::TURN_SPEED * dt;
    if (g_special[GLUT_KEY_DOWN])  cam.pitch -= cfg::TURN_SPEED * dt;
    cam.pitch = clampf(cam.pitch, -cfg::PITCH_LIMIT, cfg::PITCH_LIMIT);

    float fx = sinf(cam.yaw), fz = -cosf(cam.yaw);
    float rx = cosf(cam.yaw), rz = sinf(cam.yaw);
    float step = cfg::MOVE_SPEED * (g_shift ? cfg::SPRINT_MULT : 1.0f) * dt;

    if (g_keys['w']) { cam.x += fx * step; cam.z += fz * step; }
    if (g_keys['s']) { cam.x -= fx * step; cam.z -= fz * step; }
    if (g_keys['d']) { cam.x += rx * step; cam.z += rz * step; }
    if (g_keys['a']) { cam.x -= rx * step; cam.z -= rz * step; }
    if (g_keys['r']) cam.y += step;
    if (g_keys['f']) cam.y -= step;

    cam.x = clampf(cam.x, -cfg::CAM_X_LIMIT, cfg::CAM_X_LIMIT);
    cam.z = clampf(cam.z, -(cfg::STREET_HALF - 5.0f), cfg::STREET_HALF - 5.0f);
    cam.y = clampf(cam.y, 0.5f, 40.0f);
}

static void idle() {
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = clampf((now - g_lastTime) / 1000.0f, 0.0f, cfg::MAX_DT);
    g_lastTime = now;

    updateCamera(dt);
    updateCars(dt);       // Dina
    updateSky(dt);        // Rawda
    updateLighting(dt);   // Amin

    glutPostRedisplay();
}

// -----------------------------------------------------------------------------
//  Rendering
// -----------------------------------------------------------------------------
static void display() {
    applyAtmosphere();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float cp = cosf(cam.pitch);
    float lx = cp * sinf(cam.yaw);
    float ly = sinf(cam.pitch);
    float lz = -cp * cosf(cam.yaw);
    gluLookAt(cam.x, cam.y, cam.z,
        cam.x + lx, cam.y + ly, cam.z + lz,
        0.0f, 1.0f, 0.0f);
    captureCameraBasis();

    applyLights();                    // Amin   - right after gluLookAt

    glDisable(GL_FOG);                // the sky must not be swallowed by fog
    drawSky();                        // Rawda
    glEnable(GL_FOG);

    drawGround();
    drawStreet();
    drawSidewalks();
    drawRoadMarkings();
    drawBuildings();
    drawBuildingLights();

    drawProps();                      // Haneen
    drawCars();                       // Dina

    drawLightGlow();                  // Amin   - street-lamp glow (additive)
    drawSceneGlow();                  // additive glow last

    glDisable(GL_FOG);                // HUD is not fogged
    drawHUD();                        // Omnia  (polish.cpp)
    glEnable(GL_FOG);

    glutSwapBuffers();
}

static void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(cfg::FOV, (double)w / h, cfg::NEAR_PLANE, cfg::FAR_PLANE);
    glMatrixMode(GL_MODELVIEW);
}

// -----------------------------------------------------------------------------
//  Input callbacks
// -----------------------------------------------------------------------------
static void keyboardDown(unsigned char key, int, int) {
    if (key == 27) exit(0);   // ESC

    g_shift = (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    unsigned char k = (unsigned char)tolower(key);
    g_keys[k] = true;

    if (k == 'h') toggleHUD();   // Omnia - show / hide the HUD
    handleKey(k);             // Aya - gets every key press
}

static void keyboardUp(unsigned char key, int, int) {
    g_shift = (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    g_keys[(unsigned char)tolower(key)] = false;
}

static void specialDown(int key, int, int) { if (key < 256) g_special[key] = true; }
static void specialUp(int key, int, int) { if (key < 256) g_special[key] = false; }

// -----------------------------------------------------------------------------
//  Initialization
// -----------------------------------------------------------------------------
static void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glShadeModel(GL_SMOOTH);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

    // Lets glColor3f keep working when Amin enables GL_LIGHTING
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);

    // Fog (colour and density are updated every frame in applyAtmosphere)
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_EXP2);
    glHint(GL_FOG_HINT, GL_NICEST);
}

static void initModules() {
    initScene();        // Omnia
    loadTextures();     // Omar
    setupLighting();    // Amin
    initCars();         // Dina
    initSky();          // Rawda
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutSetOption(GLUT_MULTISAMPLE, 4);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_MULTISAMPLE);
    glutInitWindowSize(cfg::WINDOW_W, cfg::WINDOW_H);
    glutCreateWindow("Night City");

    initGL();
    initModules();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboardDown);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(specialDown);
    glutSpecialUpFunc(specialUp);
    glutIgnoreKeyRepeat(1);
    glutIdleFunc(idle);

    g_lastTime = glutGet(GLUT_ELAPSED_TIME);
    glutMainLoop();
    return 0;
}
