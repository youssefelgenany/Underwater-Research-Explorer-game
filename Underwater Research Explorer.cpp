#include <cstdlib> // Required for general utilities (like exit)
#define GLUT_DISABLE_ATEXIT_HACK // Required definition

// Use <glut.h> as requested (standard for FreeGLUT/some environments)
#include <glut.h> 
#include <cmath>
#include <iostream>
#include <vector>
#include <ctime>
#include <string>
#include <windows.h>  // For Windows sound functions
#include <mmsystem.h> // For multimedia sound functions
#pragma comment(lib, "winmm.lib") // Link Windows multimedia library
#include <direct.h>   // For _getcwd (get current directory)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// --- Configuration Constants ---
const float SCENE_SIZE = 10.0f;
const float GROUND_HEIGHT = -0.5f;
const float CEILING_HEIGHT = 8.0f;
const float PLAYER_SPEED = 0.01f;
const int GAME_TIME_SECONDS = 90;
const int MAX_GOALS = 3;

// --- Global State Variables ---
int windowWidth = 800;
int windowHeight = 600;

// Game State
enum GameState { MENU, RUNNING, WIN, LOSE };
GameState gameState = MENU;
long startTime;

// Sound State
bool backgroundMusicPlaying = false;
bool winSoundPlayed = false;
bool loseSoundPlayed = false;

// Player State
float playerX = 0.0f, playerY = 1.0f, playerZ = 0.0f;
float playerYaw = 0.0f;    // Rotation around Y-axis (direction)
float playerPitch = 0.0f;  // Rotation around X-axis (tilt for swimming)
float playerRadius = 0.5f;
bool isMoving = false;

// Camera State
float camAngleX = 0.0f; // For FREE camera vertical mouse control
float camAngleY = 0.0f; // For FREE camera horizontal mouse control
enum CameraMode { FREE, FRONT, SIDE, TOP };
CameraMode cameraMode = FREE;

// Camera position for free movement (independent of player)
float camX = 0.0f, camY = 3.0f, camZ = 5.0f;
float camLookX = 0.0f, camLookY = 0.0f, camLookZ = 0.0f;

// Animation & Collision State
float goalRotation = 0.0f;
bool objectAnimationToggles[5] = { false, false, false, false, false }; // F, G, H, J, K

// Bubble particle system
struct Bubble {
    float x, y, z;
    float speed;
    float size;
    float life;
};

const int MAX_BUBBLES = 50;
Bubble bubbles[MAX_BUBBLES];
bool bubblesInitialized = false;

// Goal State (Oxygen Cells)
struct Goal {
    float x, y, z;
    bool collected;
    float radius;
};

Goal goals[MAX_GOALS] = {
    {6.0f, 2.0f, 6.0f, false, 0.5f},
    {-7.0f, 4.0f, 0.0f, false, 0.5f},
    {0.0f, 6.0f, -7.0f, false, 0.5f}
};

int goalsCollected = 0;

// Keyboard input flags
bool keyStates[256] = { false }; // Initialize all keys to false
bool camKeyStates[256] = { false }; // Camera movement keys


// --- Utility Drawing Functions ---

void drawCylinder(float radius, float height, int slices, int stacks) {
    GLUquadric* quadric = gluNewQuadric();
    gluQuadricDrawStyle(quadric, GLU_FILL);
    gluCylinder(quadric, radius, radius, height, slices, stacks);
    gluDeleteQuadric(quadric);
}

void drawSphere(float radius, int slices, int stacks) {
    glutSolidSphere(radius, slices, stacks);
}

void drawCone(float base, float height, int slices, int stacks) {
    glutSolidCone(base, height, slices, stacks);
}

void drawCube(float size) {
    glutSolidCube(size);
}

// --- Sound Functions ---

// Play background music (looping)
void playBackgroundMusic() {
    if (!backgroundMusicPlaying) {
        // Close any existing instance first
        mciSendStringA("close bgmusic", NULL, 0, NULL);

        // Get current directory for absolute path
        char currentDir[1024];
        _getcwd(currentDir, sizeof(currentDir));

        // Build the most likely path (relative to executable)
        std::string filePath = "sounds\\background.wav";

        // Try to open the file
        std::string openCmd = "open \"" + filePath + "\" type waveaudio alias bgmusic";
        MCIERROR result = mciSendStringA(openCmd.c_str(), NULL, 0, NULL);

        // If that fails, try absolute path
        if (result != 0) {
            filePath = std::string(currentDir) + "\\sounds\\background.wav";
            openCmd = "open \"" + filePath + "\" type waveaudio alias bgmusic";
            result = mciSendStringA(openCmd.c_str(), NULL, 0, NULL);
        }

        // If still fails, try without type specification
        if (result != 0) {
            filePath = "sounds\\background.wav";
            openCmd = "open \"" + filePath + "\" alias bgmusic";
            result = mciSendStringA(openCmd.c_str(), NULL, 0, NULL);
        }

        // If still fails, try absolute without type
        if (result != 0) {
            filePath = std::string(currentDir) + "\\sounds\\background.wav";
            openCmd = "open \"" + filePath + "\" alias bgmusic";
            result = mciSendStringA(openCmd.c_str(), NULL, 0, NULL);
        }

        if (result == 0) {
            // Successfully opened, play normally (checkBackgroundMusic will handle looping)
            result = mciSendStringA("play bgmusic", NULL, 0, NULL);
            backgroundMusicPlaying = true;
        }
        else {
            // File not found or can't open
            backgroundMusicPlaying = false;
        }
    }
}

// Stop background music
void stopBackgroundMusic() {
    if (backgroundMusicPlaying) {
        mciSendStringA("stop bgmusic", NULL, 0, NULL);
        mciSendStringA("close bgmusic", NULL, 0, NULL);
        backgroundMusicPlaying = false;
    }
}

// Check if background music is still playing and restart if needed
void checkBackgroundMusic() {
    if (backgroundMusicPlaying && gameState == RUNNING) {
        char statusBuffer[256];
        statusBuffer[0] = '\0';

        // Check the mode (playing/stopped)
        MCIERROR result = mciSendStringA("status bgmusic mode", statusBuffer, 256, NULL);

        if (result == 0 && statusBuffer[0] != '\0') {
            std::string status(statusBuffer);
            // Convert to lowercase for case-insensitive comparison
            for (char& c : status) {
                c = tolower(c);
            }

            // If not playing (stopped, paused, etc.), restart it
            if (status.find("playing") == std::string::npos) {
                // Music stopped, restart from beginning
                mciSendStringA("seek bgmusic to start", NULL, 0, NULL);
                mciSendStringA("play bgmusic", NULL, 0, NULL);
            }
        }
        else {
            // Status check failed - music might have closed, reopen it
            backgroundMusicPlaying = false;
            playBackgroundMusic();
        }
    }
}

// Play sound effect for collecting a goal
void playGoalCollectSound() {
    // Play goal collection sound effect
    // Replace "sounds/goal_collect.wav" with your actual goal collection sound file path
    PlaySoundA("sounds/goal_collect.wav", NULL, SND_FILENAME | SND_ASYNC);
}

// Play win sound
void playWinSound() {
    if (!winSoundPlayed) {
        stopBackgroundMusic(); // Stop background music when game ends
        // Play win sound
        // Replace "sounds/win.wav" with your actual win sound file path
        PlaySoundA("sounds/win.wav", NULL, SND_FILENAME | SND_ASYNC);
        winSoundPlayed = true;
    }
}

// Play lose sound
void playLoseSound() {
    if (!loseSoundPlayed) {
        stopBackgroundMusic(); // Stop background music when game ends
        // Play lose sound
        // Replace "sounds/lose.wav" with your actual lose sound file path
        PlaySoundA("sounds/lose.wav", NULL, SND_FILENAME | SND_ASYNC);
        loseSoundPlayed = true;
    }
}

