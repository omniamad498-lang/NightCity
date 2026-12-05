#include <GL/freeglut.h>
#include "modules.h"

// interaction.cpp - Aya
// handleKey(unsigned char) and isNight() are declared in modules.h.
// Reserved keys (do not use): w a s d r f, ESC, arrows.


static bool g_night = true;    // manual state
static bool g_auto = false;   // automatic day/night switching?
static bool g_autoBase = true;    // state when auto mode started
static int  g_autoStart = 0;       // auto start time (ms)
const  int  AUTO_PERIOD_MS = 30000;

bool isNight()
{
    if (!g_auto)
        return g_night;

    int elapsed = glutGet(GLUT_ELAPSED_TIME) - g_autoStart;
    int periods = elapsed / AUTO_PERIOD_MS;
    return (periods % 2 != 0) ? !g_autoBase : g_autoBase;
}

void handleKey(unsigned char key)
{
    switch (key)
    {
    case 'n':
    {
        bool current = isNight();   // what the user sees right now
        g_auto = false;
        g_night = !current;
        break;
    }
    case 't':
    {
        bool current = isNight();
        if (!g_auto)
        {
            g_autoBase = current;
            g_autoStart = glutGet(GLUT_ELAPSED_TIME);
            g_auto = true;
        }
        else
        {
            g_night = current;      // freeze at the current state
            g_auto = false;
        }
        break;
    }
    default:
        break;
    }
}
