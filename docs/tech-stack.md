# Technology Stack Specification

## Core Framework

### JUCE Framework

Primary development framework for cross-platform audio plugin development.

```
Version:        JUCE 7.x (latest stable)
License:        GPLv3 / Commercial
Platforms:      Windows, macOS, Linux
Plugin Formats: VST3, AU, AAX, Standalone
```

#### JUCE Modules Used

| Module | Purpose |
|--------|---------|
| juce_audio_basics | Audio buffer handling, MIDI |
| juce_audio_plugin_client | Plugin wrapper |
| juce_audio_processors | AudioProcessor base class |
| juce_audio_utils | Audio utilities |
| juce_core | Core utilities, threading |
| juce_data_structures | ValueTree, data management |
| juce_dsp | DSP primitives, FFT |
| juce_graphics | 2D graphics for UI |
| juce_gui_basics | GUI components |
| juce_gui_extra | Additional GUI components |
| juce_opengl | GPU-accelerated rendering |

### Why JUCE

1. **Mature ecosystem** - Industry standard for audio plugins
2. **Cross-platform** - Single codebase for all platforms
3. **Built-in DSP** - FFT, filters, convolution included
4. **Network support** - Socket API for Art-Net/OSC
5. **MIDI support** - Native MIDI I/O
6. **Active development** - Regular updates and bug fixes

## DSP Libraries

### FFT Processing

```
Primary:    JUCE DSP FFT (juce_dsp module)
Fallback:   pffft (Pretty Fast FFT)
Optional:   Intel IPP (commercial, highest performance)
```

#### pffft Integration

```cpp
// pffft for potential performance boost
// BSD-like license, header-only option available

#include "pffft.h"

class FFTProcessor {
    PFFFT_Setup* setup;
    float* workBuffer;

public:
    FFTProcessor(int fftSize) {
        setup = pffft_new_setup(fftSize, PFFFT_REAL);
        workBuffer = (float*)pffft_aligned_malloc(fftSize * sizeof(float));
    }

    void forward(const float* input, float* output) {
        pffft_transform_ordered(setup, input, output, workBuffer, PFFFT_FORWARD);
    }

    ~FFTProcessor() {
        pffft_destroy_setup(setup);
        pffft_aligned_free(workBuffer);
    }
};
```

### Pitch Detection

```
Library:    Aubio (or custom autocorrelation)
License:    GPLv3
Purpose:    Pitch tracking, onset detection, BPM
```

## Network Libraries

### Art-Net / sACN

Custom implementation using platform sockets (JUCE Socket class).

```cpp
// JUCE DatagramSocket for UDP
juce::DatagramSocket socket;
socket.bindToPort(0);  // Any available port
socket.write(destIP, 6454, artnetPacket, packetSize);
```

### OSC

```
Library:    oscpack or juce_osc module
License:    MIT (oscpack)
Purpose:    OSC message encoding/decoding
```

#### oscpack Integration

```cpp
#include "osc/OscOutboundPacketStream.h"
#include "ip/UdpSocket.h"

class OSCSender {
    UdpTransmitSocket socket;
    char buffer[1024];

public:
    OSCSender(const char* ip, int port)
        : socket(IpEndpointName(ip, port)) {}

    void send(const char* address, float value) {
        osc::OutboundPacketStream p(buffer, 1024);
        p << osc::BeginMessage(address) << value << osc::EndMessage;
        socket.Send(p.Data(), p.Size());
    }
};
```

## Build System

### CMake Configuration

```cmake
cmake_minimum_required(VERSION 3.22)
project(LuminaMix VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE
add_subdirectory(external/JUCE)

# Plugin target
juce_add_plugin(LuminaMix
    PLUGIN_MANUFACTURER_CODE Luma
    PLUGIN_CODE Lmix
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "LuminaMix"
    COMPANY_NAME "LuminaMix"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
)

target_sources(LuminaMix PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/analysis/FFTAnalyzer.cpp
    src/analysis/TransientDetector.cpp
    src/analysis/MoodClassifier.cpp
    src/output/MIDIOutput.cpp
    src/output/ArtNetOutput.cpp
    src/output/OSCOutput.cpp
)

target_compile_definitions(LuminaMix PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(LuminaMix
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
```

## Project Structure

```
lumina-mix/
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── architecture.md
│   ├── dsp-analysis.md
│   ├── mood-detection.md
│   ├── protocols.md
│   └── tech-stack.md
├── external/
│   ├── JUCE/                    # JUCE framework (submodule)
│   ├── pffft/                   # FFT library
│   └── oscpack/                 # OSC library
├── src/
│   ├── PluginProcessor.h
│   ├── PluginProcessor.cpp
│   ├── PluginEditor.h
│   ├── PluginEditor.cpp
│   ├── analysis/
│   │   ├── AnalysisEngine.h
│   │   ├── FFTAnalyzer.h
│   │   ├── FFTAnalyzer.cpp
│   │   ├── EnvelopeFollower.h
│   │   ├── EnvelopeFollower.cpp
│   │   ├── TransientDetector.h
│   │   ├── TransientDetector.cpp
│   │   ├── BPMTracker.h
│   │   ├── BPMTracker.cpp
│   │   ├── HarmonicAnalyzer.h
│   │   └── HarmonicAnalyzer.cpp
│   ├── mood/
│   │   ├── MoodClassifier.h
│   │   ├── MoodClassifier.cpp
│   │   ├── ArousalValenceModel.h
│   │   └── LightingMapper.h
│   ├── output/
│   │   ├── OutputRouter.h
│   │   ├── OutputRouter.cpp
│   │   ├── MIDIOutput.h
│   │   ├── MIDIOutput.cpp
│   │   ├── ArtNetOutput.h
│   │   ├── ArtNetOutput.cpp
│   │   ├── sACNOutput.h
│   │   ├── sACNOutput.cpp
│   │   ├── OSCOutput.h
│   │   └── OSCOutput.cpp
│   ├── ui/
│   │   ├── MainComponent.h
│   │   ├── MainComponent.cpp
│   │   ├── SpectrumDisplay.h
│   │   ├── MoodDisplay.h
│   │   ├── OutputConfig.h
│   │   └── StemMixer.h
│   └── utils/
│       ├── Constants.h
│       ├── RingBuffer.h
│       ├── LockFreeQueue.h
│       └── DSPMath.h
├── resources/
│   ├── presets/
│   │   └── default.xml
│   └── graphics/
│       └── logo.png
└── tests/
    ├── CMakeLists.txt
    ├── FFTAnalyzerTests.cpp
    ├── MoodClassifierTests.cpp
    └── ProtocolTests.cpp
```

