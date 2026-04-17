# Platform Inspector

A C++ observation game developed with raylib, where the player inspects passing trains and decides whether each train should be cleared or flagged based on subtle visual anomalies.

In Version 1, each train has three cars. A normal car has exactly three passenger silhouettes. Some trains contain one anomaly: a car is missing one passenger silhouette.

## Features
- side-view train inspection gameplay
- random clean or anomalous train generation
- missing passenger anomaly detection
- clear or flag decision system
- score and streak tracking
- lives and game-over loop
- simple title, feedback, and restart flow

## Tools
- C++
- raylib
- CMake
- MSYS2 UCRT64
- Ninja

## Files
- `src/main.cpp` - main game logic, rendering, input handling, and state management
- `CMakeLists.txt` - CMake build configuration
- `.gitignore` - ignored build outputs and generated executable files
- `README.md` - project overview

## What I learned
- setting up a C++ game project with raylib
- building a basic 2D game loop
- managing game states such as title, watching, decision, feedback, and game over
- generating randomized gameplay events
- handling player input for clear and flag decisions
- tracking score, streaks, lives, and round progression
