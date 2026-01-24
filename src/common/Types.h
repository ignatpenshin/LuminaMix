#pragma once

#include <array>
#include <cstdint>
#include <atomic>

namespace LuminaMix {

// Forward declarations
struct FeatureVector;
struct MoodState;
struct LightingParams;

//==============================================================================
// Operating Modes
//==============================================================================

enum class OperatingMode {
    MasterBus,  // Single stereo input analyzing complete mix
    STEM        // Multiple sidechain inputs for isolated analysis
};

//==============================================================================
// Mood Quadrants (Russell's Circumplex Model)
//==============================================================================

enum class MoodQuadrant {
    Euphoric,    // High arousal, high valence (energetic, happy)
    Aggressive,  // High arousal, low valence (intense, dark)
    Chill,       // Low arousal, high valence (relaxed, peaceful)
    Melancholic  // Low arousal, low valence (sad, cold)
};

//==============================================================================
// Feature Vector - Output from audio analysis
//==============================================================================

struct FeatureVector {
    // Frequency band energies (8 bands: sub-bass to ultra-high)
    std::array<float, 8> bandEnergy{};

    // Spectral features
    float spectralCentroid = 0.0f;    // "Brightness" 0-1 normalized
    float spectralFlux = 0.0f;        // Change rate 0-1
    float spectralFlatness = 0.0f;    // Tonality vs noise 0-1
    float spectralRolloff = 0.0f;     // 85% energy frequency

    // Envelope
    float rmsLevel = 0.0f;            // RMS level in dB
    float rmsNormalized = 0.0f;       // RMS 0-1 normalized
    float peakLevel = 0.0f;           // Peak level in dB

    // Transient detection
    bool transientDetected = false;
    float transientStrength = 0.0f;   // 0-1 velocity

    // Tempo tracking
    float bpm = 120.0f;               // Current BPM estimate
    float bpmConfidence = 0.0f;       // 0-1 confidence in BPM
    float beatPhase = 0.0f;           // 0-1 phase within beat
    float barPhase = 0.0f;            // 0-1 phase within bar (4 beats)
    bool beatDetected = false;
    bool downbeatDetected = false;

    // Harmonic analysis
    std::array<float, 12> chroma{};   // Pitch class energy (C, C#, D, ..., B)
    int detectedKey = 0;              // 0-11 (C to B)
    bool isMajorKey = true;           // Major vs minor
    float keyConfidence = 0.0f;       // 0-1 confidence
    float modeRatio = 0.5f;           // 0=minor, 1=major
    float dissonanceLevel = 0.0f;     // 0-1 roughness

    // High-frequency content (for percussive detection)
    float highFreqContent = 0.0f;
};

//==============================================================================
// Mood State - Output from mood classification
//==============================================================================

struct MoodState {
    float arousal = 0.5f;             // 0-1: Low to high energy
    float valence = 0.5f;             // 0-1: Negative to positive
    MoodQuadrant quadrant = MoodQuadrant::Chill;
    float confidence = 0.0f;          // 0-1 detection confidence
    float transitionProgress = 1.0f;  // 0-1 crossfade between states

    // Event detection
    bool buildUpDetected = false;
    float buildUpProgress = 0.0f;     // 0-1 build-up intensity
    bool dropDetected = false;
};

//==============================================================================
// Color Types
//==============================================================================

struct HSV {
    float h = 0.0f;   // Hue: 0-360 degrees
    float s = 0.0f;   // Saturation: 0-1
    float v = 0.0f;   // Value/Brightness: 0-1
};

struct RGB {
    float r = 0.0f;   // Red: 0-1
    float g = 0.0f;   // Green: 0-1
    float b = 0.0f;   // Blue: 0-1
};

//==============================================================================
// Lighting Parameters - Output for lighting control
//==============================================================================

struct LightingParams {
    // Primary color
    HSV colorHSV;
    RGB colorRGB;

    // Secondary color (for effects)
    HSV secondaryColorHSV;
    RGB secondaryColorRGB;

    // Intensity
    float intensity = 0.0f;           // 0-1 global dimmer

