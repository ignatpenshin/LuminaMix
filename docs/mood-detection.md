# Mood Detection Engine Specification

## Psychological Model Foundation

LuminaMix uses a dimensional model of emotion based on Russell's Circumplex Model, mapping audio features to a two-dimensional arousal-valence space without machine learning dependencies.

## Arousal-Valence Model

### Dimensions

```
                    High Arousal (1.0)
                          │
                          │
        AGGRESSIVE        │        EUPHORIC
        (Intense,         │        (Energetic,
         Angry,           │         Happy,
         Powerful)        │         Excited)
                          │
                          │
Low Valence (0.0) ────────┼──────── High Valence (1.0)
                          │
                          │
        MELANCHOLIC       │        CHILL
        (Sad,             │        (Relaxed,
         Dark,            │         Peaceful,
         Tense)           │         Content)
                          │
                          │
                    Low Arousal (0.0)
```

### Quadrant Definitions

| Quadrant | Arousal | Valence | Characteristics | Lighting Style |
|----------|---------|---------|-----------------|----------------|
| Euphoric | High | High | Energetic, bright, major keys, fast tempo | Bright colors, fast movement, strobes |
| Aggressive | High | Low | Intense, dark, dissonant, driving | Red/orange, sharp movements, blinders |
| Chill | Low | High | Relaxed, warm, gentle | Warm colors, slow fades, ambient |
| Melancholic | Low | Low | Sad, cold, sparse | Cool colors, minimal movement, dim |

## Feature-to-Dimension Mapping

### Arousal Calculation

Arousal correlates with energy, tempo, and spectral characteristics.

```
A_energy = normalize(rms, -40dB, -6dB)           // Overall loudness
A_tempo = normalize(bpm, 60, 180)                 // Tempo contribution
A_flux = normalize(spectralFlux, 0, threshold)    // Spectral change rate
A_hfc = normalize(highFreqContent, 0, threshold)  // High frequency energy
A_density = transientDensity / maxDensity         // Rhythmic density

Arousal = w1*A_energy + w2*A_tempo + w3*A_flux + w4*A_hfc + w5*A_density

Default weights:
    w1 = 0.30  (energy)
    w2 = 0.25  (tempo)
    w3 = 0.20  (flux)
    w4 = 0.15  (high freq)
    w5 = 0.10  (density)
```

### Valence Calculation

Valence correlates with tonality, brightness, and harmonic content.

```
V_mode = majorMinorRatio                          // Major (1) vs Minor (0)
V_brightness = normalize(spectralCentroid)        // Spectral brightness
V_harmony = 1 - dissonanceLevel                   // Consonance
V_register = normalize(avgPitch, low, high)       // Pitch register
V_stability = tempoStability                      // Rhythmic regularity

Valence = w1*V_mode + w2*V_brightness + w3*V_harmony + w4*V_register + w5*V_stability

Default weights:
    w1 = 0.35  (mode)
    w2 = 0.25  (brightness)
    w3 = 0.20  (harmony)
    w4 = 0.10  (register)
    w5 = 0.10  (stability)
```

### Normalization Function

```cpp
float normalize(float value, float min, float max) {
    return clamp((value - min) / (max - min), 0.0f, 1.0f);
}
```

## Major/Minor Mode Detection

### Krumhansl-Schmuckler Key-Finding Algorithm

```cpp
// Key profiles (Krumhansl-Kessler coefficients)
const float majorProfile[12] = {
    6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
    2.52, 5.19, 2.39, 3.66, 2.29, 2.88
};

const float minorProfile[12] = {
    6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
    2.54, 4.75, 3.98, 2.69, 3.34, 3.17
};

struct KeyResult {
    int key;           // 0-11 (C, C#, D, ... B)
    bool isMajor;
    float correlation;
};

KeyResult detectKey(const float chroma[12]) {
    float bestCorr = -1;
    int bestKey = 0;
    bool bestMajor = true;

    for (int shift = 0; shift < 12; shift++) {
        // Rotate chroma to test each key
        float rotatedChroma[12];
        for (int i = 0; i < 12; i++) {
            rotatedChroma[i] = chroma[(i + shift) % 12];
        }

        // Test major
        float corrMajor = pearsonCorrelation(rotatedChroma, majorProfile, 12);
        if (corrMajor > bestCorr) {
            bestCorr = corrMajor;
            bestKey = shift;
            bestMajor = true;
        }

        // Test minor
        float corrMinor = pearsonCorrelation(rotatedChroma, minorProfile, 12);
        if (corrMinor > bestCorr) {
            bestCorr = corrMinor;
            bestKey = shift;
            bestMajor = false;
        }
    }

    return {bestKey, bestMajor, bestCorr};
}
```

### Simplified Mode Ratio

For faster processing, use heuristic based on 3rd scale degree:

