// =============================================================================
//  cars.cpp  -  Traffic: varied vehicles on a closed loop road   (Dina)
//
//  * 9 vehicle types: sedan, hatchback, SUV, sports car, taxi, police car,
//    pickup, van, box truck.
//  * Cars drive down one lane, make a U-turn at the end of the street and
//    come back in the other lane, so they never leave the city.
//  * Cars keep a safe distance from the car in front and show brake lights.
// =============================================================================
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <cmath>
#include "modules.h"

namespace {

    constexpr float PI = 3.14159265f;
    constexpr float RAD2DEG = 57.2957795f;

    // ---- road loop ---------------------------------------------------------------
    // Lane x = +2 drives toward -z, lane x = -2 drives toward +z.
    // U-turns are half circles of radius 2 centred at z = +/-ZT.
    constexpr float LANE_X = 2.0f;
    constexpr float ZT = 88.0f;
    constexpr float R_TURN = 2.0f;
    constexpr float L_STRAIGHT = 2.0f * ZT;
    constexpr float L_ARC = PI * R_TURN;
    constexpr float L_RING = 2.0f * L_STRAIGHT + 2.0f * L_ARC;
    constexpr float DRAW_DIST = 130.0f;

    constexpr int   NUM_CARS = 22;

    enum Type { SEDAN, HATCH, SUV, SPORT, TAXI, POLICE, PICKUP, VAN, TRUCK, NUM_TYPES };

    struct Spec {
        float len, w, R;          // length, width, wheel radius
        float bodyH;              // height of the lower body
        float cabH, cabLen, cabZ; // glass cabin (cars / pickup)
        float lampY;              // height of head / tail lamps
    };

    const Spec SPEC[NUM_TYPES] = {
        //  len   w     R     bodyH cabH  cabLen cabZ    lampY
        { 4.4f, 1.80f, 0.34f, 0.55f, 0.50f, 2.0f, -0.20f, 0.64f },   // SEDAN
        { 3.8f, 1.70f, 0.32f, 0.55f, 0.55f, 2.1f, -0.35f, 0.62f },   // HATCH
        { 4.7f, 1.90f, 0.40f, 0.68f, 0.62f, 2.9f, -0.30f, 0.78f },   // SUV
        { 4.3f, 1.90f, 0.33f, 0.42f, 0.36f, 1.5f, -0.25f, 0.52f },   // SPORT
        { 4.4f, 1.80f, 0.34f, 0.55f, 0.50f, 2.0f, -0.20f, 0.64f },   // TAXI
        { 4.4f, 1.80f, 0.34f, 0.55f, 0.50f, 2.0f, -0.20f, 0.64f },   // POLICE
        { 5.2f, 1.95f, 0.40f, 0.72f, 0.60f, 1.5f,  0.95f, 0.82f },   // PICKUP
        { 5.0f, 2.00f, 0.38f, 1.55f, 0.00f, 0.0f,  0.00f, 0.85f },   // VAN
        { 6.0f, 2.10f, 0.46f, 0.50f, 0.00f, 0.0f,  0.00f, 1.10f }    // TRUCK
    };

    struct Car {
        float s;                 // distance along the loop
        float x, z, ang;         // pose (ang in radians, local +z = driving direction)
        float desired, speed, spin;
        float r, g, b;           // paint
        float r2, g2, b2;        // second colour (truck cargo box)
        int   type;
        bool  braking;
    };

    Car g_cars[NUM_CARS];

    GLUquadric* g_q = nullptr;
    float g_right[3] = { 1, 0, 0 };
    float g_up[3] = { 0, 1, 0 };
    float g_cam[3] = { 0, 0, 0 };

    unsigned g_rng = 20261204u;
    float frand() {
        g_rng = g_rng * 1664525u + 1013904223u;
        return ((g_rng >> 8) & 0xFFFFu) / 65535.0f;
    }
    float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // ---- path ---------------------------------------------------------------------
    void pose(float s, float& x, float& z, float& a) {
        s = fmodf(s, L_RING);
        if (s < 0.0f) s += L_RING;
        if (s < L_STRAIGHT) { x = LANE_X; z = ZT - s; a = PI; return; }
        s -= L_STRAIGHT;
        if (s < L_ARC) {
            float phi = s / R_TURN;
            x = R_TURN * cosf(phi); z = -ZT - R_TURN * sinf(phi); a = PI + phi; return;
        }
        s -= L_ARC;
        if (s < L_STRAIGHT) { x = -LANE_X; z = -ZT + s; a = 0.0f; return; }
        s -= L_STRAIGHT;
        float phi = s / R_TURN;
        x = -R_TURN * cosf(phi); z = ZT + R_TURN * sinf(phi); a = phi;
    }

