# System Architecture

## High-Level Overview

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                           LuminaMix VST Plugin                              │
│                                                                             │
│  ┌──────────────┐    ┌──────────────────┐    ┌────────────────────────┐    │
│  │              │    │                  │    │                        │    │
│  │  Audio Input │───▶│  Analysis Engine │───▶│  Parameter Generator   │    │
│  │  Router      │    │                  │    │                        │    │
│  │              │    │                  │    │                        │    │
│  └──────────────┘    └──────────────────┘    └───────────┬────────────┘    │
│         ▲                                                 │                 │
│         │                                                 ▼                 │
│  ┌──────┴───────┐                           ┌────────────────────────┐     │
│  │ Mode Switch  │                           │    Mood Classifier     │     │
│  │ Master/STEM  │                           │                        │     │
│  └──────────────┘                           └───────────┬────────────┘     │
│                                                         │                  │
│                                                         ▼                  │
│                                            ┌────────────────────────┐      │
│                                            │    Output Router       │      │
│                                            │  ┌────┬────┬────┬────┐ │      │
│                                            │  │MIDI│ANet│OSC │sACN│ │      │
│                                            │  └────┴────┴────┴────┘ │      │
│                                            └────────────────────────┘      │
└─────────────────────────────────────────────────────────────────────────────┘
```

## Operating Modes

### Mode 1: Master Bus

Single stereo input analyzing the complete mix.

```
Stereo In (L/R)
      │
      ▼
┌─────────────────┐
│ Input Gain/     │
│ Normalization   │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Analysis        │
│ Splitter        │
└────────┬────────┘
         │
    ┌────┴────┬─────────┬─────────┬──────────┐
    ▼         ▼         ▼         ▼          ▼
┌───────┐ ┌───────┐ ┌───────┐ ┌───────┐ ┌───────┐
│  FFT  │ │ Trans │ │  RMS  │ │ BPM   │ │Harmonic│
│       │ │ Detect│ │ Env   │ │ Track │ │Analysis│
└───┬───┘ └───┬───┘ └───┬───┘ └───┬───┘ └───┬───┘
    │         │         │         │         │
    └─────────┴─────────┴────┬────┴─────────┘
                             │
                             ▼
                    ┌─────────────────┐
                    │ Feature Vector  │
                    │ Aggregator      │
                    └─────────────────┘
```

### Mode 2: STEM

Multiple sidechain inputs for isolated analysis.

```
┌─────────────────────────────────────────────────────────┐
│                    STEM Input Matrix                    │
├──────────┬──────────┬──────────┬──────────┬────────────┤
│ Input 1  │ Input 2  │ Input 3  │ Input 4  │ Input 5    │
│ KICK     │ SNARE    │ BASS     │ VOCALS   │ SYNTH/KEYS │
├──────────┼──────────┼──────────┼──────────┼────────────┤
│ Envelope │ Envelope │ Envelope │ Envelope │ Envelope   │
│ Follower │ Follower │ Follower │ Follower │ Follower   │
├──────────┼──────────┼──────────┼──────────┼────────────┤
│ Transient│ Transient│ Pitch    │ Presence │ Spectral   │
│ Detector │ Detector │ Tracker  │ Detector │ Analysis   │
├──────────┼──────────┼──────────┼──────────┼────────────┤
│ Gate/    │ Gate/    │ Note     │ Phrase   │ Chord      │
│ Trigger  │ Trigger  │ Onset    │ Detector │ Detector   │
└──────────┴──────────┴──────────┴──────────┴────────────┘
         │          │          │          │          │
         └──────────┴──────────┴────┬─────┴──────────┘
                                    │
                                    ▼
                         ┌─────────────────────┐
                         │  STEM Mixer /       │
                         │  Priority Router    │
                         └─────────────────────┘
```

#### STEM Input Routing Table

| Input | Instrument | Primary Analysis | Lighting Target |
|-------|------------|------------------|-----------------|
| 1 | Kick | Transient + Envelope | Strobe, Wash Pulse |
| 2 | Snare/Clap | Transient + Envelope | Accent Burst, Blinder |
| 3 | Bass | Pitch + Envelope | Sub Fixtures, Floor Wash |
| 4 | Vocals | Presence + Envelope | Spot Intensity, Follow |
| 5 | Synth/Keys | Spectral + Chord | Color Sweep, Ambient |
| 6 | Master (optional) | Full Analysis | Global Intensity |

## Core Components

### 1. Audio Input Router

Handles mode switching and input normalization.

```cpp
struct AudioInputRouter {
    OperatingMode mode;          // MASTER_BUS or STEM
    float inputGain;             // -inf to +12dB
    bool autoGain;               // Adaptive normalization
    LoudnessHistory history;     // LUFS tracking for normalization

    // STEM mode specific
    int activeStems;             // Bitmask of active inputs
    StemConfig stemConfig[6];    // Per-stem configuration
};
```

### 2. Analysis Engine

Central DSP processing unit (see [DSP Analysis](dsp-analysis.md) for details).

```cpp
struct AnalysisEngine {
    FFTProcessor fft;
    TransientDetector transients;
    EnvelopeFollower envelope;
    BPMTracker bpm;
    HarmonicAnalyzer harmonics;
    SpectralAnalyzer spectral;

    FeatureVector process(AudioBuffer& buffer);
};
```

### 3. Mood Classifier

Maps audio features to psychological dimensions (see [Mood Detection](mood-detection.md)).

```cpp
struct MoodClassifier {
    ArousalValenceModel avModel;
    MoodState currentMood;
    MoodState targetMood;
    float transitionRate;        // Bars for mood transition

