# Underwater Research Explorer (OpenGL / GLUT)

## Overview

**Underwater Research Explorer** is a 3D OpenGL-based simulation game where the player controls a submarine exploring an underwater environment. The project focuses on **3D graphics**, **camera systems**, **object animation**, **collision detection**, **lighting**, and **sound integration**.

The application is implemented in **C++ using OpenGL and GLUT**, with additional **Windows multimedia APIs** for audio playback. It demonstrates core computer graphics concepts commonly taught in introductory and intermediate graphics courses.

---

## Features

### 3D Environment
- Fully rendered underwater world
- Ocean floor, boundaries, and environmental objects
- Animated bubbles for atmosphere and realism

### Player-Controlled Submarine
- Smooth forward, backward, and rotational movement
- Collision detection with environment objects
- Camera-independent movement logic

### Multiple Camera Modes
- Free camera
- Front view
- Side view
- Top view

---

## Controls

### Submarine Movement
| Action | Key |
|------|-----|
| Move forward | W |
| Move backward | S |
| Rotate left | A |
| Rotate right | D |

### Camera Modes
| Action | Key |
|------|-----|
| Free camera | 1 |
| Front view | 2 |
| Side view | 3 |
| Top view | 4 |

### Animation Toggles
| Action | Key |
|------|-----|
| Toggle animations | F, G, H, J, K |

---

## Sound System

- Background underwater sound effects
- Implemented using the **Windows Multimedia API**
- Audio playback handled through `PlaySound`

> Audio is supported on **Windows only**.

---

## Graphics and Rendering

- Legacy OpenGL (fixed-function pipeline)
- Perspective projection
- Lighting and materials
- Object transformations
- Particle system (bubbles)
- Collision detection

---

## Technical Details

- **Language:** C++
- **Graphics API:** OpenGL (Immediate Mode)
- **Windowing/Input:** GLUT
- **Audio:** Windows Multimedia API (`winmm.lib`)
- **Platform:** Windows

---

## How to Run the Project (Visual Studio)

This project is provided as a **pre-configured Visual Studio solution**.

### Steps to Execute

1. Open the file: OpenGL3DTemplate.sln
2. Visual Studio will load the solution with all required settings.
3. Make sure the build configuration is set to:
- **Debug** or **Release**
- **x86** (recommended for OpenGL templates)
4. Click **Local Windows Debugger** or press: F5
5. The game window will launch automatically.

No manual compilation, linking, or library configuration is required.

---

## Project Structure

UnderwaterResearchExplorer/
│
├── OpenGL3DTemplate.sln
├── Underwater Research Explorer.cpp
└── README.md

---