    // true while the car is in (or about to enter) a U-turn
    bool nearTurn(float s) {
        s = fmodf(s, L_RING);
        if (s < 0.0f) s += L_RING;
        return (s > L_STRAIGHT - 9.0f && s < L_STRAIGHT + L_ARC) ||
            (s > 2.0f * L_STRAIGHT + L_ARC - 9.0f);
    }

    // ---- primitives ---------------------------------------------------------------
    void box(float x, float y, float z, float sx, float sy, float sz) {
        glPushMatrix();
        glTranslatef(x, y, z);
        glScalef(sx, sy, sz);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    void halo(float x, float y, float z, float R, float r, float g, float b, float a) {
        glBegin(GL_TRIANGLE_FAN);
        glColor4f(r, g, b, a);
        glVertex3f(x, y, z);
        glColor4f(r, g, b, 0.0f);
        for (int i = 0; i <= 16; i++) {
            float t = i * (2.0f * PI / 16.0f);
            float c = cosf(t) * R, s = sinf(t) * R;
            glVertex3f(x + g_right[0] * c + g_up[0] * s,
                y + g_right[1] * c + g_up[1] * s,
                z + g_right[2] * c + g_up[2] * s);
        }
        glEnd();
    }

    // quad facing +/- z (local frame), centred at (x, y, z)
    void lensQuad(float x, float y, float z, float hw, float hh) {
        glBegin(GL_QUADS);
        glVertex3f(x - hw, y - hh, z); glVertex3f(x + hw, y - hh, z);
        glVertex3f(x + hw, y + hh, z); glVertex3f(x - hw, y + hh, z);
        glEnd();
    }

    void toWorld(const Car& c, float lx, float lz, float& wx, float& wz) {
        float ca = cosf(c.ang), sa = sinf(c.ang);
        wx = c.x + lx * ca + lz * sa;
        wz = c.z - lx * sa + lz * ca;
    }

    void beginCarFrame(const Car& c) {
        glPushMatrix();
        glTranslatef(c.x, 0.0f, c.z);
        glRotatef(c.ang * RAD2DEG, 0, 1, 0);
    }

    // ---- wheel (axle along local z) ------------------------------------------------
    void drawWheel(float R, float W, float spin) {
        glPushMatrix();
        glRotatef(spin, 0, 0, 1);
        glTranslatef(0, 0, -W * 0.5f);

        glColor3f(0.03f, 0.03f, 0.035f);                       // tire
        gluCylinder(g_q, R, R, W, 20, 1);

        for (int end = 0; end < 2; end++) {
            glPushMatrix();
            glTranslatef(0, 0, end ? W : 0.0f);
            if (!end) glRotatef(180.0f, 0, 1, 0);

            glColor3f(0.05f, 0.05f, 0.055f);
            gluDisk(g_q, 0.0, R, 20, 1);
            glTranslatef(0, 0, 0.004f);
            glColor3f(0.55f, 0.57f, 0.60f);                    // rim
            gluDisk(g_q, 0.0, R * 0.62f, 16, 1);
            glTranslatef(0, 0, 0.004f);
            glColor3f(0.14f, 0.14f, 0.16f);                    // spokes
            for (int k = 0; k < 5; k++) {
                glPushMatrix();
                glRotatef(k * 72.0f, 0, 0, 1);
                glBegin(GL_QUADS);
                glNormal3f(0, 0, 1);
                glVertex3f(-0.025f, 0.0f, 0);       glVertex3f(0.025f, 0.0f, 0);
                glVertex3f(0.025f, R * 0.58f, 0);   glVertex3f(-0.025f, R * 0.58f, 0);
                glEnd();
                glPopMatrix();
            }
            glPopMatrix();
        }
        glPopMatrix();
    }

    // ---- vehicle bodies -------------------------------------------------------------
    void glassCabin(const Spec& S, const Car& c, float top) {
        const float gw = S.w - 0.22f;
        glColor3f(0.04f, 0.07f, 0.10f);                        // glass
        box(0, top + S.cabH * 0.5f, S.cabZ, gw, S.cabH, S.cabLen);
        glColor3f(c.r, c.g, c.b);                              // roof
        box(0, top + S.cabH + 0.03f, S.cabZ, S.w - 0.16f, 0.06f, S.cabLen + 0.10f);
        for (int sx = -1; sx <= 1; sx += 2)                    // pillars
            for (int sz = -1; sz <= 1; sz += 2)
                box(sx * gw * 0.5f, top + S.cabH * 0.5f, S.cabZ + sz * S.cabLen * 0.5f,
                    0.07f, S.cabH, 0.07f);
    }

    void bumpers(const Spec& S, float y) {
        const float hl = S.len * 0.5f;
        glColor3f(0.08f, 0.08f, 0.09f);
        box(0, y, hl + 0.02f, S.w + 0.02f, 0.20f, 0.14f);
        box(0, y, -hl - 0.02f, S.w + 0.02f, 0.20f, 0.14f);
    }

    void drawVehicle(const Car& c) {
        const Spec& S = SPEC[c.type];
        const float hl = S.len * 0.5f;
        const float y0 = S.R * 0.85f;            // underbody height
        const float top = y0 + S.bodyH;

        if (c.type == VAN) {
            glColor3f(c.r, c.g, c.b);
            box(0, y0 + S.bodyH * 0.5f, 0, S.w, S.bodyH, S.len);
            glColor3f(0.04f, 0.07f, 0.10f);
            box(0, y0 + S.bodyH * 0.70f, hl - 0.01f, S.w - 0.25f, S.bodyH * 0.32f, 0.04f);
            for (int sx = -1; sx <= 1; sx += 2)
                box(sx * (S.w * 0.5f + 0.005f), y0 + S.bodyH * 0.70f, hl * 0.45f,
                    0.02f, S.bodyH * 0.30f, S.len * 0.42f);
            bumpers(S, y0 + 0.12f);
        }
        else if (c.type == TRUCK) {
            glColor3f(0.12f, 0.12f, 0.13f);                    // chassis
            box(0, y0 + 0.25f, 0, S.w - 0.10f, 0.5f, S.len);
            glColor3f(c.r, c.g, c.b);                          // cab
            box(0, y0 + 0.5f + 0.7f, hl - 0.9f, S.w, 1.4f, 1.8f);
            glColor3f(0.04f, 0.07f, 0.10f);
            box(0, y0 + 0.5f + 0.95f, hl - 0.01f, S.w - 0.30f, 0.55f, 0.04f);
            for (int sx = -1; sx <= 1; sx += 2)
                box(sx * (S.w * 0.5f + 0.005f), y0 + 0.5f + 0.95f, hl - 0.9f, 0.02f, 0.5f, 1.0f);
            glColor3f(c.r2, c.g2, c.b2);                       // cargo box
            const float cl = S.len - 1.9f;
            box(0, y0 + 0.5f + 1.15f, -hl + cl * 0.5f, S.w, 2.3f, cl);
            bumpers(S, y0 + 0.14f);
        }
        else {
            glColor3f(c.r, c.g, c.b);                          // lower body
            box(0, y0 + S.bodyH * 0.5f, 0, S.w, S.bodyH, S.len);
            glassCabin(S, c, top);
            bumpers(S, 0.36f);
            box(0, 0.52f, hl + 0.005f, 0.9f, 0.14f, 0.02f);

            const float roofY = top + S.cabH + 0.06f;
            if (c.type == TAXI) {
                glColor3f(0.85f, 0.85f, 0.70f);
                box(0, roofY + 0.11f, S.cabZ, 0.55f, 0.18f, 0.26f);
            }
            else if (c.type == POLICE) {
                glColor3f(0.05f, 0.05f, 0.06f);                // dark door panels
                box(0, y0 + S.bodyH * 0.45f, 0, S.w + 0.01f, S.bodyH * 0.35f, S.len * 0.45f);
                box(0, roofY + 0.05f, S.cabZ, 0.9f, 0.08f, 0.28f);   // light bar housing
            }
            else if (c.type == SUV) {
                glColor3f(0.10f, 0.10f, 0.11f);                // roof rails
                for (int sx = -1; sx <= 1; sx += 2)
                    box(sx * (S.w * 0.5f - 0.2f), roofY + 0.04f, S.cabZ, 0.05f, 0.05f, S.cabLen);
            }
            else if (c.type == SPORT) {
                glColor3f(0.06f, 0.06f, 0.07f);                // rear spoiler
                box(0, top + 0.20f, -hl + 0.25f, S.w - 0.10f, 0.05f, 0.32f);
                for (int sx = -1; sx <= 1; sx += 2)
                    box(sx * 0.6f, top + 0.10f, -hl + 0.25f, 0.05f, 0.20f, 0.10f);
            }
            else if (c.type == PICKUP) {
                const float bedEnd = S.cabZ - S.cabLen * 0.5f;           // cabin rear
                const float bedLen = bedEnd + hl;
                const float bedC = -hl + bedLen * 0.5f;
                glColor3f(0.03f, 0.03f, 0.04f);                          // bed floor
                box(0, top + 0.01f, bedC, S.w - 0.14f, 0.02f, bedLen - 0.1f);
                glColor3f(c.r, c.g, c.b);
                for (int sx = -1; sx <= 1; sx += 2)                      // bed walls
                    box(sx * (S.w * 0.5f - 0.03f), top + 0.17f, bedC, 0.06f, 0.34f, bedLen);
                box(0, top + 0.17f, -hl + 0.03f, S.w, 0.34f, 0.06f);     // tailgate
            }
        }

        // wheels
        const float wz = hl - ((c.type == TRUCK) ? 0.95f : 0.80f);
        const float W = S.R * 0.7f;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2) {
                glPushMatrix();
                glTranslatef(sx * (S.w * 0.5f - 0.10f), S.R, sz * wz);
                glRotatef(90.0f, 0, 1, 0);
                drawWheel(S.R, W, c.spin);
                glPopMatrix();
            }
    }

} // namespace

