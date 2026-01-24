#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace LuminaMix {
namespace DSPConstants {

//==============================================================================
// FFT Configuration
//==============================================================================

constexpr int FFT_SIZE = 4096;
constexpr int HOP_SIZE = 1024;                        // 75% overlap
constexpr float WINDOW_CORRECTION = 2.0f;             // Hann window amplitude correction
constexpr int NUM_BANDS = 8;

//==============================================================================
// Sample Rate (normalized internally)
//==============================================================================

constexpr float DEFAULT_SAMPLE_RATE = 44100.0f;
constexpr float FREQ_RESOLUTION = DEFAULT_SAMPLE_RATE / FFT_SIZE;  // ~10.77 Hz
constexpr float TIME_RESOLUTION_MS = (HOP_SIZE / DEFAULT_SAMPLE_RATE) * 1000.0f;  // ~23.2 ms

//==============================================================================
// Frequency Band Definitions
// Band ranges for 4096 FFT @ 44.1kHz
//==============================================================================

struct BandDefinition {
    int binStart;
    int binEnd;
    float freqLow;
    float freqHigh;
    const char* name;
};

// Bin = freq * FFT_SIZE / SAMPLE_RATE
constexpr std::array<BandDefinition, NUM_BANDS> BAND_DEFINITIONS = {{
    { 2,    6,    20.0f,    60.0f,   "Sub-Bass" },      // Kick fundamental, sub bass
    { 6,    23,   60.0f,    250.0f,  "Bass" },          // Bass guitar, kick body
    { 23,   46,   250.0f,   500.0f,  "Low-Mid" },       // Snare body, vocals warmth
    { 46,   185,  500.0f,   2000.0f, "Mid" },           // Vocals, guitars, keys
    { 185,  371,  2000.0f,  4000.0f, "Upper-Mid" },     // Vocal presence, snare crack
    { 371,  557,  4000.0f,  6000.0f, "Presence" },      // Clarity, definition
    { 557,  1114, 6000.0f,  12000.0f, "Brilliance" },   // Air, cymbals
    { 1114, 1856, 12000.0f, 20000.0f, "Ultra-High" }    // Sparkle, harmonics
}};

// A-weighting approximation coefficients
constexpr std::array<float, NUM_BANDS> A_WEIGHT_COEFFICIENTS = {
    0.2f, 0.5f, 0.8f, 1.0f, 1.2f, 1.1f, 0.9f, 0.7f
};

//==============================================================================
// Envelope Follower
//==============================================================================

constexpr float ATTACK_MS = 5.0f;
constexpr float RELEASE_MS = 100.0f;

//==============================================================================
// Onset/Transient Detection
//==============================================================================

constexpr int ONSET_MEDIAN_WINDOW = 15;
constexpr float ONSET_THRESHOLD_MULTIPLIER = 2.0f;
constexpr float ONSET_MIN_INTERVAL_MS = 50.0f;

//==============================================================================
// BPM Tracking
//==============================================================================

constexpr float BPM_MIN = 60.0f;
constexpr float BPM_MAX = 200.0f;
constexpr float BPM_SMOOTHING = 0.9f;
constexpr int BPM_HISTORY_SIZE = 16;                   // For stability calculation

//==============================================================================
// Spectral Features
//==============================================================================

constexpr float SPECTRAL_FLUX_THRESHOLD = 0.1f;
constexpr float CENTROID_SMOOTHING = 0.8f;
constexpr float SPECTRAL_ROLLOFF_THRESHOLD = 0.85f;    // 85% energy threshold

//==============================================================================
// Harmonic Analysis
//==============================================================================

constexpr float PITCH_MIN_FREQ = 80.0f;                // ~E2
constexpr float PITCH_MAX_FREQ = 1000.0f;              // ~B5
constexpr float REFERENCE_FREQ = 440.0f;               // A4

// Krumhansl-Kessler key profiles
constexpr std::array<float, 12> MAJOR_KEY_PROFILE = {
    6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f,
    2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f
};

constexpr std::array<float, 12> MINOR_KEY_PROFILE = {
    6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f,
    2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f
};

//==============================================================================
// Numerical Constants
//==============================================================================

constexpr float EPSILON = 1e-10f;
constexpr float DB_FLOOR = -96.0f;
constexpr float DB_CEILING = 0.0f;

//==============================================================================
// Output Rate
//==============================================================================

constexpr float OUTPUT_RATE_HZ = 40.0f;                // 40 Hz output for DMX compatibility
constexpr float OUTPUT_INTERVAL_MS = 1000.0f / OUTPUT_RATE_HZ;  // 25ms

//==============================================================================
// Mood Detection
//==============================================================================

namespace MoodWeights {
    // Arousal weights
    constexpr float ENERGY_WEIGHT = 0.30f;
    constexpr float TEMPO_WEIGHT = 0.25f;
    constexpr float FLUX_WEIGHT = 0.20f;
    constexpr float HFC_WEIGHT = 0.15f;
    constexpr float DENSITY_WEIGHT = 0.10f;

