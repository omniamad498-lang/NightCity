#include <GL/freeglut.h>
#include <cmath>
#include "modules.h"

float camX = 0.0f, camY = 3.0f, camZ = 12.0f;
float yaw = 0.0f; // radians


void drawBuilding(float x, float z, float w, float h, float d) {
    glPushMatrix();
    glTranslatef(x, h / 2, z);
    glScalef(w, h, d);
    glColor3f(0.2f, 0.22f, 0.3f);
    glutSolidCube(1.0);
    glPopMatrix();
}

void drawStreet() {
    glColor3f(0.05f, 0.05f, 0.06f);
    glBegin(GL_QUADS);
    glVertex3f(-4, 0.01f, -50);
    glVertex3f(-4, 0.01f, 50);
    glVertex3f(4, 0.01f, 50);
    glVertex3f(4, 0.01f, -50);
    glEnd();

}

void drawRoadLines() {
    glColor3f(0.9f, 0.9f, 0.9f);
    for (int z = -48; z < 50; z += 6) {
        glBegin(GL_QUADS);
        glVertex3f(-0.15f, 0.02f, z);
        glVertex3f(-0.15f, 0.02f, z + 3);
        glVertex3f(0.15f, 0.02f, z + 3);
        glVertex3f(0.15f, 0.02f, z);
        glEnd();
    }
}




void display() {
    glClearColor(0.02f, 0.03f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    float lx = sinf(yaw), lz = -cosf(yaw);
    gluLookAt(camX, camY, camZ,
        camX + lx, camY - 0.2f, camZ + lz,
        0.0f, 1.0f, 0.0f);

    // ground
    glColor3f(0.12f, 0.12f, 0.15f);
    glBegin(GL_QUADS);
    glVertex3f(-50, 0, -50);
    glVertex3f(-50, 0, 50);
    glVertex3f(50, 0, 50);
    glVertex3f(50, 0, -50);
    glEnd();

    // street & buildings
    drawStreet();
    for (int i = 0; i < 8; i++) {
        drawBuilding(-10, -40 + i * 11, 6, 8 + (i % 3) * 5, 6);
        drawBuilding(10, -40 + i * 11, 6, 10 + ((i + 1) % 3) * 5, 6);
    }

    drawRoadLines();

    drawProps();
    // test cube
    //glPushMatrix();
    //glTranslatef(0.0f, 1.0f, 0.0f);
    //glColor3f(0.9f, 0.6f, 0.2f);
    //glutSolidCube(2.0);
    //glPopMatrix();

    drawCars();
    drawHUD();
    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, (double)w / h, 0.1, 200.0);
    glMatrixMode(GL_MODELVIEW);
}

void keyboard(unsigned char key, int, int) {
    float speed = 0.5f;
    float fx = sinf(yaw), fz = -cosf(yaw);
    float rx = cosf(yaw), rz = sinf(yaw);
    if (key == 'w') { camX += fx * speed; camZ += fz * speed; }
    if (key == 's') { camX -= fx * speed; camZ -= fz * speed; }
    if (key == 'd') { camX += rx * speed; camZ += rz * speed; }
    if (key == 'a') { camX -= rx * speed; camZ -= rz * speed; }
    if (key == 27) exit(0);
    glutPostRedisplay();
}

void special(int key, int, int) {
    if (key == GLUT_KEY_LEFT)  yaw -= 0.05f;
    if (key == GLUT_KEY_RIGHT) yaw += 0.05f;
    if (key == GLUT_KEY_UP)    camY += 0.3f;
    if (key == GLUT_KEY_DOWN)  camY -= 0.3f;
    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1000, 650);
    glutCreateWindow("Night City - Stage 1");
    glEnable(GL_DEPTH_TEST);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(special);

    // ..
    loadTextures();
    setupLighting();
    initCars();
    initSky();
    
    //
    glutMainLoop();
    return 0;
}
