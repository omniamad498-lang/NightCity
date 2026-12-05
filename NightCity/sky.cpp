







#include <GL/freeglut.h>
#include <cmath>
#include <cstdlib>
#include "modules.h"

// ------------------------------------------------------------------
//  Constants
// ------------------------------------------------------------------
static const float PI = 3.14159265f;
static const float DOME_R = 200.0f;   // sky dome radius (< far plane 250)
static const float OBJ_R = 190.0f;   // stars / moon / sun / clouds distance
static const int   NUM_STARS = 450;
static const int   NUM_CLOUDS = 7;

// Moon / sun base direction (same direction Amin uses for the light)
static const float BASE_DIR[3] = { -0.4f, 0.55f, -0.73f };

// Horizon colors = fog colors
static const float NIGHT_HORIZON[3] = { 0.02f, 0.03f, 0.08f };
static const float DAY_HORIZON[3] = { 0.62f, 0.72f, 0.85f };
static const float NIGHT_TOP[3] = { 0.01f, 0.04f, 0.16f };
static const float DAY_TOP[3] = { 0.25f, 0.50f, 0.90f };

// ------------------------------------------------------------------
//  State
// ------------------------------------------------------------------
struct Star { float x, y, z; float phase, speed, size; };
struct Cloud { float az, el, size, speed; };

static Star  stars[NUM_STARS];
static Cloud clouds[NUM_CLOUDS];

static float skyTime = 0.0f;
static float baseAz = 0.0f;   // computed from BASE_DIR
static float baseEl = 0.0f;
static float bodyAz = 0.0f;   // moon/sun current angles (radians)
static float bodyEl = 0.0f;

// ------------------------------------------------------------------
//  Helpers
// ------------------------------------------------------------------
static float frand() { return rand() / (float)RAND_MAX; }

static void dirFromAzEl(float az, float el, float& x, float& y, float& z)
{
    x = cosf(el) * sinf(az);
    y = sinf(el);
    z = -cosf(el) * cosf(az);
}

// Flat soft disc facing the center of the dome (billboard).
// Center color alpha = aC, rim alpha = aE (use aC = aE = 1 for a hard disc).
static void discAt(float dx, float dy, float dz, float dist, float radius,
    float r, float g, float b, float aC, float aE)
{
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    dx /= len; dy /= len; dz /= len;

    // right = up x d
    float rx = dz, ry = 0.0f, rz = -dx;
    float rl = sqrtf(rx * rx + rz * rz);
    if (rl < 0.0001f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; }
    rx /= rl; rz /= rl;

    // up2 = d x right
    float ux = dy * rz - dz * ry;
    float uy = dz * rx - dx * rz;
    float uz = dx * ry - dy * rx;

    glNormal3f(-dx, -dy, -dz);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(r, g, b, aC);
    glVertex3f(dx * dist, dy * dist, dz * dist);
    glColor4f(r, g, b, aE);
    for (int i = 0; i <= 32; ++i) {
        float a = 2.0f * PI * i / 32.0f;
        float ca = cosf(a) * radius, sa = sinf(a) * radius;
        glVertex3f(dx * dist + rx * ca + ux * sa,
            dy * dist + ry * ca + uy * sa,
            dz * dist + rz * ca + uz * sa);
    }
    glEnd();
}

// Gradient dome: horizon color at the bottom -> top color above.
static void drawDome(bool night)
{
    const float* hor = night ? NIGHT_HORIZON : DAY_HORIZON;
    const float* top = night ? NIGHT_TOP : DAY_TOP;

    const int   STACKS = 24, SLICES = 36;
    const float EL_MIN = -0.15f;                 // a bit under the horizon
    const float EL_MAX = PI / 2.0f;

    for (int i = 0; i < STACKS; ++i) {
        float e0 = EL_MIN + (EL_MAX - EL_MIN) * i / STACKS;
        float e1 = EL_MIN + (EL_MAX - EL_MIN) * (i + 1) / STACKS;

        glBegin(GL_QUAD_STRIP);
        for (int j = 0; j <= SLICES; ++j) {
            float az = 2.0f * PI * j / SLICES;
            for (int k = 0; k < 2; ++k) {
                float e = (k == 0) ? e0 : e1;
                float y = sinf(e);
                float t = (y > 0.0f) ? powf(y, 0.55f) : 0.0f;

                float x = cosf(e) * sinf(az);
                float z = -cosf(e) * cosf(az);

                glNormal3f(-x, -y, -z);
                glColor3f(hor[0] + (top[0] - hor[0]) * t,
                    hor[1] + (top[1] - hor[1]) * t,
                    hor[2] + (top[2] - hor[2]) * t);
                glVertex3f(x * DOME_R, y * DOME_R, z * DOME_R);
            }
        }
        glEnd();
    }
}

