// =============================================================================
//  polish.cpp  -  2D heads-up display (HUD)                         (Omnia)
//
//  drawHUD() is called last in NightCity.cpp's display(). It draws:
//    - title, FPS and day / night mode   (top left)
//    - compass heading and position      (top right)
//    - controls help                     (bottom left)
//  Press H to hide / show it (toggleHUD() is called from NightCity.cpp).
//
//  Everything it changes (projection, lighting, depth, fog, blending...)
//  is restored before it returns.
//
//  Course algorithms used here (all plot pixels with GL_POINTS):
//    - Bresenham line     (Ch. 2): the borders of the HUD panels
//    - Midpoint circle    (Ch. 3): the compass ring and its hub
//    - Simple DDA line    (Ch. 2): the compass needle and the tick marks
// =============================================================================
#include <GL/freeglut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "modules.h"

#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

namespace {

    bool g_visible = true;

    void* const FONT_BIG = GLUT_BITMAP_HELVETICA_18;
    void* const FONT_SMALL = GLUT_BITMAP_HELVETICA_12;

    void text(float x, float y, void* font, const char* s) {
        glRasterPos2f(x, y);                       // colour must be set before this call
        glutBitmapString(font, (const unsigned char*)s);
    }

    // ---- pixel algorithms ---------------------------------------------------------
    // A pixel (x, y) is plotted as a point at its centre (x + 0.5, y + 0.5).
    inline void plot(int x, int y) { glVertex2f(x + 0.5f, y + 0.5f); }

    // Bresenham line (integer arithmetic only, works in all octants)
    void bresenhamLine(int x0, int y0, int x1, int y1) {
        int dx = std::abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
        int dy = -std::abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
        int err = dx + dy;                         // decision variable
        glBegin(GL_POINTS);
        for (;;) {
            plot(x0, y0);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; } // step in x
            if (e2 <= dx) { err += dx; y0 += sy; } // step in y
        }
        glEnd();
    }

    // Simple DDA line: one increment per step along the longer axis
    void ddaLine(float x0, float y0, float x1, float y1) {
        float dx = x1 - x0, dy = y1 - y0;
        int steps = (int)(fmaxf(fabsf(dx), fabsf(dy)) + 0.5f);
        if (steps == 0) steps = 1;
        float xinc = dx / steps, yinc = dy / steps;
        float x = x0, y = y0;
        glBegin(GL_POINTS);
        for (int i = 0; i <= steps; i++) {
            plot((int)floorf(x + 0.5f), (int)floorf(y + 0.5f));
            x += xinc; y += yinc;
        }
        glEnd();
    }

    // Midpoint (Bresenham) circle: one octant is computed, the other 7 by symmetry
    void midpointCircle(int cx, int cy, int r) {
        int x = 0, y = r, d = 1 - r;
        glBegin(GL_POINTS);
        while (x <= y) {
            plot(cx + x, cy + y); plot(cx - x, cy + y);
            plot(cx + x, cy - y); plot(cx - x, cy - y);
            plot(cx + y, cy + x); plot(cx - y, cy + x);
            plot(cx + y, cy - x); plot(cx - y, cy - x);
            if (d < 0) d += 2 * x + 3;
            else { d += 2 * (x - y) + 5; y--; }
            x++;
        }
        glEnd();
    }

    // translucent dark panel with a 1-pixel Bresenham border
    void panel(float fx, float fy, float fw, float fh) {
        glColor4f(0.02f, 0.03f, 0.07f, 0.62f);
        glBegin(GL_QUADS);
        glVertex2f(fx, fy); glVertex2f(fx + fw, fy);
        glVertex2f(fx + fw, fy + fh); glVertex2f(fx, fy + fh);
        glEnd();

        const int x0 = (int)fx, y0 = (int)fy, x1 = (int)(fx + fw), y1 = (int)(fy + fh);
        glColor4f(0.15f, 0.85f, 1.0f, 0.90f);
        bresenhamLine(x0, y0, x1, y0);
        bresenhamLine(x1, y0, x1, y1);
        bresenhamLine(x1, y1, x0, y1);
        bresenhamLine(x0, y1, x0, y0);
    }

    // Compass: ring (midpoint circle), ticks and needle (DDA). The needle points
    // to the north; `headingDeg` is where the camera looks (0 = north, 90 = east).
    void drawCompass(int cx, int cy, int R, float headingDeg) {
        const float th = headingDeg * 0.0174532925f;

        glPointSize(1.0f);
        glColor4f(0.15f, 0.85f, 1.0f, 0.95f);
        midpointCircle(cx, cy, R);                 // ring
        midpointCircle(cx, cy, 2);                 // hub

        for (int k = 0; k < 8; k++) {              // tick marks (rotate with the view)
            float a = k * 0.78539816f - th;        // bearing k*45 deg seen from the camera
            float sx = sinf(a), sy = cosf(a);
            float inner = (k % 2 == 0) ? R - 6.0f : R - 3.0f;
            if (k == 0) glColor4f(1.0f, 0.25f, 0.25f, 1.0f);
            else        glColor4f(0.15f, 0.85f, 1.0f, 0.95f);
            ddaLine(cx + sx * inner, cy + sy * inner, cx + sx * (R - 1.0f), cy + sy * (R - 1.0f));
        }

        const float nx = -sinf(th), ny = cosf(th); // screen direction of the north
        glPointSize(2.0f);
        glColor4f(1.0f, 0.25f, 0.25f, 1.0f);       // north half of the needle
        ddaLine((float)cx, (float)cy, cx + nx * (R - 8.0f), cy + ny * (R - 8.0f));
        glColor4f(0.90f, 0.92f, 0.96f, 1.0f);      // south half
        ddaLine((float)cx, (float)cy, cx - nx * (R - 14.0f), cy - ny * (R - 14.0f));
        glPointSize(1.0f);

        glColor3f(1.0f, 0.35f, 0.35f);             // "N" next to the north tick
        text(cx + nx * (R + 9.0f) - 4.0f, cy + ny * (R + 9.0f) - 4.0f, FONT_SMALL, "N");
    }

    // frames per second, refreshed twice a second
    float updateFps() {
        static int   frames = 0;
        static int   last = 0;
        static float fps = 0.0f;
        frames++;
        int now = glutGet(GLUT_ELAPSED_TIME);
        if (now - last >= 500) {
            fps = frames * 1000.0f / (float)(now - last);
            frames = 0;
            last = now;
        }
        return fps;
    }

    const char* compassName(int deg) {
        static const char* names[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
        int i = ((deg + 22) / 45) % 8;
        return names[i];
    }

} // namespace