```cpp
float computeModeRatio(const float chroma[12], int rootNote) {
    int major3rd = (rootNote + 4) % 12;
    int minor3rd = (rootNote + 3) % 12;

    float majorEnergy = chroma[major3rd];
    float minorEnergy = chroma[minor3rd];

    // Returns 0-1: 0 = minor, 1 = major
    return majorEnergy / (majorEnergy + minorEnergy + EPSILON);
}
```

## Mood State Machine

### State Transitions

```
┌─────────────────────────────────────────────────────────┐
│                   Mood State Machine                    │
├─────────────────────────────────────────────────────────┤
│                                                         │
│    ┌───────────┐         ┌───────────┐                 │
│    │ EUPHORIC  │◄───────►│AGGRESSIVE │                 │
│    └─────┬─────┘         └─────┬─────┘                 │
│          │                     │                        │
│          │    Cross-Fade       │                        │
│          │    Transitions      │                        │
│          │                     │                        │
│    ┌─────▼─────┐         ┌─────▼─────┐                 │
│    │   CHILL   │◄───────►│MELANCHOLIC│                 │
│    └───────────┘         └───────────┘                 │
│                                                         │
└─────────────────────────────────────────────────────────┘
```

### Transition Logic

```cpp
struct MoodState {
    float arousal;
    float valence;
    MoodQuadrant quadrant;
    float confidence;
    float transitionProgress;  // 0-1 for crossfade
};

class MoodStateMachine {
    MoodState current;
    MoodState target;
    float transitionRate;      // Bars to complete transition

    void update(float newArousal, float newValence, float barsElapsed) {
        // Update target
        target.arousal = newArousal;
        target.valence = newValence;
        target.quadrant = getQuadrant(newArousal, newValence);

        // Check if quadrant changed
        if (target.quadrant != current.quadrant) {
            // Start transition
            transitionProgress = 0;
        }

        // Smooth transition
        float transitionStep = barsElapsed / transitionRate;
        transitionProgress = min(1.0f, transitionProgress + transitionStep);

        // Interpolate
        current.arousal = lerp(current.arousal, target.arousal, transitionStep);
        current.valence = lerp(current.valence, target.valence, transitionStep);

        // Update quadrant when transition complete
        if (transitionProgress >= 1.0f) {
            current.quadrant = target.quadrant;
        }
    }

    MoodQuadrant getQuadrant(float a, float v) {
        if (a >= 0.5f && v >= 0.5f) return EUPHORIC;
        if (a >= 0.5f && v < 0.5f) return AGGRESSIVE;
        if (a < 0.5f && v >= 0.5f) return CHILL;
        return MELANCHOLIC;
    }
};
```

### Transition Timing

| Transition Type | Duration (Bars) | Use Case |
|-----------------|-----------------|----------|
| Same Quadrant | 1-2 | Subtle energy shifts |
| Adjacent Quadrant | 4-8 | Natural mood evolution |
| Opposite Quadrant | 8-16 | Dramatic mood change |
| Drop Detection | Instant | Build-up to drop |

## Confidence Estimation

```cpp
float computeConfidence(const FeatureVector& features, const MoodState& mood) {
    float c_energy = features.rmsStability;           // Consistent energy
    float c_tempo = features.bpmConfidence;           // Clear tempo
    float c_key = features.keyCorrelation;            // Clear tonality
    float c_extreme = 1 - (0.5f - abs(mood.arousal - 0.5f)) * 2;  // Away from center

    return (c_energy + c_tempo + c_key + c_extreme) / 4.0f;
}
```

## Mood-to-Lighting Mapping

### Quadrant Base Presets

```cpp
struct LightingPreset {
    HSV primaryColor;
    HSV secondaryColor;
    float intensity;
    float movementSpeed;
    float strobeRate;
    float fadeTime;
};

const LightingPreset QUADRANT_PRESETS[4] = {
    // EUPHORIC - Bright, warm, dynamic
    {
        .primaryColor = {45, 0.8, 1.0},      // Golden yellow
        .secondaryColor = {280, 0.7, 0.9},   // Magenta
        .intensity = 0.9,
        .movementSpeed = 0.8,
        .strobeRate = 0.5,
        .fadeTime = 0.1
    },
    // AGGRESSIVE - Dark, saturated, intense
    {
        .primaryColor = {0, 1.0, 1.0},       // Pure red
        .secondaryColor = {30, 1.0, 0.8},    // Deep orange
        .intensity = 1.0,
        .movementSpeed = 1.0,
        .strobeRate = 0.8,
        .fadeTime = 0.05
    },
    // CHILL - Soft, warm, slow
    {
        .primaryColor = {25, 0.6, 0.7},      // Warm amber
        .secondaryColor = {180, 0.4, 0.6},   // Soft cyan
        .intensity = 0.5,
        .movementSpeed = 0.2,
        .strobeRate = 0.0,
        .fadeTime = 1.0
    },
    // MELANCHOLIC - Cool, desaturated, minimal
    {
        .primaryColor = {220, 0.7, 0.6},     // Deep blue
        .secondaryColor = {270, 0.5, 0.5},   // Muted purple
        .intensity = 0.4,
        .movementSpeed = 0.1,
        .strobeRate = 0.0,
        .fadeTime = 2.0
    }
};
```