## Development Environment

### Required Tools

| Tool | Version | Purpose |
|------|---------|---------|
| CMake | 3.22+ | Build system |
| Clang/GCC | C++17 | Compiler |
| Git | Latest | Version control |
| Ninja | Latest | Fast builds (optional) |

### Platform-Specific

#### macOS

```bash
# Install Xcode command line tools
xcode-select --install

# Install dependencies via Homebrew
brew install cmake ninja

# Build
mkdir build && cd build
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
ninja
```

#### Windows

```powershell
# Visual Studio 2022 with C++ workload required

# Build
mkdir build && cd build
cmake -G "Visual Studio 17 2022" -A x64 ..
cmake --build . --config Release
```

#### Linux

```bash
# Install dependencies (Ubuntu/Debian)
sudo apt install build-essential cmake ninja-build \
    libasound2-dev libjack-jackd2-dev \
    libfreetype6-dev libx11-dev libxcomposite-dev \
    libxcursor-dev libxext-dev libxinerama-dev \
    libxrandr-dev libxrender-dev libgl1-mesa-dev

# Build
mkdir build && cd build
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
ninja
```

## Testing Framework

### Catch2

```cmake
# In tests/CMakeLists.txt
Include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.4.0
)
FetchContent_MakeAvailable(Catch2)

add_executable(LuminaMixTests
    FFTAnalyzerTests.cpp
    MoodClassifierTests.cpp
)

target_link_libraries(LuminaMixTests PRIVATE Catch2::Catch2WithMain)
```

### Test Example

```cpp
#include <catch2/catch_test_macros.hpp>
#include "analysis/MoodClassifier.h"

TEST_CASE("Mood classifier quadrant detection", "[mood]") {
    MoodClassifier classifier;

    SECTION("High energy, positive valence -> Euphoric") {
        FeatureVector features;
        features.rmsNormalized = 0.8f;
        features.bpm = 128.0f;
        features.spectralCentroid = 0.7f;
        features.modeRatio = 0.9f;  // Major

        auto mood = classifier.classify(features);

        REQUIRE(mood.quadrant == MoodQuadrant::Euphoric);
        REQUIRE(mood.arousal > 0.5f);
        REQUIRE(mood.valence > 0.5f);
    }
}
```

## Performance Targets

| Metric | Target | Measurement |
|--------|--------|-------------|
| Audio latency | < 10ms | DAW reported latency |
| Analysis latency | < 30ms | Audio-to-output total |
| CPU usage | < 5% | Single core @ 44.1kHz |
| Memory usage | < 100MB | Peak allocation |
| Network output rate | 40 Hz | Protocol frame rate |

### Profiling Tools

- **macOS**: Instruments (Time Profiler, Allocations)
- **Windows**: Visual Studio Profiler, VTune
- **Linux**: perf, Valgrind, Tracy

## Version Control

### Git Workflow

```bash
main          # Stable releases
├── develop   # Integration branch
│   ├── feature/stem-mode
│   ├── feature/osc-output
│   └── bugfix/transient-detection
└── release/1.0
```

### Submodules

```bash
# Initialize submodules
git submodule add https://github.com/juce-framework/JUCE.git external/JUCE
git submodule add https://bitbucket.org/jpommier/pffft.git external/pffft
git submodule add https://github.com/RossBencworksina/oscpack.git external/oscpack

# Clone with submodules
git clone --recursive <repo-url>

# Update submodules
git submodule update --init --recursive
```

## Continuous Integration

### GitHub Actions

```yaml
# .github/workflows/build.yml
name: Build

on: [push, pull_request]

jobs:
  build:
    strategy:
      matrix:
        os: [ubuntu-latest, macos-latest, windows-latest]

    runs-on: ${{ matrix.os }}

    steps:
    - uses: actions/checkout@v4
      with:
        submodules: recursive

    - name: Install Linux dependencies
      if: runner.os == 'Linux'
      run: |
        sudo apt update
        sudo apt install -y libasound2-dev libjack-jackd2-dev \
          libfreetype6-dev libx11-dev libxcomposite-dev \
          libxcursor-dev libxext-dev libxinerama-dev \
          libxrandr-dev libxrender-dev libgl1-mesa-dev

    - name: Configure
      run: cmake -B build -DCMAKE_BUILD_TYPE=Release

    - name: Build
      run: cmake --build build --config Release

    - name: Test
      run: ctest --test-dir build -C Release
```

## Licensing Considerations

| Component | License | Commercial OK? |
|-----------|---------|----------------|
| JUCE | GPLv3 / Commercial | Yes (with license) |
| pffft | BSD-like | Yes |
| oscpack | MIT | Yes |
| Catch2 | BSL-1.0 | Yes |

**Recommendation**: Purchase JUCE commercial license for closed-source distribution, or release under GPLv3.
