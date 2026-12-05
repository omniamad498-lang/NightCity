// =============================================================================
//  lighting.cpp  -  Scene lighting: sun / moon light + street-lamp glow  (Amin)
// =============================================================================
#include <GL/freeglut.h>
#include <cmath>
#include "modules.h"

// 0 = full day, 1 = full night. Fades smoothly when isNight() changes.
static float g_nightMix = 1.0f;

// Blend day / night values and send them to GL_LIGHT0
static void applyLightColors()
{
    const GLfloat dayAmbient[] = { 0.65f, 0.65f, 0.65f, 1.0f };
    const GLfloat nightAmbient[] = { 0.08f, 0.10f, 0.20f, 1.0f };

    const GLfloat dayDiffuse[] = { 1.00f, 0.95f, 0.85f, 1.0f };
    const GLfloat nightDiffuse[] = { 0.22f, 0.28f, 0.50f, 1.0f };

    const GLfloat daySpecular[] = { 0.70f, 0.70f, 0.65f, 1.0f };
    const GLfloat nightSpecular[] = { 0.25f, 0.30f, 0.45f, 1.0f };

    GLfloat ambient[4], diffuse[4], specular[4];
    for (int i = 0; i < 4; i++)
    {
        ambient[i] = dayAmbient[i] * (1.0f - g_nightMix) + nightAmbient[i] * g_nightMix;
        diffuse[i] = dayDiffuse[i] * (1.0f - g_nightMix) + nightDiffuse[i] * g_nightMix;
        specular[i] = daySpecular[i] * (1.0f - g_nightMix) + nightSpecular[i] * g_nightMix;
    }

    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, specular);
}

void setupLighting()
{
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    // start in the correct state (no fade from day to night at program start)
    g_nightMix = isNight() ? 1.0f : 0.0f;
    applyLightColors();
}

// Called every frame right after gluLookAt, so the light stays fixed in the world.
// w = 0 -> directional light (sun / moon). Same direction as the sky in sky.cpp.
void applyLights()
{
    GLfloat dir[4] = { -0.4f, 0.55f, -0.73f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, dir);
}

void updateLighting(float dt)
{
    float target = isNight() ? 1.0f : 0.0f;

    if (g_nightMix < target)
        g_nightMix = fminf(g_nightMix + 1.5f * dt, target);
    else
        g_nightMix = fmaxf(g_nightMix - 1.5f * dt, target);

    applyLightColors();
    // Fog colour is handled in NightCity.cpp (applyAtmosphere), not here.
}

// Additive glow around the street lamps (called after the cars are drawn)
void drawLightGlow()
{
    if (!isNight()) return;

    glPushAttrib(GL_ALL_ATTRIB_BITS);

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);

    const GLfloat black[4] = { 0, 0, 0, 1 };
    glFogfv(GL_FOG_COLOR, black);          // additive + fog: fade to black

    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);

    float rx = m[0], ry = m[4], rz = m[8];
    float ux = m[1], uy = m[5], uz = m[9];

    for (int i = 0; i < LAMP_ROWS; i++)
    {
        for (int s = -1; s <= 1; s += 2)
        {
            float x = s * LAMP_BULB_X;
            float y = LAMP_BULB_Y;
            float z = LAMP_Z0 + i * LAMP_STEP;

            // light pool on the ground
            glBegin(GL_TRIANGLE_FAN);
            glColor4f(1.0f, 0.82f, 0.50f, 0.30f);
            glVertex3f(x, 0.13f, z);
            glColor4f(1.0f, 0.82f, 0.50f, 0.0f);
            for (int k = 0; k <= 24; k++)
            {
                float t = k * 6.2831853f / 24.0f;
                glVertex3f(x + 4.4f * cosf(t), 0.13f, z + 4.4f * sinf(t));
            }
            glEnd();

            // halo around the bulb (always faces the camera)
            glBegin(GL_TRIANGLE_FAN);
            glColor4f(1.0f, 0.85f, 0.55f, 0.55f);
            glVertex3f(x, y - 0.05f, z);
            glColor4f(1.0f, 0.85f, 0.55f, 0.0f);
            for (int k = 0; k <= 18; k++)
            {
                float t = k * 6.2831853f / 18.0f;
                float c = 1.7f * cosf(t);
                float sn = 1.7f * sinf(t);
                glVertex3f(x + rx * c + ux * sn,
                    y - 0.05f + ry * c + uy * sn,
                    z + rz * c + uz * sn);
            }
            glEnd();
        }
    }

    glPopAttrib();
}
