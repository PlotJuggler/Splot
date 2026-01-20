# Building Splot

This document describes how to build Splot from source.

## Prerequisites

### Ubuntu Linux

Install the required development packages:

```bash
# Build tools
sudo apt update
sudo apt install -y build-essential cmake git

# OpenGL and X11 development libraries (required by Sokol)
sudo apt install -y libgl1-mesa-dev libx11-dev libxi-dev libxcursor-dev
```

### macOS

```bash
# Install Xcode command line tools
xcode-select --install

# Install CMake via Homebrew
brew install cmake
```

### Windows

- Visual Studio 2019 or later with C++ workload
- CMake 3.20+

## Building

### Quick Start (Ubuntu)

```bash
# Clone the repository
git clone https://github.com/facontidavide/Splot.git
cd Splot

# Create build directory
mkdir build && cd build

# Configure and build
cmake ..
cmake --build . -j$(nproc)

# Run the window example
./examples/01_window
```

### Build Options

| Option | Default | Description |
|--------|---------|-------------|
| `SPLOT_BUILD_EXAMPLES` | ON | Build example applications |
| `SPLOT_BUILD_BENCHMARKS` | ON | Build benchmark suite |
| `SPLOT_BUILD_TESTS` | ON | Build unit tests |
| `SPLOT_BUILD_QT_EXAMPLES` | OFF | Build Qt6 integration examples |
| `SPLOT_WARNINGS_AS_ERRORS` | OFF | Treat compiler warnings as errors |

Example with custom options:

```bash
cmake -DSPLOT_BUILD_TESTS=OFF -DSPLOT_WARNINGS_AS_ERRORS=ON ..
```

### Build Types

```bash
# Debug build (default)
cmake -DCMAKE_BUILD_TYPE=Debug ..

# Release build (optimized)
cmake -DCMAKE_BUILD_TYPE=Release ..

# Release with debug info
cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo ..
```

## WebAssembly Build (Emscripten)

Splot supports building for the web via Emscripten/WebAssembly.

### Install Emscripten

```bash
# Clone emsdk
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk

# Install and activate latest SDK
./emsdk install latest
./emsdk activate latest

# Source the environment (add to your shell profile)
source ./emsdk_env.sh
```

### Build for WASM

```bash
# From the Splot root directory
mkdir build-wasm && cd build-wasm

# Configure with Emscripten
emcmake cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build . -j$(nproc)
```

### Run in Browser

Start a local web server to serve the examples:

```bash
cd build-wasm/examples

# Using Python 3
python3 -m http.server 8080

# Then open http://localhost:8080/01_window.html in your browser
```

Note: WASM files must be served from a web server (not opened directly as files) due to browser security restrictions.

## Qt6 Integration

Splot can be embedded in Qt6 applications via `QOpenGLWidget`. The Qt6 examples demonstrate this integration.

### Prerequisites

Install Qt6 on your system:

```bash
# Ubuntu (Qt6 from apt)
sudo apt install qt6-base-dev qt6-opengl-dev

# Or install Qt6 via Qt Online Installer
# https://www.qt.io/download-qt-installer
```

### Build with Qt6 Support

```bash
mkdir build && cd build
cmake .. -DSPLOT_BUILD_QT_EXAMPLES=ON
cmake --build . -j$(nproc)

# Run the Qt example
./examples/qt/qt_splot_widget
```

Note: Qt6 is an optional dependency. The core Splot library remains Qt-free.

## Running Tests

```bash
cd build
ctest --output-on-failure
```

## Running Examples

After building, examples are in the `build/examples/` directory:

```bash
./build/examples/01_window
```

Press `Escape` to close the window.

## Dependencies

Splot automatically fetches these dependencies via CMake FetchContent:

| Dependency | Version | Purpose |
|------------|---------|---------|
| [Sokol](https://github.com/floooh/sokol) | latest | Graphics abstraction (OpenGL/Metal/D3D11/WebGL) |
| [cglm](https://github.com/recp/cglm) | 0.9.4 | Math library |
| [GoogleTest](https://github.com/google/googletest) | 1.14.0 | Testing framework |

## Troubleshooting

### Missing OpenGL headers (Linux)

```
fatal error: GL/gl.h: No such file or directory
```

Install Mesa development package:
```bash
sudo apt install libgl1-mesa-dev
```

### Missing X11 headers (Linux)

```
fatal error: X11/Xlib.h: No such file or directory
```

Install X11 development packages:
```bash
sudo apt install libx11-dev libxi-dev libxcursor-dev
```

### CMake version too old

Splot requires CMake 3.20+. On Ubuntu 20.04:
```bash
# Install newer CMake via pip
pip install cmake --upgrade
```

Or via Kitware APT repository:
```bash
wget -O - https://apt.kitware.com/keys/kitware-archive-latest.asc | sudo apt-key add -
sudo apt-add-repository 'deb https://apt.kitware.com/ubuntu/ focal main'
sudo apt update
sudo apt install cmake
```