    // Movement
    float movementSpeed = 0.0f;       // 0-1 pan/tilt speed
    float panPosition = 0.5f;         // 0-1 pan position
    float tiltPosition = 0.5f;        // 0-1 tilt position

    // Effects
    float strobeRate = 0.0f;          // 0-1: 0=off, 1=max
    bool strobeTriggered = false;
    float strobeIntensity = 0.0f;
    float effectRate = 0.0f;          // General effect speed
    float fogIntensity = 0.0f;        // Fog/haze level
    bool fogBurst = false;            // Trigger fog burst

    // Triggers (for momentary events)
    bool beatTrigger = false;
    bool downbeatTrigger = false;
    bool transientTrigger = false;
    bool kickTrigger = false;
    bool snareTrigger = false;
    bool dropTrigger = false;

    // Trigger velocities (when trigger is true)
    float beatVelocity = 0.0f;
    float transientVelocity = 0.0f;
    float kickVelocity = 0.0f;
    float snareVelocity = 0.0f;

    // Build-up progress (0-1 during build-up sequences)
    float buildUpProgress = 0.0f;

    // Color override (for special events like drops)
    bool useColorOverride = false;
    HSV colorOverride;
    float colorOverrideDuration = 0.0f;
};

//==============================================================================
// STEM Configuration
//==============================================================================

enum class StemType {
    Kick,
    Snare,
    Bass,
    Vocals,
    Synth,
    Master
};

struct StemConfig {
    StemType type = StemType::Master;
    bool active = false;
    float level = 1.0f;               // Input gain 0-2
    float threshold = 0.3f;           // Trigger threshold
};

//==============================================================================
// Analysis Frame (cache-friendly layout for real-time processing)
//==============================================================================

struct alignas(64) AnalysisFrame {
    alignas(32) float bandEnergy[8];
    alignas(32) float chroma[12];
    float centroid;
    float flux;
    float rms;
    float bpm;
    float phase;
    uint32_t onsetFlags;
    float padding[2];  // Pad to 64 bytes
};

//==============================================================================
// Atomic State (for thread-safe communication)
//==============================================================================

struct AtomicMoodState {
    std::atomic<float> arousal{0.5f};
    std::atomic<float> valence{0.5f};
    std::atomic<int> quadrant{static_cast<int>(MoodQuadrant::Chill)};
    std::atomic<float> confidence{0.0f};
    std::atomic<bool> dropDetected{false};
    std::atomic<float> buildUpProgress{0.0f};
};

//==============================================================================
// Utility Functions
//==============================================================================

inline RGB hsvToRgb(const HSV& hsv) {
    RGB rgb;
    float h = hsv.h;
    float s = hsv.s;
    float v = hsv.v;

    if (s <= 0.0f) {
        rgb.r = rgb.g = rgb.b = v;
        return rgb;
    }

    while (h >= 360.0f) h -= 360.0f;
    while (h < 0.0f) h += 360.0f;

    h /= 60.0f;
    int i = static_cast<int>(h);
    float f = h - i;
    float p = v * (1.0f - s);
    float q = v * (1.0f - (s * f));
    float t = v * (1.0f - (s * (1.0f - f)));

    switch (i) {
        case 0: rgb.r = v; rgb.g = t; rgb.b = p; break;
        case 1: rgb.r = q; rgb.g = v; rgb.b = p; break;
        case 2: rgb.r = p; rgb.g = v; rgb.b = t; break;
        case 3: rgb.r = p; rgb.g = q; rgb.b = v; break;
        case 4: rgb.r = t; rgb.g = p; rgb.b = v; break;
        default: rgb.r = v; rgb.g = p; rgb.b = q; break;
    }

    return rgb;
}

inline const char* moodQuadrantToString(MoodQuadrant q) {
    switch (q) {
        case MoodQuadrant::Euphoric: return "euphoric";
        case MoodQuadrant::Aggressive: return "aggressive";
        case MoodQuadrant::Chill: return "chill";
        case MoodQuadrant::Melancholic: return "melancholic";
    }
    return "unknown";
}

} // namespace LuminaMix
