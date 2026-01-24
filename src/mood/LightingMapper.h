#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <cmath>
#include <algorithm>

namespace LuminaMix {

/**
 * LightingMapper
 *
 * Converts mood state and audio features into lighting parameters.
 * Uses quadrant-based presets with dynamic modulation.
 */
class LightingMapper
{
public:
    /**
     * Lighting preset for a mood quadrant.
     */
    struct QuadrantPreset {
        HSV primaryColor;
        HSV secondaryColor;
        float intensity;
        float movementSpeed;
        float strobeRate;
        float fadeTime;
    };

    LightingMapper()
    {
        // Initialize quadrant presets from mood-detection.md spec
        presets[static_cast<int>(MoodQuadrant::Euphoric)] = {
            {45.0f, 0.8f, 1.0f},      // Golden yellow
            {280.0f, 0.7f, 0.9f},     // Magenta
            0.9f, 0.8f, 0.5f, 0.1f
        };

        presets[static_cast<int>(MoodQuadrant::Aggressive)] = {
            {0.0f, 1.0f, 1.0f},       // Pure red
            {30.0f, 1.0f, 0.8f},      // Deep orange
            1.0f, 1.0f, 0.8f, 0.05f
        };

        presets[static_cast<int>(MoodQuadrant::Chill)] = {
            {25.0f, 0.6f, 0.7f},      // Warm amber
            {180.0f, 0.4f, 0.6f},     // Soft cyan
            0.5f, 0.2f, 0.0f, 1.0f
        };

        presets[static_cast<int>(MoodQuadrant::Melancholic)] = {
            {220.0f, 0.7f, 0.6f},     // Deep blue
            {270.0f, 0.5f, 0.5f},     // Muted purple
            0.4f, 0.1f, 0.0f, 2.0f
        };
    }

    /**
     * Compute lighting parameters from mood state and features.
     *
     * @param mood Current mood state
     * @param features Current audio features
     * @return Computed lighting parameters
     */
    LightingParams compute(const MoodState& mood, const FeatureVector& features)
    {
        LightingParams params;

        // Get interpolated base preset
        QuadrantPreset base = interpolatePresets(mood.arousal, mood.valence);

        // Primary color - modulate by spectral centroid
        params.colorHSV = base.primaryColor;
        params.colorHSV.h += (features.spectralCentroid - 0.5f) * 30.0f;  // ±15° hue shift
        params.colorHSV.s *= (0.5f + features.spectralFlux);
        normalizeHue(params.colorHSV.h);
        params.colorRGB = hsvToRgb(params.colorHSV);

        // Secondary color
        params.secondaryColorHSV = base.secondaryColor;
        params.secondaryColorRGB = hsvToRgb(params.secondaryColorHSV);

        // Intensity - modulate by RMS
        params.intensity = base.intensity * features.rmsNormalized;
        params.intensity = std::clamp(params.intensity, 0.0f, 1.0f);

        // Movement - modulate by tempo
        params.movementSpeed = base.movementSpeed * (features.bpm / 120.0f);
        params.movementSpeed = std::clamp(params.movementSpeed, 0.0f, 1.0f);

        // Strobe - only on transients when arousal is high
        params.strobeRate = base.strobeRate;
        if (features.transientDetected && mood.arousal > 0.6f) {
            params.strobeTriggered = true;
            params.strobeIntensity = features.transientStrength;
        }

        // Effect rate
        params.effectRate = base.strobeRate * (features.bpm / 120.0f);

        // Beat-sync modulation
        float beatPulse = computeBeatPulse(features.beatPhase);
        params.intensity *= (0.7f + 0.3f * beatPulse);

        // Pan/tilt based on beat phase
        params.panPosition = 0.5f + 0.3f * std::sin(features.barPhase * 2.0f * M_PI);
        params.tiltPosition = 0.5f + 0.2f * std::cos(features.beatPhase * 2.0f * M_PI);

        // Triggers
        params.beatTrigger = features.beatDetected;
        params.downbeatTrigger = features.downbeatDetected;
        params.transientTrigger = features.transientDetected;
        params.beatVelocity = 0.8f;  // Could be dynamic based on beat strength
        params.transientVelocity = features.transientStrength;

        // Build-up and drop
        params.buildUpProgress = mood.buildUpProgress;

        if (mood.dropDetected) {
            // Special drop handling
            handleDrop(params);
        }

        return params;
    }

