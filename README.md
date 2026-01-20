# LuminaMix - Audio-Reactive Stage Lighting VST Plugin

## Project Overview

LuminaMix is a VST3/AU plugin designed for live performance environments (music bands and DJs) that analyzes audio in real-time and generates intelligent lighting control signals. The plugin automatically detects musical mood, energy, and rhythmic elements using DSP algorithms, translating them into control data for stage lighting systems.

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

## License

TBD

## Project Status

**Phase**: Specification and Design
