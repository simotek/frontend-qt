projectM Qt-based Standalone Application
========================================

This repository contains the sources of the Qt-based standalone application. This application can be used to run
projectM on your local system's audio devices. It uses Qt for the graphical frontend, providing a few more features than
the SDL-based application:

- Preset playlist editor with XML-based load and save functionality
- Changing and remembering preset ratings per playlist
- A graphical dialog to change the projectM settings

Currently, the application runs on Linux-based desktops using PulseAudio, PipeWire, or JACK as audio backends.

**PipeWire Support**: The new PipeWire backend provides native integration with modern Linux audio systems. PipeWire is the recommended audio backend for most users running recent Linux distributions.

Building Alongside projectM
---------------------------

### Prerequisites

Ensure the following tools and libraries are installed:
- **Build tools:** C++17 compiler (GCC 9+ or Clang 10+), CMake 3.16+, Ninja or GNU Make, and pkg-config.
- **projectM dependencies:** OpenGL headers (and GLEW on Windows), GLM, Bison, and Flex.
- **Qt:** Qt 6 (recommended) or Qt 5 (`Core`, `Gui`, `Widgets`, `OpenGL`, `OpenGLWidgets`, `Xml`, and Wayland client libraries).
- **Audio libraries:** At least one supported audio backend (`libpipewire-0.3`, `libpulse`, or `libjack`).

### Recommended Workspace Layout

Set up a workspace directory with `projectm` and `frontend-qt` side-by-side, sharing a common `dist/` install prefix:

```
workspace/
├── projectm/           # Core libprojectM repository
├── frontend-qt/        # This Qt frontend repository
├── build/              # CMake build output directory
└── dist/               # Shared installation prefix
```

### Build Instructions

#### 1. Clone Repositories and Initialize Submodules

```bash
mkdir -p workspace && cd workspace

git clone https://github.com/projectM-visualizer/projectm.git
git clone https://github.com/projectM-visualizer/frontend-qt.git

# Initialize the equation evaluator submodule in projectm
cd projectm
git submodule update --init --recursive
cd ..
```

#### 2. Build and Install libprojectM

Build `libprojectM` into a local installation prefix (`dist/`):

```bash
PREFIX="$(pwd)/dist"

cmake -B build/projectm -S projectm -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    "-DCMAKE_INSTALL_RPATH=\$ORIGIN" \
    -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=TRUE \
    -DENABLE_SYSTEM_GLM=ON \
    -DENABLE_SDL_UI=OFF

cmake --build build/projectm --target install
```

#### 3. Build and Install frontend-qt

Point `CMAKE_PREFIX_PATH` to the `dist/` prefix so CMake discovers the newly installed `projectM4` packages:

```bash
PREFIX="$(pwd)/dist"

cmake -B build/frontend-qt -S frontend-qt -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_PREFIX_PATH="$PREFIX" \
    "-DCMAKE_INSTALL_RPATH=\$ORIGIN/../lib64:\$ORIGIN/../lib" \
    -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=TRUE \
    -DENABLE_PIPEWIRE=ON \
    -DENABLE_PULSEAUDIO=ON \
    -DENABLE_JACK=ON

cmake --build build/frontend-qt --target install
```

Running the Application
-----------------------

Executables are installed into `dist/bin/`:
- `projectM-pipewire` (PipeWire audio capture)
- `projectM-pulseaudio` (PulseAudio audio capture)
- `projectM-jack` (JACK audio capture)

### Direct Execution

Because the executables are built with relative `RUNPATH` entries (`$ORIGIN/../lib64:$ORIGIN/../lib`), you can run them directly without setting `LD_LIBRARY_PATH`:

```bash
# Run with PipeWire
./dist/bin/projectM-pipewire

# Run with PulseAudio
./dist/bin/projectM-pulseaudio

# Run with JACK
./dist/bin/projectM-jack
```

*(Note: If installed without RPATH, prepend `LD_LIBRARY_PATH="$(pwd)/dist/lib64:$(pwd)/dist/lib"`).*

### Display Server & Windowing Options

`frontend-qt` prefers native Wayland with automatic fallback to X11 (`wayland;xcb`).

- **Force Wayland:**
  ```bash
  QT_QPA_PLATFORM=wayland ./dist/bin/projectM-pipewire
  ```

- **Force X11 / XWayland:**
  ```bash
  QT_QPA_PLATFORM=xcb ./dist/bin/projectM-pipewire
  ```

Keyboard & Mouse Shortcuts
--------------------------

| Key / Gesture | Action |
| :--- | :--- |
| **`N`** | Next preset |
| **`P`** | Previous preset |
| **`R`** | Random preset |
| **`Space`** or **`L`** | Pause / Lock automatic preset switching |
| **`Y`** | Toggle shuffle mode |
| **`F1`** | Hotkey reference dialog |
| **`F4`** | Settings & configuration dialog |
| **`Ctrl + M`** | Toggle Main Menu Bar visibility |
| **`Ctrl + B`** | Toggle Status Bar visibility |
| **`Ctrl + H`** | Toggle Preset Playlist dock |
| **`Ctrl + E`** | Toggle Preset Editor dock |
| **`Ctrl + I`** | Toggle on-screen preset title overlay |
| **`Alt + Return`** or **`F11`** | Toggle Fullscreen |
| **`Delete`** | Remove selected preset(s) from playlist |
| **Double-Click** | Toggle Fullscreen |
| **Right-Click** | Show context menu / restore menubar |