// =============================================================================
//  initCars
// =============================================================================
void initCars() {
    static const float palette[7][3] = {
        { 0.55f, 0.05f, 0.07f },{ 0.06f, 0.12f, 0.40f },{ 0.08f, 0.08f, 0.09f },
        { 0.75f, 0.77f, 0.80f },{ 0.35f, 0.37f, 0.40f },{ 0.05f, 0.30f, 0.20f },
        { 0.85f, 0.85f, 0.88f }
    };
    if (!g_q) {
        g_q = gluNewQuadric();
        gluQuadricNormals(g_q, GLU_SMOOTH);
    }

    const float spacing = L_RING / NUM_CARS;
    for (int i = 0; i < NUM_CARS; i++) {
        Car& c = g_cars[i];
        c.s = i * spacing + frand() * 3.0f;
        c.desired = 8.0f + frand() * 5.0f;
        c.speed = c.desired;
        c.spin = 0.0f;
        c.braking = false;

        float t = frand();
        if (t < 0.20f) c.type = SEDAN;
        else if (t < 0.35f) c.type = HATCH;
        else if (t < 0.50f) c.type = SUV;
        else if (t < 0.58f) c.type = SPORT;
        else if (t < 0.66f) c.type = TAXI;
        else if (t < 0.71f) c.type = POLICE;
        else if (t < 0.81f) c.type = PICKUP;
        else if (t < 0.91f) c.type = VAN;
        else                c.type = TRUCK;

        const float* p = palette[(int)(frand() * 6.99f)];
        c.r = p[0]; c.g = p[1]; c.b = p[2];
        const float* q = palette[(int)(frand() * 6.99f)];
        c.r2 = q[0] * 0.5f + 0.4f; c.g2 = q[1] * 0.5f + 0.4f; c.b2 = q[2] * 0.5f + 0.4f;

        if (c.type == TAXI) { c.r = 0.95f; c.g = 0.72f; c.b = 0.05f; }
        if (c.type == POLICE) { c.r = 0.90f; c.g = 0.90f; c.b = 0.92f; }
        if (c.type == TRUCK || c.type == VAN) c.desired *= 0.85f;
        if (c.type == SPORT)  c.desired *= 1.15f;

        pose(c.s, c.x, c.z, c.ang);
    }
}