// --- Diver Model Function ---
// Primitives used (six different primitive types, satisfying the requirement):
// 1) Cubes       -> torso sections, limbs, fins, armor plates
// 2) Spheres     -> helmet base, joints, visor highlight
// 3) Cylinders   -> air tank, helmet rim, gauges
// 4) Torus       -> tank straps, helmet rings
// 5) Cones       -> boot thrusters/exhaust nozzles
// 6) Octahedron  -> chest sensor/emblem detail
void drawPlayer() {
    // Player: Complex realistic diver model with 10+ primitives
    glPushMatrix();

    // Apply swimming tilt (X-axis rotation) and direction (Y-axis rotation)
    glRotatef(playerYaw, 0.0f, 1.0f, 0.0f);
    glRotatef(playerPitch, 1.0f, 0.0f, 0.0f);

    // Main Suit Color: Dark Grey/Black with slight blue tint for underwater
    glColor3f(0.15f, 0.2f, 0.25f);

    // 1. Torso (Main body) - More detailed
    glPushMatrix();
    glScalef(0.75f, 1.3f, 0.55f);
    drawCube(1.0f);
    glPopMatrix();

    // 2. Chest plate detail
    glPushMatrix();
    glTranslatef(0.0f, 0.3f, 0.35f);
    glScalef(0.6f, 0.5f, 0.1f);
    glColor3f(0.25f, 0.3f, 0.35f);
    drawCube(1.0f);
    glPopMatrix();

    // Chest sensor (octahedron primitive)
    glPushMatrix();
    glTranslatef(0.0f, 0.2f, 0.42f);
    glScalef(0.15f, 0.15f, 0.15f);
    glColor3f(0.0f, 0.75f, 0.95f);
    glutSolidOctahedron();
    glPopMatrix();

    // 3. Back plate detail
    glPushMatrix();
    glTranslatef(0.0f, 0.2f, -0.35f);
    glScalef(0.65f, 0.6f, 0.12f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawCube(1.0f);
    glPopMatrix();

    // 4. Shoulder pads (left and right)
    glPushMatrix();
    glTranslatef(0.4f, 0.5f, 0.0f);
    glScalef(0.25f, 0.2f, 0.3f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(-0.4f, 0.5f, 0.0f);
    glScalef(0.25f, 0.2f, 0.3f);
    drawCube(1.0f);
    glPopMatrix();

    // 5. Head (Helmet) - Enhanced with better glass effect
    glPushMatrix();
    glTranslatef(0.0f, 0.85f, 0.0f);

    // 6. Helmet Base (neck/collar) - More detailed
    glColor3f(0.25f, 0.3f, 0.35f);
    drawSphere(0.48f, 20, 20);

    // 7. Helmet rim
    glPushMatrix();
    glTranslatef(0.0f, -0.1f, 0.0f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawCylinder(0.48f, 0.15f, 20, 1);
    glPopMatrix();

    // 8. Helmet top vent
    glPushMatrix();
    glTranslatef(0.0f, 0.3f, 0.0f);
    glScalef(0.15f, 0.1f, 0.15f);
    glColor3f(0.15f, 0.2f, 0.25f);
    drawCube(1.0f);
    glPopMatrix();

    // 9. Helmet Visor/Glass (More realistic translucent)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.1f, 0.6f, 0.7f, 0.4f); // More realistic underwater visor
    drawSphere(0.42f, 20, 20);
    glDisable(GL_BLEND);

    // 10. Visor reflection highlight
    glPushMatrix();
    glTranslatef(0.15f, 0.1f, 0.3f);
    glColor4f(0.3f, 0.5f, 0.6f, 0.3f);
    drawSphere(0.15f, 12, 12);
    glPopMatrix();

    // 11. Helmet side lights (left and right)
    glPushMatrix();
    glTranslatef(0.35f, 0.0f, 0.2f);
    glScalef(0.08f, 0.08f, 0.08f);
    glColor3f(0.8f, 0.8f, 0.2f);
    drawSphere(1.0f, 8, 8);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(-0.35f, 0.0f, 0.2f);
    glScalef(0.08f, 0.08f, 0.08f);
    glColor3f(0.8f, 0.8f, 0.2f);
    drawSphere(1.0f, 8, 8);
    glPopMatrix();

    // Helmet front eyes (two small sensors)
    glPushMatrix();
    glTranslatef(0.18f, 0.05f, 0.35f);
    glScalef(0.05f, 0.05f, 0.05f);
    glColor3f(0.1f, 0.9f, 0.95f);
    drawSphere(1.0f, 8, 8);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(-0.18f, 0.05f, 0.35f);
    glScalef(0.05f, 0.05f, 0.05f);
    glColor3f(0.1f, 0.9f, 0.95f);
    drawSphere(1.0f, 8, 8);
    glPopMatrix();
    glPopMatrix();

    // 12. Air Tank (Enhanced cylinder with details)
    glPushMatrix();
    glTranslatef(0.0f, 0.35f, -0.45f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.65f, 0.7f, 0.75f); // Metallic silver
    drawCylinder(0.26f, 1.1f, 20, 1);

    // 13. Tank top cap
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 1.1f);
    glColor3f(0.5f, 0.55f, 0.6f);
    drawCylinder(0.28f, 0.1f, 20, 1);
    glPopMatrix();

    // 14. Tank bottom cap
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 0.0f);
    glColor3f(0.5f, 0.55f, 0.6f);
    drawCylinder(0.28f, 0.1f, 20, 1);
    glPopMatrix();

    // 15. Tank valve
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 1.15f);
    glColor3f(0.3f, 0.3f, 0.3f);
    drawSphere(0.08f, 12, 12);
    glPopMatrix();

    // 16. Tank pressure gauge
    glPushMatrix();
    glTranslatef(0.15f, 0.0f, 0.5f);
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glColor3f(0.4f, 0.4f, 0.5f);
    drawCylinder(0.06f, 0.12f, 12, 1);
    glPopMatrix();

    // 17. Tank mounting straps (2 straps)
    for (int i = 0; i < 2; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, 0.0f, 0.3f + i * 0.5f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glColor3f(0.2f, 0.2f, 0.25f);
        glutSolidTorus(0.02f, 0.28f, 8, 16);
        glPopMatrix();
    }
    glPopMatrix();

    // 18. Arm - Right (More detailed)
    glColor3f(0.15f, 0.2f, 0.25f);
    glPushMatrix();
    glTranslatef(0.48f, 0.35f, 0.0f);
    glRotatef(-25.0f, 0.0f, 0.0f, 1.0f);
    glRotatef(10.0f, 1.0f, 0.0f, 0.0f);
    glScalef(0.22f, 0.95f, 0.22f);
    drawCube(1.0f);
    // 19. Shoulder joint
    glTranslatef(0.0f, -0.5f, 0.0f);
    glScalef(1.0f / 0.22f, 1.0f / 0.95f, 1.0f / 0.22f);
    glScalef(0.28f, 0.28f, 0.28f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 10, 10);
    // 20. Elbow joint
    glScalef(1.0f / 0.28f, 1.0f / 0.28f, 1.0f / 0.28f);
    glTranslatef(0.0f, 0.9f, 0.0f);
    glScalef(0.3f, 0.3f, 0.3f);
    drawSphere(0.5f, 10, 10);
    // 21. Forearm
    glScalef(1.0f / 0.3f, 1.0f / 0.3f, 1.0f / 0.3f);
    glColor3f(0.15f, 0.2f, 0.25f);
    glTranslatef(0.0f, 0.35f, 0.0f);
    glScalef(0.2f, 0.5f, 0.2f);
    drawCube(1.0f);
    // 22. Wrist joint
    glTranslatef(0.0f, 0.5f, 0.0f);
    glScalef(1.0f / 0.2f, 1.0f / 0.5f, 1.0f / 0.2f);
    glScalef(0.2f, 0.2f, 0.2f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 8, 8);
    // 23. Hand/Glove
    glScalef(1.0f / 0.2f, 1.0f / 0.2f, 1.0f / 0.2f);
    glTranslatef(0.0f, 0.15f, 0.0f);
    glScalef(0.35f, 0.35f, 0.35f);
    glColor3f(0.5f, 0.15f, 0.15f); // Brighter red gloves
    drawSphere(0.5f, 12, 12);
    glPopMatrix();

    // 24. Arm - Left (mirror of right with same detail)
    glColor3f(0.15f, 0.2f, 0.25f);
    glPushMatrix();
    glTranslatef(-0.48f, 0.35f, 0.0f);
    glRotatef(25.0f, 0.0f, 0.0f, 1.0f);
    glRotatef(-10.0f, 1.0f, 0.0f, 0.0f);
    glScalef(0.22f, 0.95f, 0.22f);
    drawCube(1.0f);
    // 25. Shoulder joint
    glTranslatef(0.0f, -0.5f, 0.0f);
    glScalef(1.0f / 0.22f, 1.0f / 0.95f, 1.0f / 0.22f);
    glScalef(0.28f, 0.28f, 0.28f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 10, 10);
    // 26. Elbow joint
    glScalef(1.0f / 0.28f, 1.0f / 0.28f, 1.0f / 0.28f);
    glTranslatef(0.0f, 0.9f, 0.0f);
    glScalef(0.3f, 0.3f, 0.3f);
    drawSphere(0.5f, 10, 10);
    // 27. Forearm
    glScalef(1.0f / 0.3f, 1.0f / 0.3f, 1.0f / 0.3f);
    glColor3f(0.15f, 0.2f, 0.25f);
    glTranslatef(0.0f, 0.35f, 0.0f);
    glScalef(0.2f, 0.5f, 0.2f);
    drawCube(1.0f);
    // 28. Wrist joint
    glTranslatef(0.0f, 0.5f, 0.0f);
    glScalef(1.0f / 0.2f, 1.0f / 0.5f, 1.0f / 0.2f);
    glScalef(0.2f, 0.2f, 0.2f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 8, 8);
    // 29. Hand/Glove
    glScalef(1.0f / 0.2f, 1.0f / 0.2f, 1.0f / 0.2f);
    glTranslatef(0.0f, 0.15f, 0.0f);
    glScalef(0.35f, 0.35f, 0.35f);
    glColor3f(0.5f, 0.15f, 0.15f);
    drawSphere(0.5f, 12, 12);
    glPopMatrix();

    // 30. Leg - Right (More detailed)
    glColor3f(0.15f, 0.2f, 0.25f);
    glPushMatrix();
    glTranslatef(0.22f, -0.75f, 0.0f);
    glScalef(0.28f, 0.95f, 0.28f);
    drawCube(1.0f);
    // 31. Hip joint
    glTranslatef(0.0f, 0.5f, 0.0f);
    glScalef(1.0f / 0.28f, 1.0f / 0.95f, 1.0f / 0.28f);
    glScalef(0.3f, 0.3f, 0.3f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 10, 10);
    // 32. Knee joint
    glScalef(1.0f / 0.3f, 1.0f / 0.3f, 1.0f / 0.3f);
    glTranslatef(0.0f, -0.9f, 0.0f);
    glScalef(0.25f, 0.25f, 0.25f);
    drawSphere(0.5f, 10, 10);
    // 33. Lower leg
    glScalef(1.0f / 0.25f, 1.0f / 0.25f, 1.0f / 0.25f);
    glColor3f(0.15f, 0.2f, 0.25f);
    glTranslatef(0.0f, -0.35f, 0.0f);
    glScalef(0.25f, 0.6f, 0.25f);
    drawCube(1.0f);
    // 34. Ankle joint
    glTranslatef(0.0f, -0.6f, 0.0f);
    glScalef(1.0f / 0.25f, 1.0f / 0.6f, 1.0f / 0.25f);
    glScalef(0.2f, 0.2f, 0.2f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 8, 8);
    // 35. Foot/Boot
    glScalef(1.0f / 0.2f, 1.0f / 0.2f, 1.0f / 0.2f);
    glTranslatef(0.0f, -0.1f, 0.0f);
    glScalef(0.45f, 0.18f, 0.75f);
    glColor3f(0.08f, 0.08f, 0.08f); // Black boots
    drawCube(1.0f);
    // 36. Fins (left and right fin blades)
    glScalef(1.0f / 0.45f, 1.0f / 0.18f, 1.0f / 0.75f);
    glTranslatef(0.0f, 0.0f, 0.4f);
    glScalef(0.6f, 0.1f, 0.4f);
    glColor3f(0.2f, 0.2f, 0.3f);
    drawCube(1.0f);
    glPopMatrix();

    // Boot thruster cone (right foot)
    glPushMatrix();
    glTranslatef(0.22f, -1.25f, -0.25f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.12f, 0.12f, 0.14f);
    drawCone(0.12f, 0.35f, 16, 1);
    glPopMatrix();

    // 37. Leg - Left (mirror of right with same detail)
    glColor3f(0.15f, 0.2f, 0.25f);
    glPushMatrix();
    glTranslatef(-0.22f, -0.75f, 0.0f);
    glScalef(0.28f, 0.95f, 0.28f);
    drawCube(1.0f);
    // 38. Hip joint
    glTranslatef(0.0f, 0.5f, 0.0f);
    glScalef(1.0f / 0.28f, 1.0f / 0.95f, 1.0f / 0.28f);
    glScalef(0.3f, 0.3f, 0.3f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 10, 10);
    // 39. Knee joint
    glScalef(1.0f / 0.3f, 1.0f / 0.3f, 1.0f / 0.3f);
    glTranslatef(0.0f, -0.9f, 0.0f);
    glScalef(0.25f, 0.25f, 0.25f);
    drawSphere(0.5f, 10, 10);
    // 40. Lower leg
    glScalef(1.0f / 0.25f, 1.0f / 0.25f, 1.0f / 0.25f);
    glColor3f(0.15f, 0.2f, 0.25f);
    glTranslatef(0.0f, -0.35f, 0.0f);
    glScalef(0.25f, 0.6f, 0.25f);
    drawCube(1.0f);
    // 41. Ankle joint
    glTranslatef(0.0f, -0.6f, 0.0f);
    glScalef(1.0f / 0.25f, 1.0f / 0.6f, 1.0f / 0.25f);
    glScalef(0.2f, 0.2f, 0.2f);
    glColor3f(0.2f, 0.25f, 0.3f);
    drawSphere(0.5f, 8, 8);
    // 42. Foot/Boot
    glScalef(1.0f / 0.2f, 1.0f / 0.2f, 1.0f / 0.2f);
    glTranslatef(0.0f, -0.1f, 0.0f);
    glScalef(0.45f, 0.18f, 0.75f);
    glColor3f(0.08f, 0.08f, 0.08f);
    drawCube(1.0f);
    // 43. Fins
    glScalef(1.0f / 0.45f, 1.0f / 0.18f, 1.0f / 0.75f);
    glTranslatef(0.0f, 0.0f, 0.4f);
    glScalef(0.6f, 0.1f, 0.4f);
    glColor3f(0.2f, 0.2f, 0.3f);
    drawCube(1.0f);
    glPopMatrix();

    // Boot thruster cone (left foot)
    glPushMatrix();
    glTranslatef(-0.22f, -1.25f, -0.25f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.12f, 0.12f, 0.14f);
    drawCone(0.12f, 0.35f, 16, 1);
    glPopMatrix();

    glPopMatrix();
}

