// =============================================================================
//  Props.cpp  -  Street props: lamp posts, trees, benches, bins, hydrants,
//                traffic signals                                  (Haneen)
// =============================================================================
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <cmath>
#include "modules.h"

namespace {

    // ---- layout (matches NightCity.cpp: sidewalk is |x| = 4 .. 7) ---------------
    constexpr float PI = 3.14159265f;
    constexpr float SIDEWALK_Y = 0.12f;
    constexpr int   COUNT = LAMP_ROWS;   // props "slots" along the street (modules.h)
    constexpr float Z0 = LAMP_Z0;
    constexpr float STEP = LAMP_STEP;
    constexpr float DRAW_DIST = 130.0f;

    constexpr float LAMP_X = 4.8f;
    constexpr float LAMP_H = 5.8f;
    constexpr float LAMP_ARM = 1.6f;          // bulb x = 4.8 - 1.6 = LAMP_BULB_X
    constexpr float SIGNAL_X = 4.4f;
    constexpr float CROSSWALK_Z[2] = { 0.0f, -40.0f };

    GLUquadric* g_q = nullptr;
    float g_right[3] = { 1, 0, 0 };
    float g_up[3] = { 0, 1, 0 };
    float g_camZ = 0.0f;

    unsigned hash32(unsigned x) {
        x ^= x >> 16; x *= 0x7feb352dU;
        x ^= x >> 15; x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }
    float rand01(unsigned s) { return (hash32(s) & 0xFFFFu) / 65535.0f; }

