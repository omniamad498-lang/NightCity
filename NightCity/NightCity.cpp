// =============================================================================
//  NightCity.cpp  -  Main scene, camera, input and main loop   (Omnia)
// =============================================================================
#include <GL/freeglut.h>
#include <GL/glu.h>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include "modules.h"

// -----------------------------------------------------------------------------
//  Configuration
// -----------------------------------------------------------------------------
namespace cfg {
    constexpr int   WINDOW_W = 1000;
    constexpr int   WINDOW_H = 650;
    constexpr float FOV = 60.0f;
    constexpr float NEAR_PLANE = 0.5f;
    constexpr float FAR_PLANE = 200.0f;

    constexpr float WORLD_HALF = 50.0f;   // ground is 100 x 100
    constexpr float ROAD_HALF_W = 4.0f;
    constexpr float MOVE_SPEED = 8.0f;    // units / second
    constexpr float SPRINT_MULT = 2.0f;
    constexpr float TURN_SPEED = 1.8f;    // radians / second
    constexpr float PITCH_LIMIT = 1.2f;    // radians
    constexpr float MAX_DT = 0.1f;    // clamp to avoid huge jumps

    constexpr int   BUILDING_ROWS = 8;
    constexpr float BUILDING_X = 10.0f;
}

// -----------------------------------------------------------------------------
//  Camera
// -----------------------------------------------------------------------------
struct Camera {
    float x = 0.0f, y = 3.0f, z = 12.0f;
    float yaw = 0.0f;       // radians, 0 = looking toward -Z
    float pitch = -0.15f;   // radians
} cam;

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
//  Scene helpers
// -----------------------------------------------------------------------------
static void drawQuadXZ(float x0, float z0, float x1, float z1, float y) {
    glNormal3f(0.0f, 1.0f, 0.0f);
    glBegin(GL_QUADS);
    glVertex3f(x0, y, z0);
    glVertex3f(x0, y, z1);
    glVertex3f(x1, y, z1);
    glVertex3f(x1, y, z0);
    glEnd();
}

static void drawGround() {
    glColor3f(0.12f, 0.12f, 0.15f);
    drawQuadXZ(-cfg::WORLD_HALF, -cfg::WORLD_HALF,
        cfg::WORLD_HALF, cfg::WORLD_HALF, 0.0f);
}

static void drawStreet() {
    glColor3f(0.05f, 0.05f, 0.06f);
    drawQuadXZ(-cfg::ROAD_HALF_W, -cfg::WORLD_HALF,
        cfg::ROAD_HALF_W, cfg::WORLD_HALF, 0.02f);
}

static void drawRoadLines() {
    glColor3f(0.9f, 0.9f, 0.9f);
    for (int z = -48; z < 50; z += 6)
        drawQuadXZ(-0.15f, (float)z, 0.15f, (float)(z + 3), 0.04f);
}

static void drawBuilding(float x, float z, float w, float h, float d) {
    glPushMatrix();
    glTranslatef(x, h * 0.5f, z);
    glScalef(w, h, d);
    glColor3f(0.2f, 0.22f, 0.3f);
    glutSolidCube(1.0);
    glPopMatrix();
}

static void drawBuildings() {
    for (int i = 0; i < cfg::BUILDING_ROWS; i++) {
        float z = -40.0f + i * 11.0f;
        drawBuilding(-cfg::BUILDING_X, z, 6.0f, 8.0f + (i % 3) * 5.0f, 6.0f);
        drawBuilding(cfg::BUILDING_X, z, 6.0f, 10.0f + ((i + 1) % 3) * 5.0f, 6.0f);
    }
}

// -----------------------------------------------------------------------------
//  Update (called every frame from idle)
// -----------------------------------------------------------------------------
static void updateCamera(float dt) {
    // Turning / looking
    if (g_special[GLUT_KEY_LEFT])  cam.yaw -= cfg::TURN_SPEED * dt;
    if (g_special[GLUT_KEY_RIGHT]) cam.yaw += cfg::TURN_SPEED * dt;
    if (g_special[GLUT_KEY_UP])    cam.pitch += cfg::TURN_SPEED * dt;
    if (g_special[GLUT_KEY_DOWN])  cam.pitch -= cfg::TURN_SPEED * dt;
    cam.pitch = clampf(cam.pitch, -cfg::PITCH_LIMIT, cfg::PITCH_LIMIT);

    // Movement on the ground plane
    float fx = sinf(cam.yaw), fz = -cosf(cam.yaw);
    float rx = cosf(cam.yaw), rz = sinf(cam.yaw);
    float step = cfg::MOVE_SPEED * (g_shift ? cfg::SPRINT_MULT : 1.0f) * dt;

    if (g_keys['w']) { cam.x += fx * step; cam.z += fz * step; }
    if (g_keys['s']) { cam.x -= fx * step; cam.z -= fz * step; }
    if (g_keys['d']) { cam.x += rx * step; cam.z += rz * step; }
    if (g_keys['a']) { cam.x -= rx * step; cam.z -= rz * step; }

    // Vertical movement
    if (g_keys['r']) cam.y += step;
    if (g_keys['f']) cam.y -= step;

    // Keep the camera inside the world
    const float limit = cfg::WORLD_HALF - 2.0f;
    cam.x = clampf(cam.x, -limit, limit);
    cam.z = clampf(cam.z, -limit, limit);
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
    glClearColor(0.02f, 0.03f, 0.08f, 1.0f);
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

    applyLights();        // Amin   - must come right after gluLookAt

    drawSky();            // Rawda  - background first

    drawGround();
    drawStreet();
    drawRoadLines();
    drawBuildings();

    drawProps();          // Haneen
    drawCars();           // Dina

    drawHUD();            // Omnia  - overlay last (polish.cpp)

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
    glShadeModel(GL_SMOOTH);

    // Lets glColor3f keep working when Amin enables GL_LIGHTING
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
}

static void initModules() {
    loadTextures();     // Omar
    setupLighting();    // Amin
    initCars();         // Dina
    initSky();          // Rawda
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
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