void toggleHUD() { g_visible = !g_visible; }

void drawHUD()
{
    const float fps = updateFps();

    // camera position and heading from the current view matrix
    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    const float camX = -(m[0] * m[12] + m[1] * m[13] + m[2] * m[14]);
    const float camZ = -(m[8] * m[12] + m[9] * m[13] + m[10] * m[14]);
    const float fx = -m[2], fz = -m[10];                      // view direction
    float headingF = atan2f(fx, -fz) * 57.2957795f;           // 0 = looking toward -z ("N")
    if (headingF < 0.0f) headingF += 360.0f;
    const int heading = (int)(headingF + 0.5f) % 360;

    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    const float W = (float)vp[2], H = (float)vp[3];

    // ---- switch to a 2D pixel-based projection -------------------------------
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, W, 0.0, H, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_MULTISAMPLE);                  // exact pixels for the line / circle algorithms
    glDisable(GL_POINT_SMOOTH);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    char buf[96];
    const bool night = isNight();

    if (g_visible) {
        // ---- top left: title, FPS, mode --------------------------------------
        const float px = 12.0f, pw = 210.0f, ph = 84.0f, py = H - 12.0f - ph;
        panel(px, py, pw, ph);

        glColor3f(0.30f, 0.92f, 1.0f);
        text(px + 12.0f, py + ph - 26.0f, FONT_BIG, "NIGHT CITY");

        glColor3f(0.92f, 0.92f, 0.96f);
        std::snprintf(buf, sizeof(buf), "FPS: %.0f", fps);
        text(px + 12.0f, py + ph - 48.0f, FONT_SMALL, buf);

        if (night) glColor3f(0.55f, 0.70f, 1.0f); else glColor3f(1.0f, 0.88f, 0.40f);
        std::snprintf(buf, sizeof(buf), "Mode: %s", night ? "NIGHT" : "DAY");
        text(px + 12.0f, py + ph - 68.0f, FONT_SMALL, buf);

        // ---- top right: compass (midpoint circle + DDA needle) and position ---
        const float cw = 206.0f, ch = 92.0f, cx = W - 12.0f - cw, cy = H - 12.0f - ch;
        panel(cx, cy, cw, ch);
        drawCompass((int)(cx + 50.0f), (int)(cy + ch * 0.5f), 26, headingF);

        glColor3f(0.30f, 0.92f, 1.0f);
        std::snprintf(buf, sizeof(buf), "%s  %03d", compassName(heading), heading);
        text(cx + 100.0f, cy + ch - 30.0f, FONT_BIG, buf);

        glColor3f(0.92f, 0.92f, 0.96f);
        std::snprintf(buf, sizeof(buf), "X %.1f", camX + 0.0f);
        text(cx + 100.0f, cy + 30.0f, FONT_SMALL, buf);
        std::snprintf(buf, sizeof(buf), "Z %.1f", camZ + 0.0f);
        text(cx + 100.0f, cy + 14.0f, FONT_SMALL, buf);

        // ---- bottom left: controls -------------------------------------------
        static const char* keys[8] = { "W A S D", "Shift", "R / F", "Arrows",
                                       "N", "T", "H", "ESC" };
        static const char* acts[8] = { "Move", "Sprint", "Up / Down", "Look around",
                                       "Day / Night", "Auto day / night",
                                       "Hide HUD", "Quit" };
        const float lh = 17.0f, pw2 = 210.0f, ph2 = 8 * lh + 16.0f;
        const float bx = 12.0f, by = 12.0f;
        panel(bx, by, pw2, ph2);
        for (int i = 0; i < 8; i++) {
            float y = by + ph2 - 20.0f - i * lh;
            glColor3f(0.30f, 0.92f, 1.0f);
            text(bx + 12.0f, y, FONT_SMALL, keys[i]);
            glColor3f(0.92f, 0.92f, 0.96f);
            text(bx + 86.0f, y, FONT_SMALL, acts[i]);
        }
    }
    else {
        glColor4f(1.0f, 1.0f, 1.0f, 0.55f);
        text(14.0f, 14.0f, FONT_SMALL, "H: show HUD");
    }

    // ---- restore -----------------------------------------------------------------
    glPopMatrix();                              // modelview
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}
