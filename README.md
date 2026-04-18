# Platform Inspector

A C++ observation game developed with raylib, where the player inspects passing trains and decides whether each train should be cleared or flagged based on subtle visual anomalies.

The main experience is an endless one-mistake inspection run. Difficulty ramps as the run continues: trains move faster, later rounds include more cars, more anomaly types unlock, and the player has less time to make each inspection decision.

## Features
- endless side-view train inspection gameplay
- random clean or anomalous train generation
- missing passenger anomaly detection
- extra passenger anomaly detection
- wrong car number anomaly detection
- duplicate car number anomaly detection
- missing number plate anomaly detection
- open door anomaly detection
- window light anomaly detection
- wrong window color anomaly detection
- missing safety stripe anomaly detection
- missing wheel anomaly detection
- incorrect car spacing anomaly detection
- clear or flag decision system
- timed decision phase
- difficulty director for speed, train length, anomaly chance, and anomaly tier
- increasing train speed and train length
- score and streak tracking
- one-mistake game-over loop
- final inspection report with mistake reason
- local high score and best round saving
- full-screen pause menu that hides the train
- fullscreen play with scaled fixed-resolution rendering
- shared procedural music for menu, pause, and gameplay
- station hum, start, correct, and fail sounds
- magical Platform 9 3/4-inspired station details, screen shake, improved train art, and cleaner UI layout
- title, feedback, retry, and quit-to-menu flow

## Controls
- `Space` - start or retry endless mode
- `A` - clear the train
- `D` - flag the train
- `P` / `Esc` - pause or resume
- `R` - resume from pause
- `M` - quit to main menu from pause or report
- `F11` - toggle fullscreen or windowed mode
- `Q` - quit application from title, pause, or report

## Tools
- C++
- raylib
- CMake
- MSYS2 UCRT64
- Ninja

## Files
- `src/main.cpp` - main game logic, rendering, fullscreen scaling, procedural audio, input handling, save system, difficulty director, pause system, and state management
- `CMakeLists.txt` - CMake build configuration
- `.gitignore` - ignored build outputs and generated executable files
- `README.md` - project overview

## What I learned
- setting up a C++ game project with raylib
- building a basic 2D game loop
- managing game states such as title, watching, decision, feedback, pause, and report
- generating randomized gameplay events
- adding multiple anomaly types with shared inspection logic
- handling keyboard and mouse input
- scaling a fixed-resolution game canvas to fullscreen
- creating a pause menu that prevents observation cheating
- generating procedural music and sound effects without external asset files
- saving and loading local high score data
- building an end-of-run report system
- scaling difficulty through speed, train length, anomaly variety, anomaly chance, and decision time
- tracking score, streaks, mistakes, and best rounds
