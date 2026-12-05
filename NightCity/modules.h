#pragma once
// Amin - Lighting
void setupLighting();
void updateLighting(float dt);
void applyLights();          // called every frame right after gluLookAt
void drawLightGlow();        // additive glow of the street lamps (after cars are drawn)
// Omar - Textures
void loadTextures();
enum TexId { TEX_BUILDING, TEX_ASPHALT, TEX_SIDEWALK, TEX_GROUND, TEX_COUNT };
unsigned int getTexture(int id);     // OpenGL texture name (0 if invalid)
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
void toggleHUD();            // 'h' key (called from NightCity.cpp)

// ---- Shared street-lamp layout --------------------------------------------
// Haneen draws the lamp posts, Amin lights them. Lamps stand on both sides:
// bulb at (+/-LAMP_BULB_X, LAMP_BULB_Y, LAMP_Z0 + i * LAMP_STEP), i = 0..LAMP_ROWS-1
constexpr int   LAMP_ROWS = 10;
constexpr float LAMP_Z0 = -90.0f;
constexpr float LAMP_STEP = 20.0f;
constexpr float LAMP_BULB_X = 3.2f;
constexpr float LAMP_BULB_Y = 5.83f;