// =============================================================================
//  updateCars  -  keep a safe gap to the car in front, slow down in U-turns
// =============================================================================
void updateCars(float dt) {
    dt = clampf(dt, 0.0f, 0.1f);

    for (int i = 0; i < NUM_CARS; i++) {
        Car& c = g_cars[i];
        const float lenI = SPEC[c.type].len;

        float bestGap = 1e9f, minGap = 0.0f;
        int lead = -1;
        for (int j = 0; j < NUM_CARS; j++) {
            if (j == i) continue;
            float d = g_cars[j].s - c.s;
            d = fmodf(d, L_RING);
            if (d <= 0.0f) d += L_RING;
            if (d < bestGap) {
                bestGap = d; lead = j;
                minGap = 0.5f * (lenI + SPEC[g_cars[j].type].len) + 1.2f;
            }
        }

        float target = c.desired;
        if (nearTurn(c.s) && target > 5.0f) target = 5.0f;
        if (lead >= 0 && bestGap < minGap + 9.0f) {
            float f = clampf((bestGap - minGap) / 9.0f, 0.0f, 1.0f);
            float t = g_cars[lead].speed * f;
            if (t < target) target = t;
        }

        if (c.speed < target) c.speed += fminf(4.0f * dt, target - c.speed);
        else                  c.speed -= fminf(9.0f * dt, c.speed - target);
        c.braking = (c.speed > target + 0.5f);

        c.s += c.speed * dt;
        if (c.s >= L_RING) c.s -= L_RING;
        pose(c.s, c.x, c.z, c.ang);

        c.spin += c.speed * dt / SPEC[c.type].R * RAD2DEG;
        if (c.spin > 360.0f) c.spin -= 360.0f;
    }
}