// Primitives: quads
void drawSeabed() {
    // Ground Plate -> Seabed floor with texture-like detail and caustics
    glPushMatrix();

    // Base seabed color (sandy brown with underwater tint)
    glColor3f(0.5f, 0.4f, 0.25f);

    // Draw seabed with multiple quads for caustic effect
    int gridSize = 20;
    float cellSize = (2.0f * SCENE_SIZE) / gridSize;

    for (int i = 0; i < gridSize; ++i) {
        for (int j = 0; j < gridSize; ++j) {
            float x1 = -SCENE_SIZE + i * cellSize;
            float x2 = x1 + cellSize;
            float z1 = -SCENE_SIZE + j * cellSize;
            float z2 = z1 + cellSize;

            // Caustic light pattern (simulated with varying brightness)
            float time = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
            float caustic = 0.7f + 0.3f * sin((x1 + z1) * 0.5f + time * 2.0f) *
                cos((x1 - z1) * 0.3f + time * 1.5f);

            glColor3f(0.5f * caustic, 0.4f * caustic, 0.25f * caustic);

            glBegin(GL_QUADS);
            glNormal3f(0.0f, 1.0f, 0.0f);
            glVertex3f(x1, GROUND_HEIGHT, z1);
            glVertex3f(x2, GROUND_HEIGHT, z1);
            glVertex3f(x2, GROUND_HEIGHT, z2);
            glVertex3f(x1, GROUND_HEIGHT, z2);
            glEnd();
        }
    }

    // Add some seabed detail (rocks/debris)
    srand(12345); // Fixed seed for consistent placement
    for (int i = 0; i < 15; ++i) {
        float rx = (rand() % 2000 - 1000) / 100.0f;
        float rz = (rand() % 2000 - 1000) / 100.0f;
        if (fabs(rx) < SCENE_SIZE - 1.0f && fabs(rz) < SCENE_SIZE - 1.0f) {
            glPushMatrix();
            glTranslatef(rx, GROUND_HEIGHT + 0.1f, rz);
            glColor3f(0.3f, 0.3f, 0.3f);
            glScalef(0.2f, 0.1f, 0.2f);
            drawSphere(1.0f, 8, 8);
            glPopMatrix();
        }
    }

    glPopMatrix();
}

void setupFloodlight(GLenum light, float x, float y, float z) {
    // Point light to simulate a floodlight with underwater attenuation
    GLfloat light_position[] = { x, y, z, 1.0f };
    // Underwater light has more blue/green tint and less red
    GLfloat light_diffuse[] = { 0.6f, 0.7f, 0.9f, 1.0f };
    GLfloat light_specular[] = { 0.8f, 0.9f, 1.0f, 1.0f };

    // Attenuation for realistic underwater light falloff
    GLfloat light_attenuation_constant = 1.0f;
    GLfloat light_attenuation_linear = 0.05f;
    GLfloat light_attenuation_quadratic = 0.02f;

    glEnable(light);
    glLightfv(light, GL_POSITION, light_position);
    glLightfv(light, GL_DIFFUSE, light_diffuse);
    glLightfv(light, GL_SPECULAR, light_specular);
    glLightf(light, GL_CONSTANT_ATTENUATION, light_attenuation_constant);
    glLightf(light, GL_LINEAR_ATTENUATION, light_attenuation_linear);
    glLightf(light, GL_QUADRATIC_ATTENUATION, light_attenuation_quadratic);
}

// Primitives: cubes (frames/rails) + cylinders (vertical supports) -> >=2 primitives per wall
void drawFloodlightFence() {
    // Wall Segments x4 -> Floodlight Fence with color-changing animation
    float wallHeight = CEILING_HEIGHT - GROUND_HEIGHT;
    float segmentLength = 2 * SCENE_SIZE;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Disable lighting for walls so colors are clearly visible
    glDisable(GL_LIGHTING);

    // Set up Floodlights near the corners
    setupFloodlight(GL_LIGHT1, SCENE_SIZE - 1.0f, wallHeight / 2.0f, SCENE_SIZE - 1.0f);
    setupFloodlight(GL_LIGHT2, -SCENE_SIZE + 1.0f, wallHeight / 2.0f, SCENE_SIZE - 1.0f);
    setupFloodlight(GL_LIGHT3, SCENE_SIZE - 1.0f, wallHeight / 2.0f, -SCENE_SIZE + 1.0f);
    setupFloodlight(GL_LIGHT4, -SCENE_SIZE + 1.0f, wallHeight / 2.0f, -SCENE_SIZE + 1.0f);

    // Calculate color-changing animation based on time (from beginning of render)
    float time = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

    // Draw 4 Walls with color-changing animation
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        // Calculate position and rotation
        if (i == 0) glTranslatef(SCENE_SIZE, (CEILING_HEIGHT + GROUND_HEIGHT) / 2.0f, 0.0f); // East
        if (i == 1) glTranslatef(-SCENE_SIZE, (CEILING_HEIGHT + GROUND_HEIGHT) / 2.0f, 0.0f); // West
        if (i == 2) { glTranslatef(0.0f, (CEILING_HEIGHT + GROUND_HEIGHT) / 2.0f, SCENE_SIZE); glRotatef(90.0f, 0.0f, 1.0f, 0.0f); } // North
        if (i == 3) { glTranslatef(0.0f, (CEILING_HEIGHT + GROUND_HEIGHT) / 2.0f, -SCENE_SIZE); glRotatef(90.0f, 0.0f, 1.0f, 0.0f); } // South

        // Color-changing animation - different phase for each wall (continuous from beginning)
        float phase = (i * 0.5f) + time * 0.5f; // Different speed/phase per wall (increased speed for visibility)
        float r = 0.2f + 0.5f * sin(phase);
        float g = 0.2f + 0.5f * sin(phase + 2.0f * M_PI / 3.0f);
        float b = 0.3f + 0.5f * sin(phase + 4.0f * M_PI / 3.0f);

        // Clamp colors to valid range [0, 1]
        if (r < 0.0f) r = 0.0f; if (r > 1.0f) r = 1.0f;
        if (g < 0.0f) g = 0.0f; if (g > 1.0f) g = 1.0f;
        if (b < 0.0f) b = 0.0f; if (b > 1.0f) b = 1.0f;

        // 1. Metal Fence Structure (with color animation)
        glColor4f(r, g, b, 0.8f); // Animated color
        glScalef(0.1f, wallHeight, segmentLength);
        // Use solid cube instead of wireframe to show colors better
        drawCube(1.0f);
        glScalef(1.0f / 0.1f, 1.0f / wallHeight, 1.0f / segmentLength); // Reset scale

        // 2. Top/Bottom Railings (with color animation)
        glColor3f(r * 0.8f, g * 0.8f, b * 0.8f); // Slightly darker
        glPushMatrix();
        glScalef(0.1f, 0.05f, segmentLength);
        glTranslatef(0.0f, -wallHeight / 2.0f, 0.0f);
        drawCube(1.0f);
        glTranslatef(0.0f, wallHeight, 0.0f);
        drawCube(1.0f);
        glPopMatrix();

        // Vertical support cylinders
        glColor4f(r * 0.6f, g * 0.6f, b * 0.6f, 0.9f);
        float supportOffset = segmentLength * 0.45f;
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef(s * supportOffset, -wallHeight / 2.0f, 0.0f);
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            drawCylinder(0.08f, wallHeight, 12, 1);
            glPopMatrix();
        }

        glPopMatrix();
    }

    // Re-enable lighting after drawing walls
    glEnable(GL_LIGHTING);
    glDisable(GL_BLEND);
}

