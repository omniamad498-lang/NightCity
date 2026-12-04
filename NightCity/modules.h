#pragma once
// Amin - Lighting
void setupLighting();
void updateLighting(float dt);
void applyLights();          // called every frame right after gluLookAt
// Omar - Textures
void loadTextures();
// Dina - Cars
void initCars();
void updateCars(float dt);
void drawCars();
// Rawda - Sky
void initSky();
void updateSky(float dt);
void drawSky();
// Aya - Interaction
void handleKey(unsigned char key);
bool isNight();
// Haneen - Props
void drawProps();
// Omnia
void drawHUD();