    // ---- primitives -------------------------------------------------------------
    void box(float x, float y, float z, float sx, float sy, float sz) {
        glPushMatrix();
        glTranslatef(x, y, z);
        glScalef(sx, sy, sz);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    // vertical cylinder with a cap, base at the current origin
    void cylY(float r, float h, int n = 14) {
        glPushMatrix();
        glRotatef(-90.0f, 1, 0, 0);
        gluCylinder(g_q, r, r, h, n, 1);
        glTranslatef(0, 0, h);
        gluDisk(g_q, 0.0, r, n, 1);
        glPopMatrix();
    }

    void coneY(float rb, float h, int n = 14) {
        glPushMatrix();
        glRotatef(-90.0f, 1, 0, 0);
        gluCylinder(g_q, rb, 0.0, h, n, 1);
        glPopMatrix();
    }

    void ball(float r) { gluSphere(g_q, r, 14, 10); }

    // glow helpers (used with additive blending)
    void halo(float x, float y, float z, float R, float r, float g, float b, float a) {
        glBegin(GL_TRIANGLE_FAN);
        glColor4f(r, g, b, a);
        glVertex3f(x, y, z);
        glColor4f(r, g, b, 0.0f);
        for (int i = 0; i <= 18; i++) {
            float t = i * (2.0f * PI / 18.0f);
            float c = cosf(t) * R, s = sinf(t) * R;
            glVertex3f(x + g_right[0] * c + g_up[0] * s,
                y + g_right[1] * c + g_up[1] * s,
                z + g_right[2] * c + g_up[2] * s);
        }
        glEnd();
    }

    void discXY(float x, float y, float z, float r) {       // disc facing +/- z
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(x, y, z);
        for (int i = 0; i <= 14; i++) {
            float t = i * (2.0f * PI / 14.0f);
            glVertex3f(x + cosf(t) * r, y + sinf(t) * r, z);
        }
        glEnd();
    }

    // ---- lamp post --------------------------------------------------------------
    void lampBulbPos(int sx, float z, float& bx, float& by, float& bz) {
        bx = sx * (LAMP_X - LAMP_ARM);
        by = SIDEWALK_Y + LAMP_H - 0.09f;
        bz = z;
    }

    void drawLamp(int sx, float z) {
        glPushMatrix();
        glTranslatef(sx * LAMP_X, SIDEWALK_Y, z);
        if (sx < 0) glRotatef(180.0f, 0, 1, 0);   // local -x always points to the street

        glColor3f(0.10f, 0.10f, 0.12f);
        cylY(0.20f, 0.35f);                        // base
        glColor3f(0.14f, 0.15f, 0.17f);
        cylY(0.09f, LAMP_H);                       // pole
        glPushMatrix();                            // collar
        glTranslatef(0, 0.9f, 0);
        cylY(0.14f, 0.12f);
        glPopMatrix();

        glPushMatrix();                            // arm toward the street
        glTranslatef(0, LAMP_H - 0.05f, 0);
        glRotatef(-90.0f, 0, 1, 0);
        gluCylinder(g_q, 0.05, 0.05, LAMP_ARM, 10, 1);
        glPopMatrix();

        glColor3f(0.12f, 0.12f, 0.14f);            // lamp head
        box(-LAMP_ARM, LAMP_H, 0, 0.95f, 0.14f, 0.34f);
        glColor3f(0.65f, 0.65f, 0.58f);            // lens (day colour)
        box(-LAMP_ARM, LAMP_H - 0.075f, 0, 0.72f, 0.02f, 0.26f);
        glPopMatrix();
    }

    // ---- tree -------------------------------------------------------------------
    void drawTree(int sx, float z, unsigned seed) {
        float s = 0.85f + 0.4f * rand01(seed);
        float g = rand01(seed + 5);

        glPushMatrix();
        glTranslatef(sx * 5.8f, SIDEWALK_Y, z);

        glColor3f(0.22f, 0.22f, 0.24f);            // planter
        box(0, 0.08f, 0, 1.1f, 0.16f, 1.1f);

        glColor3f(0.25f, 0.16f, 0.09f);            // trunk
        glPushMatrix();
        glTranslatef(0, 0.16f, 0);
        cylY(0.10f * s, 1.7f * s);
        glPopMatrix();

        if (hash32(seed) % 3 == 0) {               // pine
            glColor3f(0.04f, 0.20f + 0.05f * g, 0.09f);
            for (int i = 0; i < 3; i++) {
                glPushMatrix();
                glTranslatef(0, (0.9f + i * 0.8f) * s, 0);
                coneY((0.85f - 0.2f * i) * s, 1.2f * s);
                glPopMatrix();
            }
        }
        else {                                   // round tree
            glColor3f(0.06f, 0.22f + 0.10f * g, 0.08f);
            glPushMatrix(); glTranslatef(0, 2.3f * s, 0);                   ball(0.95f * s); glPopMatrix();
            glPushMatrix(); glTranslatef(0.35f * s, 2.0f * s, 0.2f * s);    ball(0.70f * s); glPopMatrix();
            glPushMatrix(); glTranslatef(-0.3f * s, 2.7f * s, -0.15f * s);  ball(0.65f * s); glPopMatrix();
        }
        glPopMatrix();
    }

    // ---- bench, bin, hydrant ----------------------------------------------------
    void drawBench(int sx, float z) {
        glPushMatrix();
        glTranslatef(sx * 6.3f, SIDEWALK_Y, z);
        if (sx < 0) glRotatef(180.0f, 0, 1, 0);    // faces the street (-x local)

        glColor3f(0.35f, 0.22f, 0.12f);            // wood
        box(0.0f, 0.45f, 0, 0.50f, 0.07f, 1.6f);   // seat
        box(0.22f, 0.78f, 0, 0.06f, 0.42f, 1.6f);  // backrest
        glColor3f(0.10f, 0.10f, 0.12f);            // metal legs
        for (int i = -1; i <= 1; i += 2) {
            box(-0.18f, 0.22f, i * 0.7f, 0.05f, 0.44f, 0.05f);
            box(0.18f, 0.22f, i * 0.7f, 0.05f, 0.44f, 0.05f);
            box(0.22f, 0.55f, i * 0.7f, 0.05f, 0.20f, 0.05f);
        }
        glPopMatrix();
    }

    void drawBin(int sx, float z) {
        glPushMatrix();
        glTranslatef(sx * 6.4f, SIDEWALK_Y, z);
        glColor3f(0.15f, 0.25f, 0.20f);
        cylY(0.28f, 0.9f, 16);
        glColor3f(0.08f, 0.08f, 0.09f);
        glPushMatrix(); glTranslatef(0, 0.9f, 0); cylY(0.30f, 0.06f, 16); glPopMatrix();
        glPushMatrix(); glTranslatef(0, 0.55f, 0); cylY(0.29f, 0.05f, 16); glPopMatrix();
        glPopMatrix();
    }

    void drawHydrant(int sx, float z) {
        glPushMatrix();
        glTranslatef(sx * 4.5f, SIDEWALK_Y, z);
        glColor3f(0.75f, 0.08f, 0.06f);
        cylY(0.13f, 0.55f);
        glPushMatrix(); glTranslatef(0, 0.55f, 0); ball(0.13f); glPopMatrix();
        box(0, 0.35f, 0, 0.34f, 0.08f, 0.08f);
        box(0, 0.35f, 0, 0.08f, 0.08f, 0.30f);
        glColor3f(0.2f, 0.2f, 0.22f);
        box(0, 0.04f, 0, 0.30f, 0.08f, 0.30f);
        glPopMatrix();
    }

    // ---- traffic signal ---------------------------------------------------------
    // Pole beside the crosswalk; the head faces the traffic it serves.
    // (Signals blink amber at night, so cars do not need to stop at them.)
    void drawSignal(int sx, float z) {
        float fz = (sx > 0) ? 1.0f : -1.0f;
        glPushMatrix();
        glTranslatef(sx * SIGNAL_X, SIDEWALK_Y, z);

        glColor3f(0.12f, 0.12f, 0.14f);
        cylY(0.06f, 3.5f);
        glColor3f(0.08f, 0.08f, 0.09f);
        box(0, 3.0f, 0, 0.34f, 1.0f, 0.30f);           // head
        for (int i = 0; i < 3; i++)                    // visors
            box(0, 3.3f - i * 0.3f + 0.13f, fz * 0.17f, 0.30f, 0.03f, 0.12f);
        glPopMatrix();
    }

} // namespace

// =============================================================================
//  drawProps  -  entry point called from NightCity.cpp
// =============================================================================
void drawProps() {
    if (!g_q) {
        g_q = gluNewQuadric();
        gluQuadricNormals(g_q, GLU_SMOOTH);
    }

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushMatrix();

    // camera basis + position from the current modelview matrix
    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    g_right[0] = m[0]; g_right[1] = m[4]; g_right[2] = m[8];
    g_up[0] = m[1]; g_up[1] = m[5]; g_up[2] = m[9];
    g_camZ = -(m[8] * m[12] + m[9] * m[13] + m[10] * m[14]);

    const bool night = isNight();
    const int  ms = glutGet(GLUT_ELAPSED_TIME);
    const bool amberOn = ((ms / 500) % 2) == 0;

    // ---- solid pass ---------------------------------------------------------
    for (int k = 0; k < COUNT; k++) {
        float z = Z0 + STEP * k;
        for (int sx = -1; sx <= 1; sx += 2) {
            unsigned seed = (unsigned)(k * 2 + (sx > 0 ? 1 : 0)) * 977u + 13u;
            if (fabsf(z - g_camZ) < DRAW_DIST) drawLamp(sx, z);
            if (fabsf(z + 10.0f - g_camZ) < DRAW_DIST) drawTree(sx, z + 10.0f, seed);
            if (fabsf(z + 5.0f - g_camZ) < DRAW_DIST) {
                if (k % 2 == 0) drawBench(sx, z + 5.0f);
                else            drawBin(sx, z + 5.0f);
            }
            if (k % 3 == 0 && fabsf(z + 15.0f - g_camZ) < DRAW_DIST)
                drawHydrant(sx, z + 15.0f);
        }
    }
    for (int c = 0; c < 2; c++) {
        drawSignal(1, CROSSWALK_Z[c] + 2.4f);
        drawSignal(-1, CROSSWALK_Z[c] - 2.4f);
    }

    // ---- self-lit pass (lamp bulbs, signal lenses) --------------------------
    glDisable(GL_LIGHTING);

    for (int k = 0; k < COUNT; k++) {
        float z = Z0 + STEP * k;
        if (fabsf(z - g_camZ) > DRAW_DIST) continue;
        for (int sx = -1; sx <= 1; sx += 2) {
            float bx, by, bz;
            lampBulbPos(sx, z, bx, by, bz);
            if (night) glColor3f(1.0f, 0.92f, 0.70f);
            else       glColor3f(0.70f, 0.70f, 0.65f);
            glBegin(GL_QUADS);
            glVertex3f(bx - 0.36f, by, bz - 0.13f);
            glVertex3f(bx + 0.36f, by, bz - 0.13f);
            glVertex3f(bx + 0.36f, by, bz + 0.13f);
            glVertex3f(bx - 0.36f, by, bz + 0.13f);
            glEnd();
        }
    }

    for (int c = 0; c < 2; c++)
        for (int sx = -1; sx <= 1; sx += 2) {
            float fz = (sx > 0) ? 1.0f : -1.0f;
            float z = CROSSWALK_Z[c] + (sx > 0 ? 2.4f : -2.4f);
            float x = sx * SIGNAL_X;
            float y = SIDEWALK_Y + 3.0f;
            float lz = z + fz * 0.155f;

            glColor3f(0.25f, 0.03f, 0.03f);  discXY(x, y + 0.3f, lz, 0.10f);   // red (off)
            glColor3f(0.02f, 0.18f, 0.05f);  discXY(x, y - 0.3f, lz, 0.10f);   // green (off)
            if (night && amberOn) glColor3f(1.0f, 0.70f, 0.10f);
            else                  glColor3f(0.30f, 0.20f, 0.03f);
            discXY(x, y, lz, 0.10f);                                           // amber
        }

    // ---- additive glow pass (night only) ------------------------------------
    if (night) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        const GLfloat black[4] = { 0, 0, 0, 1 };
        glFogfv(GL_FOG_COLOR, black);          // additive + fog: fade to black

        // (lamp-post light / glow belongs to Amin: drawLightGlow() in lighting.cpp)
        if (amberOn)
            for (int c = 0; c < 2; c++)
                for (int sx = -1; sx <= 1; sx += 2) {
                    float fz = (sx > 0) ? 1.0f : -1.0f;
                    float z = CROSSWALK_Z[c] + (sx > 0 ? 2.4f : -2.4f);
                    halo(sx * SIGNAL_X, SIDEWALK_Y + 3.0f, z + fz * 0.2f,
                        0.7f, 1.0f, 0.65f, 0.10f, 0.7f);
                }
    }

    glPopMatrix();
    glPopAttrib();
}