// Primitives: cylinders, spheres, torus, cubes
void drawOxygenCell(const Goal& g) {
    // Goal -> Enhanced Oxygen Cell with better materials and glow
    if (g.collected) return;

    glPushMatrix();
    glTranslatef(g.x, g.y, g.z);
    glRotatef(goalRotation, 0.0f, 1.0f, 0.0f);

    // 1. Tank Body (Enhanced cylinder with metallic finish)
    glColor3f(0.1f, 0.7f, 0.8f); // Cyan with slight green
    glPushMatrix();
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    drawCylinder(g.radius, 2.2f * g.radius, 24, 1);
    glPopMatrix();

    // Tank top and bottom caps
    glPushMatrix();
    glTranslatef(0.0f, g.radius * 1.1f, 0.0f);
    glColor3f(0.15f, 0.75f, 0.85f);
    drawSphere(g.radius * 0.9f, 20, 20);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.0f, -g.radius * 1.1f, 0.0f);
    glColor3f(0.15f, 0.75f, 0.85f);
    drawSphere(g.radius * 0.9f, 20, 20);
    glPopMatrix();

    // 4-6. Tank Reinforcement Bands (3 rings)
    for (int i = 0; i < 3; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, -g.radius * 0.6f + i * g.radius * 0.6f, 0.0f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glColor3f(0.2f, 0.8f, 0.9f);
        glutSolidTorus(0.05f, g.radius * 1.05f, 8, 16);
        glPopMatrix();
    }

    // 7. Top Valve Assembly
    glPushMatrix();
    glTranslatef(0.0f, g.radius * 1.3f, 0.0f);
    glColor3f(0.3f, 0.3f, 0.35f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    drawCylinder(0.08f * g.radius, 0.15f * g.radius, 12, 1);
    glPopMatrix();

    // 8. Valve Handle
    glPushMatrix();
    glTranslatef(0.0f, g.radius * 1.4f, 0.0f);
    glColor3f(0.4f, 0.4f, 0.45f);
    glRotatef(goalRotation * 2.0f, 0.0f, 1.0f, 0.0f);
    glScalef(0.12f * g.radius, 0.12f * g.radius, 0.12f * g.radius);
    drawCube(1.0f);
    glPopMatrix();

    // 9. Pressure Gauge
    glPushMatrix();
    glTranslatef(g.radius * 0.7f, g.radius * 0.5f, 0.0f);
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glColor3f(0.2f, 0.2f, 0.25f);
    drawCylinder(0.1f * g.radius, 0.08f * g.radius, 12, 1);
    glPopMatrix();

    // 10. Gauge Face
    glPushMatrix();
    glTranslatef(g.radius * 0.7f, g.radius * 0.5f, 0.0f);
    glColor3f(0.1f, 0.1f, 0.15f);
    drawSphere(0.12f * g.radius, 12, 12);
    glPopMatrix();

    // 11. Base Mounting Ring
    glPushMatrix();
    glTranslatef(0.0f, -g.radius * 1.2f, 0.0f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.25f, 0.25f, 0.3f);
    glutSolidTorus(0.08f * g.radius, g.radius * 1.2f, 12, 24);
    glPopMatrix();

    // 12. Enhanced Blinking Light Indicator with glow effect
    float blink = 0.4f + 0.6f * sin(glutGet(GLUT_ELAPSED_TIME) / 100.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);

    // 13. Outer glow
    glColor4f(1.0f * blink, 0.2f * blink, 0.0f, 0.3f);
    glPushMatrix();
    glTranslatef(0.0f, g.radius * 2.6f, 0.0f);
    drawSphere(g.radius * 0.4f, 12, 12);
    glPopMatrix();

    // 14. Inner light
    glColor4f(1.0f * blink, 0.0f, 0.0f, 0.8f);
    glPushMatrix();
    glTranslatef(0.0f, g.radius * 2.6f, 0.0f);
    drawSphere(g.radius * 0.25f, 12, 12);
    glPopMatrix();

    // 15. Light Housing
    glDisable(GL_BLEND);
    glPushMatrix();
    glTranslatef(0.0f, g.radius * 2.6f, 0.0f);
    glColor3f(0.2f, 0.2f, 0.25f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    drawCylinder(0.3f * g.radius, 0.1f * g.radius, 12, 1);
    glPopMatrix();

    glPopMatrix();
}

// Primitives: cubes, cylinders, spheres, torus, cones
void drawServiceCrane(float x, float y, float z) {
    // Complex Service Crane with 10+ primitives for bonus points
    glPushMatrix();
    glTranslatef(x, GROUND_HEIGHT, z);

    if (objectAnimationToggles[0]) {
        glRotatef(glutGet(GLUT_ELAPSED_TIME) / 50.0f, 0.0f, 1.0f, 0.0f);
    }

    // 1. Main Base Platform (Heavy Metal)
    glColor3f(0.15f, 0.18f, 0.2f);
    glScalef(2.2f, 0.6f, 2.2f);
    drawCube(1.0f);
    glScalef(1.0f / 2.2f, 1.0f / 0.6f, 1.0f / 2.2f);

    // 2-5. Base Corner Supports (4 supports)
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        float angle = i * 90.0f;
        glRotatef(angle, 0.0f, 1.0f, 0.0f);
        glTranslatef(0.9f, 0.5f, 0.9f);
        glScalef(0.15f, 0.5f, 0.15f);
        glColor3f(0.2f, 0.22f, 0.25f);
        drawCube(1.0f);
        glPopMatrix();
    }

    // 6. Base Center Reinforcement
    glPushMatrix();
    glTranslatef(0.0f, 0.4f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.18f, 0.2f, 0.22f);
    drawCylinder(0.4f, 0.3f, 16, 1);
    glPopMatrix();

    // 7. Vertical Column Main Section
    glPushMatrix();
    glTranslatef(0.0f, 3.2f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.35f, 0.4f, 0.45f);
    drawCylinder(0.32f, 6.4f, 16, 10);
    glPopMatrix();

    // 8-9. Column Reinforcement Joints (2 joints)
    for (int i = 0; i < 2; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, 2.0f + i * 4.0f, 0.0f);
        glColor3f(0.25f, 0.3f, 0.35f);
        glutSolidTorus(0.05f, 0.35f, 8, 16);
        glPopMatrix();
    }

    // 10. Column Top Cap
    glPushMatrix();
    glTranslatef(0.0f, 6.4f, 0.0f);
    glColor3f(0.3f, 0.35f, 0.4f);
    drawSphere(0.38f, 16, 16);
    glPopMatrix();

    // 11. Rotating Base (at column top)
    glPushMatrix();
    glTranslatef(0.0f, 6.4f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.4f, 0.45f, 0.5f);
    drawCylinder(0.45f, 0.2f, 16, 1);
    glPopMatrix();

    // 12. Main Arm (Horizontal beam)
    glPushMatrix();
    glTranslatef(0.0f, 6.4f, 0.0f);
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glColor3f(0.4f, 0.45f, 0.5f);
    glScalef(0.35f, 0.35f, 5.2f);
    drawCube(1.0f);
    glPopMatrix();

    // 13-14. Arm Support Cables (2 cables)
    for (int i = 0; i < 2; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, 6.4f, (i == 0 ? -2.5f : 2.5f));
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        glColor3f(0.3f, 0.3f, 0.3f);
        drawCylinder(0.02f, 3.0f, 8, 1);
        glPopMatrix();
    }

    // 15. Arm End Cap
    glPushMatrix();
    glTranslatef(5.2f, 6.4f, 0.0f);
    glColor3f(0.35f, 0.4f, 0.45f);
    drawSphere(0.4f, 12, 12);
    glPopMatrix();

    // 16. Cable Winch Assembly
    glPushMatrix();
    glTranslatef(5.2f, 6.0f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.3f, 0.35f, 0.4f);
    drawCylinder(0.25f, 0.3f, 12, 1);
    glPopMatrix();

    // 17. Winch Drum
    glPushMatrix();
    glTranslatef(5.2f, 5.8f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.25f, 0.3f, 0.35f);
    glutSolidTorus(0.1f, 0.28f, 12, 16);
    glPopMatrix();

    // 18. Main Hook (Large)
    glPushMatrix();
    glTranslatef(5.2f, 5.8f, 0.0f);
    glColor3f(0.7f, 0.1f, 0.1f);
    glutSolidTorus(0.12f, 0.35f, 12, 16);
    glPopMatrix();

    // 19-21. Chain Links (3 links for detail)
    for (int i = 0; i < 3; ++i) {
        glPushMatrix();
        glTranslatef(5.2f, 5.8f - 0.3f - i * 0.25f, 0.0f);
        glColor3f(0.4f, 0.4f, 0.4f);
        glutSolidTorus(0.05f, 0.15f, 8, 12);
        glPopMatrix();
    }

    // 22. Hook Point (Sharp tip)
    glPushMatrix();
    glTranslatef(5.2f, 4.9f, 0.0f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.5f, 0.5f, 0.5f);
    glutSolidCone(0.08f, 0.2f, 8, 1);
    glPopMatrix();

    // 23-24. Control Panel (2 panels on base)
    for (int i = 0; i < 2; ++i) {
        glPushMatrix();
        glTranslatef((i == 0 ? -0.8f : 0.8f), 0.5f, 1.0f);
        glScalef(0.3f, 0.4f, 0.1f);
        glColor3f(0.2f, 0.25f, 0.3f);
        drawCube(1.0f);
        glPopMatrix();
    }

    glPopMatrix();
}

// Primitives: cubes (pillars/panels), cylinders (hydraulic pistons), torus (handles) -> >=3 primitives
void drawAirlockGate(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, GROUND_HEIGHT, z);

    float gateOffset = 0.0f;
    if (objectAnimationToggles[1]) {
        // Gate moves up and down
        gateOffset = 1.0f * (1.0f + sin(glutGet(GLUT_ELAPSED_TIME) / 500.0f)) / 2.0f;
    }

    // Pillars and Beam (Grey)
    glColor3f(0.6f, 0.6f, 0.6f);
    glPushMatrix(); // Left Pillar
    glTranslatef(-2.0f, 3.0f, 0.0f);
    glScalef(0.5f, 6.0f, 0.5f);
    drawCube(1.0f);
    glPopMatrix();

    glPushMatrix(); // Right Pillar
    glTranslatef(2.0f, 3.0f, 0.0f);
    glScalef(0.5f, 6.0f, 0.5f);
    drawCube(1.0f);
    glPopMatrix();

    glPushMatrix(); // Cross Beam
    glTranslatef(0.0f, 6.0f, 0.0f);
    glScalef(5.0f, 0.5f, 0.5f);
    drawCube(1.0f);
    glPopMatrix();

    // Hydraulic pistons (cylinders on both sides)
    glColor3f(0.75f, 0.75f, 0.8f);
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        glTranslatef(side * 1.8f, 2.0f, 0.6f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        drawCylinder(0.15f, 3.0f, 16, 1);
        glPopMatrix();
    }

    // Moving Gate Panel (Dark Blue)
    glColor3f(0.1f, 0.1f, 0.5f);
    glPushMatrix();
    glTranslatef(0.0f, 3.0f + gateOffset * 1.5f, 0.0f);
    glScalef(4.0f, 3.0f, 0.2f);
    drawCube(1.0f);
    glPopMatrix();

    // Gate handles (torus) for interaction
    glColor3f(0.9f, 0.85f, 0.3f);
    for (int handle = -1; handle <= 1; handle += 2) {
        glPushMatrix();
        glTranslatef(handle * 0.8f, 3.0f + gateOffset * 1.5f, 0.25f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glutSolidTorus(0.05f, 0.2f, 10, 18);
        glPopMatrix();
    }

    glPopMatrix();
}

// Primitives: cubes, cylinders, spheres
void drawSupplyCrates(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, GROUND_HEIGHT, z);

    float pulse = 0.4f + 0.6f * sin(glutGet(GLUT_ELAPSED_TIME) / 300.0f);

    // Bottom Crate (Orange with wood-like detail)
    glColor3f(0.7f, 0.35f, 0.15f);
    glPushMatrix();
    glTranslatef(0.0f, 1.0f, 0.0f);
    glScalef(2.1f, 2.1f, 2.1f);
    drawCube(1.0f);
    // Crate bands
    glScalef(1.0f / 2.1f, 1.0f / 2.1f, 1.0f / 2.1f);
    for (int i = 0; i < 2; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, -0.9f + i * 1.8f, 1.05f);
        glScalef(2.0f, 0.1f, 0.1f);
        glColor3f(0.3f, 0.2f, 0.1f);
        drawCube(1.0f);
        glPopMatrix();
    }
    glPopMatrix();

    // Middle Crate (Grey metal with rust)
    glColor3f(0.35f, 0.38f, 0.4f);
    glPushMatrix();
    glTranslatef(0.5f, 3.1f, 0.0f);
    glScalef(1.6f, 1.6f, 1.6f);
    drawCube(1.0f);
    // Rust spots
    glScalef(1.0f / 1.6f, 1.0f / 1.6f, 1.0f / 1.6f);
    for (int i = 0; i < 3; ++i) {
        glPushMatrix();
        glTranslatef((i - 1) * 0.4f, 0.0f, 0.85f);
        glScalef(0.15f, 0.15f, 0.05f);
        glColor3f(0.5f, 0.25f, 0.1f);
        drawSphere(1.0f, 6, 6);
        glPopMatrix();
    }
    glPopMatrix();

    // Top Crate (Green with warning stripes)
    glColor3f(0.15f, 0.45f, 0.2f);
    glPushMatrix();
    glTranslatef(0.2f, 4.1f, 0.0f);
    glScalef(1.1f, 1.1f, 1.1f);
    drawCube(1.0f);
    // Warning stripes
    glScalef(1.0f / 1.1f, 1.0f / 1.1f, 1.0f / 1.1f);
    for (int i = 0; i < 2; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, -0.4f + i * 0.8f, 0.56f);
        glScalef(1.0f, 0.15f, 0.1f);
        glColor3f(0.9f, 0.7f, 0.0f);
        drawCube(1.0f);
        glPopMatrix();
    }
    glPopMatrix();

    // Structural tie rod (cylinder) that secures the stack
    glColor3f(0.4f, 0.45f, 0.5f);
    glPushMatrix();
    glTranslatef(0.2f, 2.5f, 1.1f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    drawCylinder(0.08f, 3.5f, 12, 1);
    glPopMatrix();

    // Enhanced Tracking Beacon (Yellow Pulse - uses toggle H)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    if (objectAnimationToggles[2]) {
        // Outer glow
        glColor4f(1.0f * pulse, 1.0f * pulse, 0.0f, 0.4f);
        glPushMatrix();
        glTranslatef(0.2f, 4.8f, 0.0f);
        drawSphere(0.3f, 12, 12);
        glPopMatrix();
        // Inner light
        glColor4f(1.0f * pulse, 1.0f * pulse, 0.0f, 0.9f);
    }
    else {
        glColor4f(1.0f, 1.0f, 0.0f, 0.9f); // Solid yellow if not animating
    }
    glPushMatrix();
    glTranslatef(0.2f, 4.8f, 0.0f);
    drawSphere(0.2f, 12, 12);
    glPopMatrix();
    glDisable(GL_BLEND);

    glPopMatrix();
}