### Dynamic Parameter Modulation

```cpp
LightingParams computeLightingParams(const MoodState& mood, const FeatureVector& features) {
    // Get base preset with interpolation between quadrants
    LightingPreset base = interpolatePresets(
        QUADRANT_PRESETS,
        mood.arousal,
        mood.valence
    );

    LightingParams params;

    // Color - modulate by spectral centroid
    params.color = base.primaryColor;
    params.color.hue += (features.spectralCentroid - 0.5f) * 30;  // ±15° hue shift
    params.color.saturation *= (0.5f + features.spectralFlux);

    // Intensity - modulate by RMS
    params.intensity = base.intensity * features.rmsNormalized;

    // Movement - modulate by tempo
    params.movementSpeed = base.movementSpeed * (features.bpm / 120.0f);

    // Strobe - only on transients when arousal high
    if (features.transientDetected && mood.arousal > 0.6f) {
        params.strobeTriggered = true;
        params.strobeIntensity = features.transientStrength;
    }

    // Beat-sync modulation
    float beatPulse = computeBeatPulse(features.beatPhase);
    params.intensity *= (0.7f + 0.3f * beatPulse);

    return params;
}

float computeBeatPulse(float phase) {
    // Sharp attack, exponential decay
    // phase 0 = beat, phase 0.5 = offbeat
    return exp(-phase * 8);
}
```

## Special Event Detection

### Build-Up Detection

```cpp
struct BuildUpDetector {
    float energyHistory[64];     // ~8 bars at 8 frames/bar
    int historyIndex = 0;
    float buildUpProgress = 0;

    void update(float energy, float highFreqRatio) {
        energyHistory[historyIndex++ % 64] = energy;

        // Check for increasing trend
        float earlyAvg = average(energyHistory, 0, 32);
        float lateAvg = average(energyHistory, 32, 64);

        bool energyRising = lateAvg > earlyAvg * 1.2f;
        bool highFreqIncreasing = highFreqRatio > 0.6f;

        if (energyRising && highFreqIncreasing) {
            buildUpProgress = min(1.0f, buildUpProgress + 0.05f);
        } else {
            buildUpProgress = max(0.0f, buildUpProgress - 0.1f);
        }
    }

    bool isBuildUp() { return buildUpProgress > 0.7f; }
};
```

### Drop Detection

```cpp
struct DropDetector {
    float prevEnergy = 0;
    float prevBassEnergy = 0;
    bool dropDetected = false;
    int cooldownFrames = 0;

    void update(float energy, float bassEnergy) {
        if (cooldownFrames > 0) {
            cooldownFrames--;
            dropDetected = false;
            prevEnergy = energy;
            prevBassEnergy = bassEnergy;
            return;
        }

        // Drop = sudden bass increase after energy dip
        float energyRatio = energy / (prevEnergy + EPSILON);
        float bassRatio = bassEnergy / (prevBassEnergy + EPSILON);

        dropDetected = (bassRatio > 2.0f) && (energyRatio > 1.5f);

        if (dropDetected) {
            cooldownFrames = 32;  // ~4 bars cooldown
        }

        prevEnergy = energy;
        prevBassEnergy = bassEnergy;
    }
};
```

### Drop Response

```cpp
void handleDrop(LightingParams& params) {
    // Instant full intensity
    params.intensity = 1.0f;

    // Trigger all strobes
    params.strobeTriggered = true;
    params.strobeIntensity = 1.0f;

    // Flash to white then primary color
    params.colorOverride = {0, 0, 1.0};  // White
    params.colorOverrideDuration = 0.1f; // 100ms

    // Trigger fog burst if available
    params.fogBurst = true;
}
```

## Calibration Parameters

```cpp
struct MoodCalibration {
    // Arousal weights
    float energyWeight = 0.30f;
    float tempoWeight = 0.25f;
    float fluxWeight = 0.20f;
    float hfcWeight = 0.15f;
    float densityWeight = 0.10f;

    // Valence weights
    float modeWeight = 0.35f;
    float brightnessWeight = 0.25f;
    float harmonyWeight = 0.20f;
    float registerWeight = 0.10f;
    float stabilityWeight = 0.10f;

    // Transition timing
    float sameQuadrantBars = 2.0f;
    float adjacentQuadrantBars = 6.0f;
    float oppositeQuadrantBars = 12.0f;

    // Sensitivity
    float arousalSensitivity = 1.0f;
    float valenceSensitivity = 1.0f;
    float transientThreshold = 0.3f;
    float dropThreshold = 2.0f;
};
```

These parameters should be exposed in the plugin UI for user customization based on genre and venue requirements.