// ------------------------------------------------------------------
void initSky()
{
    // stars: random points on the upper hemisphere
    for (int i = 0; i < NUM_STARS; ++i) {
        float az = frand() * 2.0f * PI;
        float y = 0.06f + 0.94f * frand();
        float r = sqrtf(1.0f - y * y);

        stars[i].x = r * cosf(az);
        stars[i].y = y;
        stars[i].z = r * sinf(az);
        stars[i].phase = frand() * 2.0f * PI;
        stars[i].speed = 1.0f + 3.0f * frand();

        float s = frand();
        stars[i].size = (s < 0.65f) ? 1.5f : (s < 0.92f ? 2.3f : 3.3f);
    }

    // clouds (day)
    for (int i = 0; i < NUM_CLOUDS; ++i) {
        clouds[i].az = frand() * 2.0f * PI;
        clouds[i].el = 0.30f + 0.50f * frand();
        clouds[i].size = 22.0f + 22.0f * frand();
        clouds[i].speed = 0.008f + 0.015f * frand();
    }

    // moon / sun base angles from BASE_DIR
    float len = sqrtf(BASE_DIR[0] * BASE_DIR[0] +
        BASE_DIR[1] * BASE_DIR[1] +
        BASE_DIR[2] * BASE_DIR[2]);
    baseAz = atan2f(BASE_DIR[0], -BASE_DIR[2]);
    baseEl = asinf(BASE_DIR[1] / len);
    bodyAz = baseAz;
    bodyEl = baseEl;
    skyTime = 0.0f;
}

// ------------------------------------------------------------------
void updateSky(float dt)
{
    skyTime += dt;

    for (int i = 0; i < NUM_STARS; ++i)
        stars[i].phase += stars[i].speed * dt;

    for (int i = 0; i < NUM_CLOUDS; ++i) {
        clouds[i].az += clouds[i].speed * dt;
        if (clouds[i].az > 2.0f * PI) clouds[i].az -= 2.0f * PI;
    }

    // very small drift (~3 degrees) so the real light stays aligned
    bodyAz = baseAz + 0.05f * sinf(skyTime * 0.10f);
    bodyEl = baseEl + 0.025f * sinf(skyTime * 0.07f);
}

// ------------------------------------------------------------------
void drawSky()
{
    const bool night = isNight();

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushMatrix();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);

    // center the sky on the camera position
    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    float cx = -(m[0] * m[12] + m[1] * m[13] + m[2] * m[14]);
    float cy = -(m[4] * m[12] + m[5] * m[13] + m[6] * m[14]);
    float cz = -(m[8] * m[12] + m[9] * m[13] + m[10] * m[14]);
    glTranslatef(cx, cy, cz);

    // gradient dome (opaque)
    drawDome(night);

    float bx, by, bz;
    dirFromAzEl(bodyAz, bodyEl, bx, by, bz);

    if (night) {
        // ---- stars (additive) ----
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glEnable(GL_POINT_SMOOTH);

        glNormal3f(0.0f, -1.0f, 0.0f);
        for (int i = 0; i < NUM_STARS; ++i) {
            float b = 0.55f + 0.45f * sinf(stars[i].phase);
            glPointSize(stars[i].size);
            glBegin(GL_POINTS);
            glColor4f(b, b, 0.95f * b + 0.05f, 1.0f);
            glVertex3f(stars[i].x * OBJ_R, stars[i].y * OBJ_R, stars[i].z * OBJ_R);
            glEnd();
        }

        // ---- moon: halo + white disc ----
        discAt(bx, by, bz, OBJ_R, 42.0f, 0.70f, 0.80f, 1.00f, 0.30f, 0.0f);
        discAt(bx, by, bz, OBJ_R, 20.0f, 0.80f, 0.88f, 1.00f, 0.30f, 0.0f);
        discAt(bx, by, bz, OBJ_R, 11.0f, 0.96f, 0.96f, 0.90f, 1.0f, 1.0f);
    }
    else {
        // ---- sun: halo + disc (additive) ----
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        discAt(bx, by, bz, OBJ_R, 75.0f, 1.00f, 0.85f, 0.50f, 0.45f, 0.0f);
        discAt(bx, by, bz, OBJ_R, 32.0f, 1.00f, 0.92f, 0.60f, 0.50f, 0.0f);
        discAt(bx, by, bz, OBJ_R, 14.0f, 1.00f, 0.98f, 0.80f, 1.0f, 1.0f);

        // ---- clouds (normal alpha blending) ----
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        const float offA[4] = { -0.9f, -0.3f, 0.3f, 0.9f };
        const float offE[4] = { 0.00f, 0.03f, 0.02f, -0.01f };
        const float rad[4] = { 0.8f,  1.0f,  0.95f, 0.7f };

        for (int i = 0; i < NUM_CLOUDS; ++i) {
            for (int k = 0; k < 4; ++k) {
                float az = clouds[i].az + offA[k] * clouds[i].size / OBJ_R * 0.9f;
                float el = clouds[i].el + offE[k];
                float x, y, z;
                dirFromAzEl(az, el, x, y, z);
                discAt(x, y, z, OBJ_R, clouds[i].size * rad[k],
                    1.0f, 1.0f, 1.0f, 0.55f, 0.0f);
            }
        }
    }

    glPopMatrix();
    glPopAttrib();    // restores LIGHTING, DEPTH_TEST, DepthMask, BLEND...
}