// Primitives: cubes, cylinders
void drawSolarPlates(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);

    if (objectAnimationToggles[3]) {
        // Plate tilts back and forth
        glRotatef(12.0f * sin(glutGet(GLUT_ELAPSED_TIME) / 600.0f), 0.0f, 0.0f, 1.0f);
    }

    // Central Mast (Enhanced with base)
    glColor3f(0.25f, 0.28f, 0.3f);
    // Base
    glPushMatrix();
    glTranslatef(0.0f, -2.0f, 0.0f);
    glScalef(0.4f, 0.3f, 0.4f);
    drawCube(1.0f);
    glPopMatrix();
    // Mast
    glPushMatrix();
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    drawCylinder(0.22f, 4.2f, 16, 1);
    glPopMatrix();
    // Mast top joint
    glPushMatrix();
    glTranslatef(0.0f, 2.1f, 0.0f);
    glColor3f(0.2f, 0.25f, 0.3f);
    glutSolidTorus(0.05f, 0.25f, 8, 16);
    glPopMatrix();

    // Left Plate (Enhanced with solar cell grid)
    glColor3f(0.05f, 0.12f, 0.4f);
    glPushMatrix();
    glTranslatef(-2.0f, 0.0f, 0.0f);
    glScalef(4.2f, 0.12f, 2.2f);
    drawCube(1.0f);
    // Solar cell grid pattern
    glScalef(1.0f / 4.2f, 1.0f / 0.12f, 1.0f / 2.2f);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 2; ++j) {
            glPushMatrix();
            glTranslatef(-1.5f + i * 1.5f, 0.0f, -0.8f + j * 1.6f);
            glScalef(1.2f, 0.1f, 1.2f);
            glColor3f(0.08f, 0.15f, 0.45f);
            drawCube(1.0f);
            glPopMatrix();
        }
    }
    // Frame
    glColor3f(0.15f, 0.18f, 0.2f);
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        float angle = i * 90.0f;
        glRotatef(angle, 0.0f, 1.0f, 0.0f);
        glTranslatef(2.0f, 0.0f, 0.0f);
        glScalef(0.15f, 0.12f, 2.2f);
        drawCube(1.0f);
        glPopMatrix();
    }
    glPopMatrix();

    // Right Plate (same enhancements)
    glColor3f(0.05f, 0.12f, 0.4f);
    glPushMatrix();
    glTranslatef(2.0f, 0.0f, 0.0f);
    glScalef(4.2f, 0.12f, 2.2f);
    drawCube(1.0f);
    // Solar cell grid pattern
    glScalef(1.0f / 4.2f, 1.0f / 0.12f, 1.0f / 2.2f);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 2; ++j) {
            glPushMatrix();
            glTranslatef(-1.5f + i * 1.5f, 0.0f, -0.8f + j * 1.6f);
            glScalef(1.2f, 0.1f, 1.2f);
            glColor3f(0.08f, 0.15f, 0.45f);
            drawCube(1.0f);
            glPopMatrix();
        }
    }
    // Frame
    glColor3f(0.15f, 0.18f, 0.2f);
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        float angle = i * 90.0f;
        glRotatef(angle, 0.0f, 1.0f, 0.0f);
        glTranslatef(2.0f, 0.0f, 0.0f);
        glScalef(0.15f, 0.12f, 2.2f);
        drawCube(1.0f);
        glPopMatrix();
    }
    glPopMatrix();

    glPopMatrix();
}

// Primitives: cubes, spheres, cylinders, torus, cones (>=5 primitive types for major object)
void drawRepairDrone(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);

    if (objectAnimationToggles[4]) {
        // Drone hovers up and down with slight rotation
        glTranslatef(0.0f, 0.35f * sin(glutGet(GLUT_ELAPSED_TIME) / 400.0f), 0.0f);
        glRotatef(5.0f * sin(glutGet(GLUT_ELAPSED_TIME) / 500.0f), 0.0f, 1.0f, 0.0f);
    }

    // Body (Enhanced Orange with panels)
    glColor3f(0.85f, 0.35f, 0.05f);
    glScalef(1.1f, 0.45f, 1.1f);
    drawCube(1.0f);
    glScalef(1.0f / 1.1f, 1.0f / 0.45f, 1.0f / 1.1f);

    // Body panels
    glPushMatrix();
    glTranslatef(0.0f, 0.15f, 0.55f);
    glScalef(0.8f, 0.3f, 0.1f);
    glColor3f(0.7f, 0.3f, 0.05f);
    drawCube(1.0f);
    glPopMatrix();

    // Propeller mounts (4 corners)
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        float angle = i * 90.0f;
        glRotatef(angle, 0.0f, 1.0f, 0.0f);
        glTranslatef(0.6f, 0.25f, 0.0f);
        glColor3f(0.5f, 0.5f, 0.55f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        drawCylinder(0.08f, 0.15f, 8, 1);
        // Propeller (spinning if animated)
        if (objectAnimationToggles[4]) {
            glRotatef(glutGet(GLUT_ELAPSED_TIME) / 2.0f, 0.0f, 0.0f, 1.0f);
        }
        glColor3f(0.6f, 0.6f, 0.65f);
        glTranslatef(0.0f, 0.0f, 0.15f);
        glScalef(0.3f, 0.05f, 0.3f);
        drawCube(1.0f);
        // Propeller guard ring (torus)
        glScalef(1.0f / 0.3f, 1.0f / 0.05f, 1.0f / 0.3f);
        glColor3f(0.35f, 0.35f, 0.4f);
        glutSolidTorus(0.02f, 0.28f, 8, 16);
        glPopMatrix();
    }

    // Arms (Enhanced with joints)
    glColor3f(0.55f, 0.55f, 0.6f);
    for (int side = 0; side < 2; ++side) {
        float xPos = (side == 0 ? 0.55f : -0.55f);
        glPushMatrix();
        glTranslatef(xPos, 0.0f, -0.55f);
        // Upper arm
        glScalef(0.12f, 0.12f, 0.55f);
        drawCube(1.0f);
        glScalef(1.0f / 0.12f, 1.0f / 0.12f, 1.0f / 0.55f);
        // Joint
        glTranslatef(0.0f, 0.0f, -0.3f);
        glScalef(0.15f, 0.15f, 0.15f);
        glColor3f(0.4f, 0.4f, 0.45f);
        drawSphere(1.0f, 10, 10);
        glScalef(1.0f / 0.15f, 1.0f / 0.15f, 1.0f / 0.15f);
        // Lower arm
        glColor3f(0.55f, 0.55f, 0.6f);
        glTranslatef(0.0f, 0.0f, -0.25f);
        glScalef(0.1f, 0.1f, 0.3f);
        drawCube(1.0f);
        glPopMatrix();
    }

    // Camera Eye (Enhanced with lens)
    glPushMatrix();
    glTranslatef(0.0f, 0.35f, 0.5f);
    glColor3f(0.05f, 0.05f, 0.05f);
    drawSphere(0.18f, 12, 12);
    // Lens
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 0.1f);
    glColor3f(0.1f, 0.2f, 0.3f);
    drawSphere(0.12f, 10, 10);
    // Lens reflection
    glColor4f(0.8f, 0.8f, 0.9f, 0.5f);
    glEnable(GL_BLEND);
    glTranslatef(0.03f, 0.03f, 0.0f);
    drawSphere(0.05f, 8, 8);
    glDisable(GL_BLEND);
    glPopMatrix();
    glPopMatrix();

    // Tool Attachment (Enhanced)
    glColor3f(0.75f, 0.75f, 0.8f);
    glPushMatrix();
    glTranslatef(0.0f, 0.3f, -0.5f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    drawCone(0.18f, 0.35f, 12, 2);
    // Tool tip
    glTranslatef(0.0f, 0.0f, 0.35f);
    glColor3f(0.9f, 0.9f, 0.95f);
    drawSphere(0.08f, 10, 10);
    glPopMatrix();

    glPopMatrix();
}

// --- Bubble Particle System ---

void initBubbles() {
    if (bubblesInitialized) return;
    srand(time(NULL));
    for (int i = 0; i < MAX_BUBBLES; ++i) {
        bubbles[i].x = (rand() % 2000 - 1000) / 100.0f;
        bubbles[i].y = GROUND_HEIGHT + (rand() % 100) / 10.0f;
        bubbles[i].z = (rand() % 2000 - 1000) / 100.0f;
        bubbles[i].speed = 0.01f + (rand() % 50) / 1000.0f;
        bubbles[i].size = 0.05f + (rand() % 30) / 200.0f;
        bubbles[i].life = 1.0f;
    }
    bubblesInitialized = true;
}

void updateBubbles() {
    for (int i = 0; i < MAX_BUBBLES; ++i) {
        bubbles[i].y += bubbles[i].speed;
        bubbles[i].x += (sin(glutGet(GLUT_ELAPSED_TIME) / 1000.0f + i) * 0.002f);
        bubbles[i].z += (cos(glutGet(GLUT_ELAPSED_TIME) / 1000.0f + i) * 0.002f);

        // Reset bubble if it reaches the surface
        if (bubbles[i].y > CEILING_HEIGHT) {
            bubbles[i].y = GROUND_HEIGHT + (rand() % 50) / 10.0f;
            bubbles[i].x = (rand() % 2000 - 1000) / 100.0f;
            bubbles[i].z = (rand() % 2000 - 1000) / 100.0f;
        }
    }
}

// Primitives: spheres
void drawBubbles() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_LIGHTING);

    for (int i = 0; i < MAX_BUBBLES; ++i) {
        glPushMatrix();
        glTranslatef(bubbles[i].x, bubbles[i].y, bubbles[i].z);

        // Bubble with transparency and slight color variation
        float alpha = 0.3f + 0.2f * sin(glutGet(GLUT_ELAPSED_TIME) / 500.0f + i);
        glColor4f(0.7f, 0.8f, 1.0f, alpha);

        // Draw bubble as a sphere with wireframe for realism
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        drawSphere(bubbles[i].size, 12, 12);

        // Bubble highlight
        glColor4f(1.0f, 1.0f, 1.0f, alpha * 0.5f);
        glPushMatrix();
        glTranslatef(bubbles[i].size * 0.3f, bubbles[i].size * 0.3f, bubbles[i].size * 0.3f);
        drawSphere(bubbles[i].size * 0.3f, 8, 8);
        glPopMatrix();

        glPopMatrix();
    }

    glEnable(GL_LIGHTING);
    glDisable(GL_BLEND);
}

// --- Scene Management ---

void drawScene() {
    glPushMatrix();

    drawSeabed();
    drawFloodlightFence();

    for (int i = 0; i < MAX_GOALS; ++i) {
        drawOxygenCell(goals[i]);
    }

    // Static Objects (Activate animations with keys F, G, H, J, K)
    drawServiceCrane(-8.0f, 0.0f, -8.0f);     // Key F
    drawAirlockGate(8.0f, 0.0f, 8.0f);         // Key G
    drawSupplyCrates(-5.0f, 0.0f, 5.0f);      // Key H (Light pulse)
    drawSolarPlates(4.0f, 6.0f, 4.0f);        // Key J
    drawRepairDrone(-1.0f, 3.0f, -4.0f);      // Key K

    // Draw bubbles
    drawBubbles();

    glPushMatrix();
    glTranslatef(playerX, playerY, playerZ);
    drawPlayer();
    glPopMatrix();

    glPopMatrix();
}