    /**
     * Set a custom preset for a quadrant.
     */
    void setQuadrantPreset(MoodQuadrant quadrant, const QuadrantPreset& preset)
    {
        presets[static_cast<int>(quadrant)] = preset;
    }

    /**
     * Get the preset for a quadrant.
     */
    const QuadrantPreset& getQuadrantPreset(MoodQuadrant quadrant) const
    {
        return presets[static_cast<int>(quadrant)];
    }

private:
    QuadrantPreset interpolatePresets(float arousal, float valence) const
    {
        // Bilinear interpolation between quadrants
        // Top-left (0,1): Aggressive, Top-right (1,1): Euphoric
        // Bottom-left (0,0): Melancholic, Bottom-right (1,0): Chill

        const auto& euphoric = presets[static_cast<int>(MoodQuadrant::Euphoric)];
        const auto& aggressive = presets[static_cast<int>(MoodQuadrant::Aggressive)];
        const auto& chill = presets[static_cast<int>(MoodQuadrant::Chill)];
        const auto& melancholic = presets[static_cast<int>(MoodQuadrant::Melancholic)];

        // Interpolate bottom row (low arousal)
        QuadrantPreset bottom = lerpPreset(melancholic, chill, valence);

        // Interpolate top row (high arousal)
        QuadrantPreset top = lerpPreset(aggressive, euphoric, valence);

        // Interpolate between rows
        return lerpPreset(bottom, top, arousal);
    }

    QuadrantPreset lerpPreset(const QuadrantPreset& a, const QuadrantPreset& b, float t) const
    {
        QuadrantPreset result;

        result.primaryColor = lerpHSV(a.primaryColor, b.primaryColor, t);
        result.secondaryColor = lerpHSV(a.secondaryColor, b.secondaryColor, t);
        result.intensity = DSPConstants::lerp(a.intensity, b.intensity, t);
        result.movementSpeed = DSPConstants::lerp(a.movementSpeed, b.movementSpeed, t);
        result.strobeRate = DSPConstants::lerp(a.strobeRate, b.strobeRate, t);
        result.fadeTime = DSPConstants::lerp(a.fadeTime, b.fadeTime, t);

        return result;
    }

    HSV lerpHSV(const HSV& a, const HSV& b, float t) const
    {
        HSV result;

        // Hue interpolation (handle wraparound)
        float hueDiff = b.h - a.h;
        if (hueDiff > 180.0f) hueDiff -= 360.0f;
        if (hueDiff < -180.0f) hueDiff += 360.0f;
        result.h = a.h + hueDiff * t;
        normalizeHue(result.h);

        result.s = DSPConstants::lerp(a.s, b.s, t);
        result.v = DSPConstants::lerp(a.v, b.v, t);

        return result;
    }

    void normalizeHue(float& h) const
    {
        while (h < 0.0f) h += 360.0f;
        while (h >= 360.0f) h -= 360.0f;
    }

    float computeBeatPulse(float phase) const
    {
        // Sharp attack, exponential decay
        return std::exp(-phase * 8.0f);
    }

    void handleDrop(LightingParams& params) const
    {
        // Instant full intensity
        params.intensity = 1.0f;

        // Trigger all strobes
        params.strobeTriggered = true;
        params.strobeIntensity = 1.0f;

        // Flash to white
        params.useColorOverride = true;
        params.colorOverride = {0.0f, 0.0f, 1.0f};  // White (HSV)
        params.colorOverrideDuration = 0.1f;

        // Trigger fog burst
        params.fogBurst = true;

        // Mark drop trigger
        params.dropTrigger = true;
    }

    std::array<QuadrantPreset, 4> presets;
};

} // namespace LuminaMix