// =============================================================================
//  drawCars
// =============================================================================
void drawCars() {
    if (!g_q) initCars();

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushMatrix();

    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    g_right[0] = m[0]; g_right[1] = m[4]; g_right[2] = m[8];
    g_up[0] = m[1]; g_up[1] = m[5]; g_up[2] = m[9];
    g_cam[0] = -(m[0] * m[12] + m[1] * m[13] + m[2] * m[14]);
    g_cam[1] = -(m[4] * m[12] + m[5] * m[13] + m[6] * m[14]);
    g_cam[2] = -(m[8] * m[12] + m[9] * m[13] + m[10] * m[14]);

    const bool night = isNight();
    const int  ms = glutGet(GLUT_ELAPSED_TIME);

    // ---- shadows ---------------------------------------------------------------
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColor4f(0.0f, 0.0f, 0.0f, 0.45f);
    for (int i = 0; i < NUM_CARS; i++) {
        const Car& c = g_cars[i];
        if (fabsf(c.z - g_cam[2]) > DRAW_DIST) continue;
        const Spec& S = SPEC[c.type];
        beginCarFrame(c);
        float hw = S.w * 0.5f + 0.15f, hl = S.len * 0.5f + 0.1f;
        glBegin(GL_QUADS);
        glVertex3f(-hw, 0.055f, -hl); glVertex3f(hw, 0.055f, -hl);
        glVertex3f(hw, 0.055f, hl); glVertex3f(-hw, 0.055f, hl);
        glEnd();
        glPopMatrix();
    }
    glPopAttrib();

    // ---- solid vehicles --------------------------------------------------------
    const GLfloat spec[4] = { 0.5f, 0.5f, 0.5f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 60.0f);
    for (int i = 0; i < NUM_CARS; i++) {
        const Car& c = g_cars[i];
        if (fabsf(c.z - g_cam[2]) > DRAW_DIST) continue;
        beginCarFrame(c);
        drawVehicle(c);
        glPopMatrix();
    }

    // ---- self-lit parts: lamps, taxi sign, police light bar --------------------
    glDisable(GL_LIGHTING);
    const bool policeA = ((ms / 250) % 2) == 0;
    for (int i = 0; i < NUM_CARS; i++) {
        const Car& c = g_cars[i];
        if (fabsf(c.z - g_cam[2]) > DRAW_DIST) continue;
        const Spec& S = SPEC[c.type];
        const float hl = S.len * 0.5f;
        const float lx = S.w * 0.5f - 0.28f;
        beginCarFrame(c);

        for (int s = -1; s <= 1; s += 2) {
            if (night) glColor3f(1.0f, 0.96f, 0.80f); else glColor3f(0.75f, 0.78f, 0.80f);
            lensQuad(s * lx, S.lampY, hl + 0.012f, 0.17f, 0.07f);        // head lamp

            if (c.braking)  glColor3f(1.00f, 0.15f, 0.08f);
            else if (night) glColor3f(0.70f, 0.05f, 0.03f);
            else            glColor3f(0.40f, 0.05f, 0.05f);
            lensQuad(s * lx, S.lampY + 0.04f, -hl - 0.012f, 0.17f, 0.07f); // tail lamp
        }

        const float roofY = S.R * 0.85f + S.bodyH + S.cabH + 0.06f;
        if (c.type == TAXI) {
            if (night) glColor3f(1.0f, 0.95f, 0.6f); else glColor3f(0.85f, 0.85f, 0.7f);
            lensQuad(0, roofY + 0.11f, S.cabZ + 0.135f, 0.22f, 0.06f);
            lensQuad(0, roofY + 0.11f, S.cabZ - 0.135f, 0.22f, 0.06f);
        }
        else if (c.type == POLICE) {
            for (int s = -1; s <= 1; s += 2) {
                bool red = (s < 0) ? policeA : !policeA;
                if (red) glColor3f(1.0f, 0.1f, 0.1f); else glColor3f(0.1f, 0.3f, 1.0f);
                box(s * 0.28f, roofY + 0.11f, S.cabZ, 0.30f, 0.07f, 0.22f);
            }
        }
        glPopMatrix();
    }

    // ---- additive glow: beams on the road + halos -------------------------------
    if (night) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        const GLfloat black[4] = { 0, 0, 0, 1 };
        glFogfv(GL_FOG_COLOR, black);          // additive + fog: fade to black

        for (int i = 0; i < NUM_CARS; i++) {
            const Car& c = g_cars[i];
            if (fabsf(c.z - g_cam[2]) > DRAW_DIST) continue;
            const Spec& S = SPEC[c.type];
            const float hl = S.len * 0.5f;
            const float lx = S.w * 0.5f - 0.28f;

            beginCarFrame(c);                  // headlight beam on the road
            glBegin(GL_QUADS);
            glColor4f(1.0f, 0.95f, 0.75f, 0.40f);
            glVertex3f(-0.9f, 0.065f, hl); glVertex3f(0.9f, 0.065f, hl);
            glColor4f(1.0f, 0.95f, 0.75f, 0.0f);
            glVertex3f(3.0f, 0.065f, hl + 11.0f); glVertex3f(-3.0f, 0.065f, hl + 11.0f);
            glEnd();
            glPopMatrix();

            // halos: only visible from the side the lamps point to
            float fx = sinf(c.ang), fz = cosf(c.ang);
            float dx = g_cam[0] - c.x, dy = g_cam[1] - 0.6f, dz = g_cam[2] - c.z;
            float dist = sqrtf(dx * dx + dy * dy + dz * dz) + 0.001f;
            float k = (dx * fx + dz * fz) / dist;            // -1 .. 1

            for (int s = -1; s <= 1; s += 2) {
                float wx, wz;
                if (k > 0.1f) {
                    toWorld(c, s * lx, hl + 0.05f, wx, wz);
                    halo(wx, S.lampY, wz, 0.9f, 1.0f, 0.95f, 0.75f, 0.75f * k);
                }
                if (k < -0.1f) {
                    toWorld(c, s * lx, -hl - 0.05f, wx, wz);
                    halo(wx, S.lampY + 0.04f, wz, c.braking ? 1.0f : 0.55f,
                        1.0f, 0.10f, 0.05f, (c.braking ? 0.95f : 0.55f) * (-k));
                }
            }
        }
    }

    glPopMatrix();
    glPopAttrib();
}