void drawText(float x, float y, const std::string& text, void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (char c : text) {
        glutBitmapCharacter(font, c);
    }
}

// Calculate text width for proper centering
int getTextWidth(const std::string& text, void* font) {
    int width = 0;
    for (char c : text) {
        width += glutBitmapWidth(font, c);
    }
    return width;
}

void drawHUD() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    // Use 2D projection for overlay
    gluOrtho2D(0, windowWidth, 0, windowHeight);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor3f(1.0f, 1.0f, 1.0f); // White text

    int remainingTime = GAME_TIME_SECONDS - (glutGet(GLUT_ELAPSED_TIME) - startTime) / 1000;

    std::string timeText = "Time: " + std::to_string(remainingTime > 0 ? remainingTime : 0) + " s";
    std::string scoreText = "Oxygen Cells: " + std::to_string(goalsCollected) + " / " + std::to_string(MAX_GOALS);
    std::string instructions = "Controls: WASD (Move), QE (Up/Down), 1/2/3/4 (View), I/J/K/L/U/O (Camera Move), F/G/T/X/P (Toggle Objects)";

    drawText(10, windowHeight - 20, timeText + " | " + scoreText);
    drawText(10, 20, instructions, GLUT_BITMAP_HELVETICA_10);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

// Reset game to initial state
void resetGame() {
    gameState = RUNNING;
    startTime = glutGet(GLUT_ELAPSED_TIME);

    // Reset player position
    playerX = 0.0f;
    playerY = 1.0f;
    playerZ = 0.0f;
    playerYaw = 0.0f;
    playerPitch = 0.0f;

    // Reset goals
    goalsCollected = 0;
    goals[0] = { 6.0f, 2.0f, 6.0f, false, 0.5f };
    goals[1] = { -7.0f, 4.0f, 0.0f, false, 0.5f };
    goals[2] = { 0.0f, 6.0f, -7.0f, false, 0.5f };

    // Reset camera
    cameraMode = FREE;
    camX = playerX;
    camY = playerY + 2.0f;
    camZ = playerZ + 5.0f;
    camLookX = playerX;
    camLookY = playerY;
    camLookZ = playerZ;

    // Reset animations
    goalRotation = 0.0f;
    for (int i = 0; i < 5; ++i) {
        objectAnimationToggles[i] = false;
    }

    // Reset sound flags and start background music
    winSoundPlayed = false;
    loseSoundPlayed = false;
    stopBackgroundMusic(); // Stop any existing music
    playBackgroundMusic(); // Start background music when game starts
}

