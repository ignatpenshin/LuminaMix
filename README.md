# LuminaMix - Audio-Reactive Stage Lighting VST Plugin

[![Build](https://github.com/YOUR_USERNAME/LuminaMix/actions/workflows/build.yml/badge.svg)](https://github.com/YOUR_USERNAME/LuminaMix/actions/workflows/build.yml)

## Project Overview

LuminaMix is a VST3/AU plugin designed for live performance environments (music bands and DJs) that analyzes audio in real-time and generates intelligent lighting control signals. The plugin automatically detects musical mood, energy, and rhythmic elements using DSP algorithms, translating them into control data for stage lighting systems.

**[Open Project Notes in Obsidian](obsidian://open?vault=Obsidian%20Vault&file=Concepts/LuminaMix/LuminaMix)**

## Key Features

- **Dual Operation Modes**: Master Bus analysis and STEM-based multi-input processing
- **Automatic Mood Detection**: Pure DSP-based mood classification without machine learning dependencies
- **Multi-Protocol Output**: MIDI, Art-Net, sACN, OSC, and DMX512 support
- **Live Performance Optimized**: Low-latency processing with predictive algorithms
- **Genre Agnostic**: Adaptive analysis that works across electronic, rock, pop, and other genres

## Target Users

- Live sound engineers
- Lighting designers
- DJs with integrated light shows
- Bands with automated lighting rigs
- Event production companies

## Building

### Prerequisites

- CMake 3.22+
- C++17 compatible compiler
- Git

### Linux

```bash
# Install dependencies (Ubuntu/Debian)
sudo apt install build-essential cmake ninja-build \
    libasound2-dev libjack-jackd2-dev \
    libfreetype6-dev libx11-dev libxcomposite-dev \
    libxcursor-dev libxext-dev libxinerama-dev \
    libxrandr-dev libxrender-dev libgl1-mesa-dev

# Clone and build
git clone --recursive https://github.com/YOUR_USERNAME/LuminaMix.git
cd LuminaMix
mkdir build && cd build
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
ninja
```

### macOS

```bash
# Install Xcode command line tools
xcode-select --install

# Install dependencies via Homebrew
brew install cmake ninja

# Clone and build
git clone --recursive https://github.com/YOUR_USERNAME/LuminaMix.git
cd LuminaMix
mkdir build && cd build
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
ninja
```

### Windows

```powershell
# Requires Visual Studio 2022 with C++ workload

# Clone and build
git clone --recursive https://github.com/YOUR_USERNAME/LuminaMix.git
cd LuminaMix
mkdir build && cd build
cmake -G "Visual Studio 17 2022" -A x64 ..
cmake --build . --config Release
```

## Documentation

| Document | Description |
|----------|-------------|
| [Architecture](docs/architecture.md) | System design and signal flow |
| [DSP Analysis](docs/dsp-analysis.md) | Audio analysis algorithms and mathematics |
| [Mood Detection](docs/mood-detection.md) | Psychological model and arousal-valence mapping |
| [Protocols](docs/protocols.md) | Output protocol specifications |
| [Tech Stack](docs/tech-stack.md) | Frameworks, libraries, and development setup |

## System Requirements

- **Host DAW**: Any VST3 or AU compatible DAW (Ableton Live, Logic Pro, Reaper, etc.)
- **OS**: Windows 10+, macOS 10.13+, Linux (Ubuntu 20.04+)
- **CPU**: Multi-core processor recommended for STEM mode
- **Network**: Ethernet for Art-Net/sACN output (optional)

## Project Structure

```
LuminaMix/
├── CMakeLists.txt
├── external/
│   ├── JUCE/           # Audio plugin framework
│   ├── pffft/          # Fast FFT library
│   └── oscpack/        # OSC protocol library
├── src/
│   ├── PluginProcessor.cpp/h
│   ├── PluginEditor.cpp/h
│   ├── common/         # Types, Constants
│   ├── analysis/       # DSP analysis modules
│   ├── mood/           # Mood classification
│   ├── output/         # Protocol outputs
│   ├── routing/        # Audio routing
│   └── ui/             # User interface
├── tests/              # Catch2 unit tests
├── resources/          # Presets, graphics
└── docs/               # Documentation
```

## License

TBD

## Project Status

**Phase**: Implementation - Phase 0 Complete (Bootstrap)