    MoodState classify(FeatureVector& features);
};
```

### 4. Parameter Generator

Converts mood and analysis data into control parameters.

```cpp
struct ParameterGenerator {
    // Continuous parameters (0.0 - 1.0)
    float intensity;
    float colorTemperature;
    float movementSpeed;
    float effectRate;

    // Trigger parameters (boolean + velocity)
    Trigger strobeTrigger;
    Trigger accentTrigger;
    Trigger dropTrigger;

    // Positional parameters
    float panPosition;
    float tiltPosition;

    void update(MoodState& mood, FeatureVector& features);
};
```

### 5. Output Router

Protocol-agnostic output system (see [Protocols](protocols.md)).

```cpp
struct OutputRouter {
    MIDIOutput midi;
    ArtNetOutput artnet;
    OSCOutput osc;
    sACNOutput sacn;

    ProtocolMapping mapping;     // Parameter to protocol mapping

    void send(ParameterGenerator& params);
};
```

## Processing Pipeline

### Sample-Accurate Timing

```
Audio Thread (Real-time)
│
├── Block Size: 64-2048 samples (configurable)
├── Sample Rate: 44.1kHz - 192kHz
│
▼
┌─────────────────────────────────────┐
│ Per-Block Processing                │
│ ├── Envelope Follower (per sample)  │
│ ├── Transient Detection (per sample)│
│ └── Block accumulation for FFT      │
└─────────────────────────────────────┘
│
▼
┌─────────────────────────────────────┐
│ Per-FFT-Frame Processing            │
│ ├── FFT Analysis (every N samples)  │
│ ├── Spectral Feature Extraction     │
│ └── BPM Update                      │
└─────────────────────────────────────┘
│
▼
┌─────────────────────────────────────┐
│ Control Rate Processing             │
│ ├── Mood Classification             │
│ ├── Parameter Smoothing             │
│ └── Output Generation               │
└─────────────────────────────────────┘
```

### Latency Management

| Component | Typical Latency | Maximum Latency |
|-----------|-----------------|-----------------|
| Audio Input Buffer | 1-5 ms | 10 ms |
| FFT Analysis | 5-20 ms | 50 ms |
| Lookahead Buffer | 10-20 ms | 30 ms |
| Network Output | 1-5 ms | 20 ms |
| **Total Pipeline** | **17-50 ms** | **110 ms** |

Target: Sub-30ms total latency for perceptually instant response.

### Predictive Algorithms

To compensate for latency, implement:

1. **Beat Prediction**: Use BPM tracking to predict next beat timing
2. **Transient Lookahead**: Small lookahead buffer for attack detection
3. **Trend Extrapolation**: Project envelope trajectories

```cpp
struct PredictiveEngine {
    float lookaheadMs = 15.0f;
    BeatPredictor beatPredictor;
    TrendExtrapolator trendExtrapolator;

    float predictValue(float currentValue, float targetTime);
    BeatEvent predictNextBeat();
};
```

## Thread Architecture

```
┌─────────────────────────────────────────────────────────┐
│                    Thread Model                         │
├─────────────────────────────────────────────────────────┤
│                                                         │
│  ┌─────────────┐     Lock-Free      ┌──────────────┐   │
│  │   Audio     │ ═══════════════════▶│   Analysis   │   │
│  │   Thread    │      Ring Buffer   │   Thread     │   │
│  │  (Real-time)│                    │  (High Pri)  │   │
│  └─────────────┘                    └──────┬───────┘   │
│                                            │           │
│                                    Atomic Variables    │
│                                            │           │
│                                            ▼           │
│  ┌─────────────┐                    ┌──────────────┐   │
│  │    GUI      │◀═══════════════════│   Output     │   │
│  │   Thread    │   Message Queue    │   Thread     │   │
│  │  (Low Pri)  │                    │  (Med Pri)   │   │
│  └─────────────┘                    └──────────────┘   │
│                                                         │
└─────────────────────────────────────────────────────────┘
```

### Thread Responsibilities

| Thread | Priority | Responsibility |
|--------|----------|----------------|
| Audio | Real-time | Buffer processing, envelope following |
| Analysis | High | FFT, feature extraction, mood classification |
| Output | Medium | Protocol encoding, network transmission |
| GUI | Low | Visualization, parameter updates |

## Data Flow Summary

```
Audio Samples
    │
    ▼
┌─────────────────────────────────┐
│ Feature Vector                  │
│ ├── bandEnergy[8]              │
│ ├── spectralCentroid           │
│ ├── spectralFlux               │
│ ├── rmsLevel                   │
│ ├── transientProbability       │
│ ├── bpm                        │
│ ├── beatPhase                  │
│ ├── harmonicComplexity         │
│ └── dissonanceLevel            │
└─────────────────────────────────┘
    │
    ▼
┌─────────────────────────────────┐
│ Mood State                      │
│ ├── arousal (0.0 - 1.0)        │
│ ├── valence (0.0 - 1.0)        │
│ ├── quadrant (enum)            │
│ └── confidence (0.0 - 1.0)     │
└─────────────────────────────────┘
    │
    ▼
┌─────────────────────────────────┐
│ Lighting Parameters             │
│ ├── intensity                  │
│ ├── colorHSV                   │
│ ├── movement                   │
│ ├── triggers[]                 │
│ └── positions[]                │
└─────────────────────────────────┘
    │
    ▼
Protocol Output (MIDI/Art-Net/OSC/sACN)
```