// Enhanced Start Menu screen
void drawStartScreen() {
    // 1. Switch to 2D projection
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0.0, windowWidth, 0.0, windowHeight);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // 2. Disable depth test
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 3. Clear with underwater theme color
    glClearColor(0.02f, 0.08f, 0.18f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // 4. Draw animated gradient background
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float time = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

    // Animated gradient overlay with cyan/blue theme
    glBegin(GL_QUADS);
    // Top gradient
    glColor4f(0.0f, 0.0f, 0.0f, 0.85f);
    glVertex2f(0, windowHeight);
    glVertex2f(windowWidth, windowHeight);
    glColor4f(0.1f, 0.3f, 0.4f, 0.7f);
    glVertex2f(windowWidth, windowHeight * 0.6f);
    glVertex2f(0, windowHeight * 0.6f);
    // Bottom gradient
    glColor4f(0.1f, 0.3f, 0.4f, 0.7f);
    glVertex2f(0, windowHeight * 0.6f);
    glVertex2f(windowWidth, windowHeight * 0.6f);
    glColor4f(0.0f, 0.0f, 0.0f, 0.85f);
    glVertex2f(windowWidth, 0);
    glVertex2f(0, 0);
    glEnd();

    // 5. Draw decorative border/glow effect
    float borderThickness = 8.0f;
    float glowIntensity = 0.4f + 0.3f * sin(time * 2.5f);

    // Outer glow (cyan)
    glColor4f(0.0f, 0.7f, 0.9f, glowIntensity * 0.3f);
    glLineWidth(3.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(borderThickness, borderThickness);
    glVertex2f(windowWidth - borderThickness, borderThickness);
    glVertex2f(windowWidth - borderThickness, windowHeight - borderThickness);
    glVertex2f(borderThickness, windowHeight - borderThickness);
    glEnd();

    // Inner border
    glColor4f(0.0f, 0.7f, 0.9f, glowIntensity * 0.6f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(borderThickness * 2, borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2, borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2, windowHeight - borderThickness * 2);
    glVertex2f(borderThickness * 2, windowHeight - borderThickness * 2);
    glEnd();

    // 6. Draw decorative corner elements
    float cornerSize = 40.0f;
    glColor4f(0.0f, 0.7f, 0.9f, 0.5f);
    glLineWidth(2.0f);
    // All four corners
    for (int corner = 0; corner < 4; ++corner) {
        float x = (corner % 2 == 0) ? borderThickness * 2 : windowWidth - borderThickness * 2;
        float y = (corner < 2) ? borderThickness * 2 : windowHeight - borderThickness * 2;
        float xDir = (corner % 2 == 0) ? 1.0f : -1.0f;
        float yDir = (corner < 2) ? 1.0f : -1.0f;

        glBegin(GL_LINES);
        glVertex2f(x, y + yDir * cornerSize);
        glVertex2f(x, y);
        glVertex2f(x, y);
        glVertex2f(x + xDir * cornerSize, y);
        glEnd();
    }

    // 7. Calculate text positions
    int centerX = windowWidth / 2;
    int centerY = windowHeight / 2;

    // 8. Draw game title with pulsing effect (properly centered)
    std::string titleText = "UNDERWATER RESEARCH EXPLORER";
    // Calculate actual text width for proper centering
    int titleWidth = getTextWidth(titleText, GLUT_BITMAP_TIMES_ROMAN_24);
    float titlePulse = 0.9f + 0.1f * sin(time * 3.0f);

    // Title glow (subtle but visible)
    glColor4f(0.0f, 0.8f, 1.0f, 0.3f * titlePulse);
    drawText(centerX - titleWidth / 2 - 2, centerY + 120 + 2, titleText, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(centerX - titleWidth / 2 + 2, centerY + 120 + 2, titleText, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(centerX - titleWidth / 2 - 2, centerY + 120 - 2, titleText, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(centerX - titleWidth / 2 + 2, centerY + 120 - 2, titleText, GLUT_BITMAP_TIMES_ROMAN_24);

    // Title main (with pulsing effect)
    glColor3f(0.0f, 0.9f * titlePulse, 1.0f * titlePulse);
    drawText(centerX - titleWidth / 2, centerY + 120, titleText, GLUT_BITMAP_TIMES_ROMAN_24);

    // 9. Draw game objective
    std::string objectiveText = "Collect all " + std::to_string(MAX_GOALS) + " oxygen cells before time runs out!";
    int objWidth = objectiveText.length() * 7;
    glColor3f(0.7f, 0.8f, 0.9f);
    drawText(centerX - objWidth / 2, centerY + 60, objectiveText, GLUT_BITMAP_HELVETICA_18);

    // 10. Draw start instruction with subtle pulsing animation (readable but with effect)
    std::string startText = "Press R to Start";
    // Calculate actual text width for proper centering
    int startWidth = getTextWidth(startText, GLUT_BITMAP_TIMES_ROMAN_24);
    float startPulse = 0.8f + 0.2f * sin(time * 3.0f); // Reduced pulse range for better readability

    // Start text glow (subtle but visible)
    glColor4f(0.0f, 1.0f, 0.5f, 0.25f * startPulse); // Reduced alpha but still visible
    drawText(centerX - startWidth / 2 - 2, centerY + 2, startText, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(centerX - startWidth / 2 + 2, centerY + 2, startText, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(centerX - startWidth / 2 - 2, centerY - 2, startText, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(centerX - startWidth / 2 + 2, centerY - 2, startText, GLUT_BITMAP_TIMES_ROMAN_24);

    // Start text main (with pulsing effect but readable)
    glColor3f(0.0f, 1.0f * startPulse, 0.6f * startPulse);
    drawText(centerX - startWidth / 2, centerY, startText, GLUT_BITMAP_TIMES_ROMAN_24);

    // 11. Draw controls info
    std::string controlsText = "Controls: WASD (Move), QE (Up/Down), 1/2/3/4 (Camera Views)";
    int ctrlWidth = controlsText.length() * 6;
    glColor3f(0.6f, 0.7f, 0.8f);
    drawText(centerX - ctrlWidth / 2, centerY - 60, controlsText, GLUT_BITMAP_HELVETICA_12);

    // 12. Draw decorative particles (bubbles effect)
    glPointSize(4.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 30; ++i) {
        float x = fmod(i * 47.0f + time * 15.0f, (float)windowWidth);
        float y = fmod(i * 31.0f + time * 25.0f, (float)windowHeight);
        float alpha = 0.4f + 0.3f * sin(time * 2.0f + i);
        glColor4f(0.0f, 0.7f, 0.9f, alpha);
        glVertex2f(x, y);
    }
    glEnd();

    // 13. Restore settings
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

// Enhanced Game Over screen with aesthetic improvements
void drawEndScreen(const std::string& message, float r, float g, float b) {
    // 1. Switch to 2D projection
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0.0, windowWidth, 0.0, windowHeight);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // 2. Disable depth test
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 3. Clear with underwater theme color
    glClearColor(0.02f, 0.08f, 0.18f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // 4. Draw animated gradient background
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float time = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
    float pulse = 0.5f + 0.3f * sin(time * 2.0f);

    // Animated gradient overlay
    glBegin(GL_QUADS);
    // Top gradient
    glColor4f(0.0f, 0.0f, 0.0f, 0.85f);
    glVertex2f(0, windowHeight);
    glVertex2f(windowWidth, windowHeight);
    glColor4f(r * 0.2f, g * 0.2f, b * 0.2f, 0.7f);
    glVertex2f(windowWidth, windowHeight * 0.6f);
    glVertex2f(0, windowHeight * 0.6f);
    // Bottom gradient
    glColor4f(r * 0.2f, g * 0.2f, b * 0.2f, 0.7f);
    glVertex2f(0, windowHeight * 0.6f);
    glVertex2f(windowWidth, windowHeight * 0.6f);
    glColor4f(0.0f, 0.0f, 0.0f, 0.85f);
    glVertex2f(windowWidth, 0);
    glVertex2f(0, 0);
    glEnd();

    // 5. Draw decorative border/glow effect
    float borderThickness = 8.0f;
    float glowIntensity = 0.3f + 0.2f * sin(time * 3.0f);

    // Outer glow
    glColor4f(r, g, b, glowIntensity * 0.3f);
    glLineWidth(3.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(borderThickness, borderThickness);
    glVertex2f(windowWidth - borderThickness, borderThickness);
    glVertex2f(windowWidth - borderThickness, windowHeight - borderThickness);
    glVertex2f(borderThickness, windowHeight - borderThickness);
    glEnd();

    // Inner border
    glColor4f(r, g, b, glowIntensity * 0.6f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(borderThickness * 2, borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2, borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2, windowHeight - borderThickness * 2);
    glVertex2f(borderThickness * 2, windowHeight - borderThickness * 2);
    glEnd();

    // 6. Draw decorative corner elements
    float cornerSize = 40.0f;
    glColor4f(r, g, b, 0.5f);
    glLineWidth(2.0f);
    // Top-left corner
    glBegin(GL_LINES);
    glVertex2f(borderThickness * 2, borderThickness * 2 + cornerSize);
    glVertex2f(borderThickness * 2, borderThickness * 2);
    glVertex2f(borderThickness * 2, borderThickness * 2);
    glVertex2f(borderThickness * 2 + cornerSize, borderThickness * 2);
    glEnd();
    // Top-right corner
    glBegin(GL_LINES);
    glVertex2f(windowWidth - borderThickness * 2, borderThickness * 2 + cornerSize);
    glVertex2f(windowWidth - borderThickness * 2, borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2, borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2 - cornerSize, borderThickness * 2);
    glEnd();
    // Bottom-left corner
    glBegin(GL_LINES);
    glVertex2f(borderThickness * 2, windowHeight - borderThickness * 2 - cornerSize);
    glVertex2f(borderThickness * 2, windowHeight - borderThickness * 2);
    glVertex2f(borderThickness * 2, windowHeight - borderThickness * 2);
    glVertex2f(borderThickness * 2 + cornerSize, windowHeight - borderThickness * 2);
    glEnd();
    // Bottom-right corner
    glBegin(GL_LINES);
    glVertex2f(windowWidth - borderThickness * 2, windowHeight - borderThickness * 2 - cornerSize);
    glVertex2f(windowWidth - borderThickness * 2, windowHeight - borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2, windowHeight - borderThickness * 2);
    glVertex2f(windowWidth - borderThickness * 2 - cornerSize, windowHeight - borderThickness * 2);
    glEnd();

    // 7. Calculate text positions
    int centerX = windowWidth / 2;
    int centerY = windowHeight / 2;

    // Calculate text width (approximate)
    int mainTextWidth = message.length() * 12; // Approximate character width
    int mainTextX = centerX - mainTextWidth / 2;

    // 8. Draw pulsing main message with glow effect
    float textPulse = 0.8f + 0.2f * sin(time * 4.0f);

    // Outer glow (larger, more transparent)
    glColor4f(r, g, b, 0.3f * textPulse);
    drawText(mainTextX - 2, centerY + 2, message, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(mainTextX + 2, centerY + 2, message, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(mainTextX - 2, centerY - 2, message, GLUT_BITMAP_TIMES_ROMAN_24);
    drawText(mainTextX + 2, centerY - 2, message, GLUT_BITMAP_TIMES_ROMAN_24);

    // Main text (brighter, pulsing)
    glColor3f(r * textPulse, g * textPulse, b * textPulse);
    drawText(mainTextX, centerY, message, GLUT_BITMAP_TIMES_ROMAN_24);

    // 9. Draw final statistics
    int elapsedTime = (glutGet(GLUT_ELAPSED_TIME) - startTime) / 1000;
    std::string statsText = "Oxygen Cells Collected: " + std::to_string(goalsCollected) + " / " + std::to_string(MAX_GOALS);
    //std::string timeText = "Time Elapsed: " + std::to_string(elapsedTime) + " seconds";

    int statsTextWidth = statsText.length() * 8;
    //int timeTextWidth = timeText.length() * 8;

    glColor3f(0.8f, 0.8f, 0.9f);
    drawText(centerX - statsTextWidth / 2, centerY - 60, statsText, GLUT_BITMAP_HELVETICA_18);
    //drawText(centerX - timeTextWidth / 2, centerY - 90, timeText, GLUT_BITMAP_HELVETICA_18);

    // 10. Draw instruction text with subtle animation
    std::string restartText = "Press R to Restart";
    std::string quitText = "Press ESC to Quit";
    int restartWidth = restartText.length() * 8;
    int quitWidth = quitText.length() * 8;
    float instAlpha = 0.6f + 0.4f * sin(time * 2.0f);

    // Restart instruction (more prominent)
    glColor4f(0.0f, 1.0f, 0.5f, instAlpha);
    drawText(centerX - restartWidth / 2, centerY - 120, restartText, GLUT_BITMAP_HELVETICA_18);

    // Quit instruction
    glColor4f(0.7f, 0.7f, 0.8f, instAlpha * 0.8f);
    drawText(centerX - quitWidth / 2, centerY - 150, quitText, GLUT_BITMAP_HELVETICA_18);

    // 11. Draw decorative particles/effects (optional visual flair)
    glPointSize(3.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 20; ++i) {
        float x = fmod(i * 37.0f, (float)windowWidth);
        float y = fmod(i * 23.0f + time * 20.0f, (float)windowHeight);
        float alpha = 0.3f + 0.2f * sin(time * 2.0f + i);
        glColor4f(r, g, b, alpha);
        glVertex2f(x, y);
    }
    glEnd();

    // 12. Restore settings
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}


// --- Player & Camera Movement ---

void updateCamera() {
    // Look at point: centered on player's head
    float playerLookX = playerX;
    float playerLookY = playerY + 0.5f;
    float playerLookZ = playerZ;

    if (cameraMode == FREE) {
        // Free camera mode: can move independently through scene
        // Camera movement is controlled by keyboard (arrow keys, etc.)
        gluLookAt(camX, camY, camZ, camLookX, camLookY, camLookZ, 0.0f, 1.0f, 0.0f);
    }
    // Fixed Camera Modes (focused on player)
    else {
        float offset = 5.0f; // Closer offset for fixed views

        switch (cameraMode) {
        case FRONT:
            gluLookAt(playerX, playerY + 2.0f, playerZ + offset, playerLookX, playerLookY, playerLookZ, 0.0f, 1.0f, 0.0f);
            break;
        case SIDE:
            gluLookAt(playerX + offset, playerY + 2.0f, playerZ, playerLookX, playerLookY, playerLookZ, 0.0f, 1.0f, 0.0f);
            break;
        case TOP:
            gluLookAt(playerX, CEILING_HEIGHT + 2.0f, playerZ, playerLookX, playerLookY, playerLookZ, 0.0f, 0.0f, -1.0f); // Adjust up vector for top down
            break;
        default:
            break;
        }
    }
}

void handleMovement() {
    float moveForward = 0.0f;
    float moveStrafe = 0.0f;
    float moveVertical = 0.0f;

    isMoving = false;

    if (keyStates['s'] || keyStates['S']) { moveForward += PLAYER_SPEED; isMoving = true; }
    if (keyStates['w'] || keyStates['W']) { moveForward -= PLAYER_SPEED; isMoving = true; }
    if (keyStates['a'] || keyStates['A']) { moveStrafe -= PLAYER_SPEED; isMoving = true; }
    if (keyStates['d'] || keyStates['D']) { moveStrafe += PLAYER_SPEED; isMoving = true; }

    if (keyStates['e'] || keyStates['E']) { moveVertical += PLAYER_SPEED * 0.5f; isMoving = true; }
    if (keyStates['q'] || keyStates['Q']) { moveVertical -= PLAYER_SPEED * 0.5f; isMoving = true; }

    if (isMoving) {
        // Calculate movement direction in world space (W/A/S/D relative to world, not player)
        // W = forward (+Z), S = backward (-Z), A = left (-X), D = right (+X)
        float moveDirX = moveStrafe;  // A/D movement (left/right in world)
        float moveDirZ = moveForward;  // W/S movement (forward/backward in world)

        // Calculate the angle of movement direction for player rotation
        if (fabs(moveDirX) > 0.001f || fabs(moveDirZ) > 0.001f) {
            // Calculate target yaw to face movement direction
            // atan2 gives angle from positive X axis, we want angle from positive Z axis
            float targetYaw = atan2(-moveDirX, moveDirZ) * 180.0f / M_PI;
            // Rotate player to face movement direction (instant as per requirements)
            playerYaw = targetYaw;
        }

        // Apply movement in world space (not relative to player rotation)
        // W/S moves along Z axis, A/D moves along X axis
        playerX += moveStrafe;   // A/D movement (left/right)
        playerZ += moveForward;  // W/S movement (forward/backward)

        // Apply vertical movement
        playerY += moveVertical;
    }

    // --- Boundary Collision (Clamping) - Always check, even when not moving ---
    if (playerX > SCENE_SIZE - playerRadius) playerX = SCENE_SIZE - playerRadius;
    if (playerX < -SCENE_SIZE + playerRadius) playerX = -SCENE_SIZE + playerRadius;
    if (playerZ > SCENE_SIZE - playerRadius) playerZ = SCENE_SIZE - playerRadius;
    if (playerZ < -SCENE_SIZE + playerRadius) playerZ = -SCENE_SIZE + playerRadius;

    // Prevent player from going below ground
    // Player model extends down: legs at -0.75, lower leg extends further, foot at -0.1, total ~-1.2 from center
    // Ground is at -0.5, so player center must be at least at -0.5 + 1.2 = 0.7 to keep feet above ground
    // Using a safe buffer: player center should be at least 1.0 above ground level
    float minY = GROUND_HEIGHT + 1.0f; // Minimum Y position to keep player model above ground (0.5)
    if (playerY < minY) playerY = minY; // Strictly prevent going below ground
    if (playerY > CEILING_HEIGHT - playerRadius) playerY = CEILING_HEIGHT - playerRadius;

    if (isMoving) {
        // --- Player Rotation Logic ---
        // Check if player is on ground or in air (underwater)
        // Player is on ground if at minimum Y position (0.5)
        bool isOnGround = (playerY <= GROUND_HEIGHT + 1.0f + 0.01f);

        if (isOnGround) {
            // Ground Movement: Only Y-axis rotation (facing direction)
            playerPitch = 0.0f;
        }
        else {
            // Air Movement: X-axis tilt (forward tilt) + Y-axis rotation (direction)
            playerPitch = -20.0f; // Forward tilt for swimming/underwater
        }
    }
}

void checkCollisions() {
    if (gameState != RUNNING) return;

    for (int i = 0; i < MAX_GOALS; ++i) {
        if (!goals[i].collected) {
            float distSq = (playerX - goals[i].x) * (playerX - goals[i].x) +
                (playerY - goals[i].y) * (playerY - goals[i].y) +
                (playerZ - goals[i].z) * (playerZ - goals[i].z);

            float collisionDistSq = (playerRadius + goals[i].radius) * (playerRadius + goals[i].radius);

            if (distSq < collisionDistSq) {
                goals[i].collected = true;
                goalsCollected++;

                // Play goal collection sound
                playGoalCollectSound();

                if (goalsCollected == MAX_GOALS) {
                    gameState = WIN;
                }
            }
        }
    }
}


// --- GLUT Callbacks ---

void display() {
    if (gameState == MENU) {
        // Start menu screen
        drawStartScreen();
    }
    else if (gameState == RUNNING) {
        // Normal running state setup with enhanced underwater color
        glClearColor(0.02f, 0.08f, 0.18f, 1.0f); // Deeper, more realistic underwater blue
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glLoadIdentity();

        updateCamera();
        drawScene();
        drawHUD();
    }
    else {
        // Game Over state handling
        if (gameState == WIN) {
            drawEndScreen("MISSION COMPLETE: ALL OXYGEN CELLS RECOVERED!", 0.0f, 1.0f, 0.0f);
        }
        else if (gameState == LOSE) {
            drawEndScreen("TIME UP: MISSION FAILED.", 1.0f, 0.0f, 0.0f);
        }
    }

    glutSwapBuffers();
}

void reshape(int w, int h) {
    windowWidth = w;
    windowHeight = h;
    glViewport(0, 0, (GLsizei)w, (GLsizei)h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    // Re-establish 3D perspective
    gluPerspective(60.0, (GLfloat)w / (GLfloat)h, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW);
}

void keyboard(unsigned char key, int x, int y) {
    if (key == 27) exit(0); // ESC to quit

    // Handle R key for start/restart (works in MENU, WIN, and LOSE states)
    if (key == 'r' || key == 'R') {
        if (gameState == MENU || gameState == WIN || gameState == LOSE) {
            resetGame();
            glutPostRedisplay();
            return;
        }
    }

    if (gameState == RUNNING) {
        // Movement keys
        if (key == 'w' || key == 'W' || key == 's' || key == 'S' ||
            key == 'a' || key == 'A' || key == 'd' || key == 'D' ||
            key == 'q' || key == 'Q' || key == 'e' || key == 'E') {
            keyStates[key] = true;
        }

        // Camera View Switches (1 for FREE, 2-4 for fixed views)
        if (key == '1') {
            cameraMode = FREE;
            // Reset camera to player position when switching to free mode
            camX = playerX;
            camY = playerY + 2.0f;
            camZ = playerZ + 5.0f;
            camLookX = playerX;
            camLookY = playerY;
            camLookZ = playerZ;
        }
        if (key == '2') cameraMode = FRONT;
        if (key == '3') cameraMode = SIDE;
        if (key == '4') cameraMode = TOP;

        // Camera movement keys (for continuous movement)
        if (cameraMode == FREE) {
            if (key == 'i' || key == 'I' || key == 'k' || key == 'K' ||
                key == 'j' || key == 'J' || key == 'l' || key == 'L' ||
                key == 'u' || key == 'U' || key == 'o' || key == 'O' ||
                key == 'n' || key == 'N' || key == 'm' || key == 'M' ||
                key == 'y' || key == 'Y' || key == 'h' || key == 'H') {
                camKeyStates[key] = true;
            }
        }

        // Object Animation Toggles (F, G, T, X, P) - Note: R is now used for restart
        if (key == 'f' || key == 'F') objectAnimationToggles[0] = !objectAnimationToggles[0]; // Service Crane
        if (key == 'g' || key == 'G') objectAnimationToggles[1] = !objectAnimationToggles[1]; // Airlock Gate
        if (key == 't' || key == 'T') objectAnimationToggles[2] = !objectAnimationToggles[2]; // Supply Crates (Light pulse)
        if (key == 'x' || key == 'X') objectAnimationToggles[3] = !objectAnimationToggles[3]; // Solar Plates (Tilt) - Changed from R
        if (key == 'p' || key == 'P') objectAnimationToggles[4] = !objectAnimationToggles[4]; // Repair Drone (Hover)
    }
    glutPostRedisplay();
}

void keyboardUp(unsigned char key, int x, int y) {
    // Release movement keys
    if (key == 'w' || key == 'W' || key == 's' || key == 'S' ||
        key == 'a' || key == 'A' || key == 'd' || key == 'D' ||
        key == 'q' || key == 'Q' || key == 'e' || key == 'E') {
        keyStates[key] = false;
    }
    // Release camera movement keys
    if (key == 'i' || key == 'I' || key == 'k' || key == 'K' ||
        key == 'j' || key == 'J' || key == 'l' || key == 'L' ||
        key == 'u' || key == 'U' || key == 'o' || key == 'O' ||
        key == 'n' || key == 'N' || key == 'm' || key == 'M' ||
        key == 'y' || key == 'Y' || key == 'h' || key == 'H') {
        camKeyStates[key] = false;
    }
}

void mouse(int x, int y) {
    if (gameState != RUNNING || cameraMode != FREE) {
        return;
    }

    // Mouse control for camera look direction in FREE mode
    float sensitivity = 0.5f;
    int dx = x - (windowWidth / 2);
    int dy = y - (windowHeight / 2);

    if ((dx > 1 || dx < -1) || (dy > 1 || dy < -1)) {
        // Rotate look direction based on mouse movement
        float angleY = -dx * sensitivity * 0.01f;
        float angleX = -dy * sensitivity * 0.01f;

        // Horizontal rotation
        float dx_look = camLookX - camX;
        float dz_look = camLookZ - camZ;
        float newDx = dx_look * cos(angleY) - dz_look * sin(angleY);
        float newDz = dx_look * sin(angleY) + dz_look * cos(angleY);
        camLookX = camX + newDx;
        camLookZ = camZ + newDz;

        // Vertical rotation (limit to prevent flipping)
        float dist = sqrt((camLookX - camX) * (camLookX - camX) +
            (camLookZ - camZ) * (camLookZ - camZ));
        float currentAngle = atan2(camLookY - camY, dist);
        float newAngle = currentAngle + angleX;
        if (newAngle > M_PI / 2 - 0.1f) newAngle = M_PI / 2 - 0.1f;
        if (newAngle < -M_PI / 2 + 0.1f) newAngle = -M_PI / 2 + 0.1f;
        camLookY = camY + dist * tan(newAngle);

        // Recenter mouse cursor
        glutWarpPointer(windowWidth / 2, windowHeight / 2);
    }

    glutPostRedisplay();
}

void timerFunc(int value) {
    // Always continue the timer
    glutTimerFunc(100, timerFunc, 0);

    if (gameState == RUNNING) {
        // Game Timer check
        int elapsedTime = (glutGet(GLUT_ELAPSED_TIME) - startTime) / 1000;
        if (elapsedTime >= GAME_TIME_SECONDS) {
            gameState = LOSE;
        }
    }

    // Play win/lose sounds when game state changes
    if (gameState == WIN) {
        playWinSound();
    }
    else if (gameState == LOSE) {
        playLoseSound();
    }
    glutPostRedisplay();
}

void updateCameraMovement() {
    if (cameraMode != FREE) return;

    float camSpeed = 0.05f;

    // Camera movement
    if (camKeyStates['i'] || camKeyStates['I']) { // Forward
        float dx = camLookX - camX;
        float dz = camLookZ - camZ;
        float dy = camLookY - camY;
        float len = sqrt(dx * dx + dz * dz + dy * dy);
        if (len > 0.001f) {
            camX += (dx / len) * camSpeed;
            camZ += (dz / len) * camSpeed;
            camY += (dy / len) * camSpeed;
        }
    }
    if (camKeyStates['k'] || camKeyStates['K']) { // Backward
        float dx = camLookX - camX;
        float dz = camLookZ - camZ;
        float dy = camLookY - camY;
        float len = sqrt(dx * dx + dz * dz + dy * dy);
        if (len > 0.001f) {
            camX -= (dx / len) * camSpeed;
            camZ -= (dz / len) * camSpeed;
            camY -= (dy / len) * camSpeed;
        }
    }
    if (camKeyStates['j'] || camKeyStates['J']) { // Left
        float dx = camLookX - camX;
        float dz = camLookZ - camZ;
        float rightX = -dz;
        float rightZ = dx;
        float len = sqrt(rightX * rightX + rightZ * rightZ);
        if (len > 0.001f) {
            camX -= (rightX / len) * camSpeed;
            camZ -= (rightZ / len) * camSpeed;
        }
    }
    if (camKeyStates['l'] || camKeyStates['L']) { // Right
        float dx = camLookX - camX;
        float dz = camLookZ - camZ;
        float rightX = -dz;
        float rightZ = dx;
        float len = sqrt(rightX * rightX + rightZ * rightZ);
        if (len > 0.001f) {
            camX += (rightX / len) * camSpeed;
            camZ += (rightZ / len) * camSpeed;
        }
    }
    if (camKeyStates['u'] || camKeyStates['U']) { // Up
        camY += camSpeed;
    }
    if (camKeyStates['o'] || camKeyStates['O']) { // Down
        camY -= camSpeed;
    }

    // Camera look direction
    if (camKeyStates['n'] || camKeyStates['N']) { // Look left
        float angle = -2.0f * M_PI / 180.0f;
        float dx = camLookX - camX;
        float dz = camLookZ - camZ;
        float newDx = dx * cos(angle) - dz * sin(angle);
        float newDz = dx * sin(angle) + dz * cos(angle);
        camLookX = camX + newDx;
        camLookZ = camZ + newDz;
    }
    if (camKeyStates['m'] || camKeyStates['M']) { // Look right
        float angle = 2.0f * M_PI / 180.0f;
        float dx = camLookX - camX;
        float dz = camLookZ - camZ;
        float newDx = dx * cos(angle) - dz * sin(angle);
        float newDz = dx * sin(angle) + dz * cos(angle);
        camLookX = camX + newDx;
        camLookZ = camZ + newDz;
    }
    if (camKeyStates['y'] || camKeyStates['Y']) { // Look up
        camLookY += 0.05f;
    }
    if (camKeyStates['h'] || camKeyStates['H']) { // Look down
        camLookY -= 0.05f;
    }
}

void idle() {
    // Goal rotation animation - continuous from the beginning of render (regardless of game state)
    goalRotation += 2.0f;
    if (goalRotation > 360.0f) goalRotation -= 360.0f;

    if (gameState == RUNNING) {
        updateBubbles();
        handleMovement();
        updateCameraMovement();
        checkCollisions();

        // Check and restart background music if it stopped
        checkBackgroundMusic();
    }
    glutPostRedisplay();
}

void init() {
    // Scene lighting and environment setup
    glClearColor(0.02f, 0.08f, 0.18f, 1.0f); // Deeper, more realistic underwater blue
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);

    // Enable fog for underwater depth effect
    glEnable(GL_FOG);
    GLfloat fogColor[4] = { 0.02f, 0.08f, 0.18f, 1.0f }; // Match clear color
    glFogi(GL_FOG_MODE, GL_EXP2);
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_DENSITY, 0.08f); // Underwater fog density
    glHint(GL_FOG_HINT, GL_NICEST);

    // Global Light (General Ambient Light) - Enhanced for underwater
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    GLfloat light_ambient[] = { 0.08f, 0.12f, 0.15f, 1.0f }; // More blue ambient
    GLfloat light_diffuse[] = { 0.25f, 0.35f, 0.45f, 1.0f }; // Enhanced bluish main light
    GLfloat light_specular[] = { 0.4f, 0.5f, 0.6f, 1.0f };
    GLfloat light_position[] = { 0.0f, 15.0f, 0.0f, 1.0f }; // Overhead light

    // Add attenuation for realistic underwater light
    glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.03f);
    glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0.015f);

    glLightfv(GL_LIGHT0, GL_AMBIENT, light_ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, light_diffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, light_specular);
    glLightfv(GL_LIGHT0, GL_POSITION, light_position);

    // Enable floodlights (will be positioned in drawFloodlightFence)
    glEnable(GL_LIGHT1);
    glEnable(GL_LIGHT2);
    glEnable(GL_LIGHT3);
    glEnable(GL_LIGHT4);

    // Enhanced material properties
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    // Set default material properties for better specular highlights
    GLfloat mat_specular[] = { 0.5f, 0.5f, 0.6f, 1.0f };
    GLfloat mat_shininess[] = { 50.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, mat_specular);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SHININESS, mat_shininess);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Enable smooth shading and better quality
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

    // Initialize bubble system
    initBubbles();

    startTime = glutGet(GLUT_ELAPSED_TIME);

    // Hide and capture mouse cursor for look-around control
    glutSetCursor(GLUT_CURSOR_NONE);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(windowWidth, windowHeight);
    glutCreateWindow("Underwater Research Explorer 3D Game");

    init();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutPassiveMotionFunc(mouse);
    glutIdleFunc(idle);

    glutTimerFunc(100, timerFunc, 0);

    glutMainLoop();
    return 0;
}