    // Valence weights
    constexpr float MODE_WEIGHT = 0.35f;
    constexpr float BRIGHTNESS_WEIGHT = 0.25f;
    constexpr float HARMONY_WEIGHT = 0.20f;
    constexpr float REGISTER_WEIGHT = 0.10f;
    constexpr float STABILITY_WEIGHT = 0.10f;
}

namespace MoodTransitions {
    constexpr float SAME_QUADRANT_BARS = 2.0f;
    constexpr float ADJACENT_QUADRANT_BARS = 6.0f;
    constexpr float OPPOSITE_QUADRANT_BARS = 12.0f;
}

//==============================================================================
// Protocol Constants
//==============================================================================

namespace MIDI {
    constexpr int MASTER_CHANNEL = 7;
    constexpr int MOOD_CHANNEL = 8;
    constexpr int BANDS_CHANNEL = 9;
    constexpr int TRIGGERS_CHANNEL = 11;
    constexpr int CLOCK_CHANNEL = 15;
    constexpr int PPQN = 24;                           // Pulses per quarter note

    // Trigger notes
    constexpr int NOTE_BEAT = 60;                      // C3
    constexpr int NOTE_DOWNBEAT = 62;                  // D3
    constexpr int NOTE_TRANSIENT = 64;                 // E3
    constexpr int NOTE_KICK = 65;                      // F3
    constexpr int NOTE_SNARE = 67;                     // G3
    constexpr int NOTE_DROP = 69;                      // A3
    constexpr int NOTE_BUILDUP = 71;                   // B3
}

namespace ArtNet {
    constexpr int PORT = 6454;
    constexpr uint16_t OPCODE_DMX = 0x5000;
    constexpr uint16_t PROTOCOL_VERSION = 14;
    constexpr int MAX_UNIVERSE_CHANNELS = 512;
    constexpr int HEADER_SIZE = 18;
}

namespace sACN {
    constexpr int PORT = 5568;
    constexpr uint8_t DEFAULT_PRIORITY = 100;
    constexpr uint32_t MULTICAST_BASE = 0xEFFF0000;    // 239.255.0.0
}

namespace OSC {
    constexpr int DEFAULT_PORT = 8000;
    constexpr const char* NAMESPACE_ROOT = "/lumina";
}

//==============================================================================
// Utility Functions
//==============================================================================

inline float dbToLinear(float db) {
    return std::pow(10.0f, db / 20.0f);
}

inline float linearToDb(float linear) {
    return 20.0f * std::log10(std::max(linear, EPSILON));
}

inline float midiToFreq(float midiNote) {
    return REFERENCE_FREQ * std::pow(2.0f, (midiNote - 69.0f) / 12.0f);
}

inline float freqToMidi(float freq) {
    return 12.0f * std::log2(freq / REFERENCE_FREQ) + 69.0f;
}

inline float normalize(float value, float min, float max) {
    return std::clamp((value - min) / (max - min), 0.0f, 1.0f);
}

inline float lerp(float a, float b, float t) {
    return a + t * (b - a);
}

inline float computeAttackCoeff(float attackMs, float sampleRate) {
    return 1.0f - std::exp(-2.2f / (attackMs * sampleRate / 1000.0f));
}

inline float computeReleaseCoeff(float releaseMs, float sampleRate) {
    return 1.0f - std::exp(-2.2f / (releaseMs * sampleRate / 1000.0f));
}

} // namespace DSPConstants
} // namespace LuminaMix
