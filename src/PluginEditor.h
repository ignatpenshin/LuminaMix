#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

namespace LuminaMix {

//==============================================================================
/**
 * SpectrumDisplay - Real-time 8-band frequency visualization
 */
class SpectrumDisplay : public juce::Component
{
public:
    void updateBands(const std::array<float, 8>& bands)
    {
        std::copy(bands.begin(), bands.end(), bandLevels.begin());
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Background
        g.setColour(juce::Colour(0x20ffffff));
        g.fillRoundedRectangle(bounds, 4.0f);

        // Draw bands
        float bandWidth = bounds.getWidth() / 8.0f;
        float padding = 4.0f;

        for (int i = 0; i < 8; ++i) {
            float x = bounds.getX() + i * bandWidth + padding;
            float barWidth = bandWidth - padding * 2;

            float level = bandLevels[i];
            float barHeight = level * (bounds.getHeight() - padding * 2);
            float y = bounds.getBottom() - padding - barHeight;

            // Gradient color based on level
            juce::Colour barColor = juce::Colour::fromHSV(
                0.3f - level * 0.3f,  // Green to red
                0.8f,
                0.7f + level * 0.3f,
                1.0f);

            g.setColour(barColor);
            g.fillRoundedRectangle(x, y, barWidth, barHeight, 2.0f);
        }

        // Band labels
        g.setColour(juce::Colours::grey);
        g.setFont(8.0f);
        const char* labels[] = {"Sub", "Bass", "Low", "Mid", "Hi-M", "Pres", "Bril", "Air"};
        for (int i = 0; i < 8; ++i) {
            float x = bounds.getX() + i * bandWidth;
            g.drawText(labels[i], static_cast<int>(x), static_cast<int>(bounds.getBottom() - 12),
                       static_cast<int>(bandWidth), 12, juce::Justification::centred);
        }
    }

private:
    std::array<float, 8> bandLevels{};
};

//==============================================================================
/**
 * MoodDisplay - 2D Arousal-Valence visualization
 */
class MoodDisplay : public juce::Component
{
public:
    void updateMood(float arousal, float valence, MoodQuadrant quadrant)
    {
        this->arousal = arousal;
        this->valence = valence;
        this->quadrant = quadrant;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(4.0f);

        // Background
        g.setColour(juce::Colour(0x20ffffff));
        g.fillRoundedRectangle(bounds, 4.0f);

        // Quadrant colors (subtle)
        float halfW = bounds.getWidth() / 2.0f;
        float halfH = bounds.getHeight() / 2.0f;

        // Euphoric (top-right)
        g.setColour(juce::Colour(0x10ffff00));
        g.fillRect(bounds.getX() + halfW, bounds.getY(), halfW, halfH);

        // Aggressive (top-left)
        g.setColour(juce::Colour(0x10ff4444));
        g.fillRect(bounds.getX(), bounds.getY(), halfW, halfH);

        // Chill (bottom-right)
        g.setColour(juce::Colour(0x1044ff88));
        g.fillRect(bounds.getX() + halfW, bounds.getY() + halfH, halfW, halfH);

        // Melancholic (bottom-left)
        g.setColour(juce::Colour(0x104488ff));
        g.fillRect(bounds.getX(), bounds.getY() + halfH, halfW, halfH);

        // Grid lines
        g.setColour(juce::Colour(0x30ffffff));
        g.drawLine(bounds.getCentreX(), bounds.getY(),
                   bounds.getCentreX(), bounds.getBottom(), 1.0f);
        g.drawLine(bounds.getX(), bounds.getCentreY(),
                   bounds.getRight(), bounds.getCentreY(), 1.0f);

        // Current position
        float x = bounds.getX() + valence * bounds.getWidth();
        float y = bounds.getBottom() - arousal * bounds.getHeight();

        // Position indicator with glow
        g.setColour(juce::Colours::white.withAlpha(0.3f));
        g.fillEllipse(x - 12, y - 12, 24, 24);

        g.setColour(juce::Colours::white);
        g.fillEllipse(x - 6, y - 6, 12, 12);

        // Quadrant labels
        g.setColour(juce::Colours::white.withAlpha(0.5f));
        g.setFont(10.0f);
        g.drawText("EUPHORIC", static_cast<int>(bounds.getX() + halfW), static_cast<int>(bounds.getY() + 4),
                   static_cast<int>(halfW - 4), 12, juce::Justification::centredRight);
        g.drawText("AGGRESSIVE", static_cast<int>(bounds.getX() + 4), static_cast<int>(bounds.getY() + 4),
                   static_cast<int>(halfW - 4), 12, juce::Justification::centredLeft);
        g.drawText("CHILL", static_cast<int>(bounds.getX() + halfW), static_cast<int>(bounds.getBottom() - 16),
                   static_cast<int>(halfW - 4), 12, juce::Justification::centredRight);
        g.drawText("MELANCHOLIC", static_cast<int>(bounds.getX() + 4), static_cast<int>(bounds.getBottom() - 16),
                   static_cast<int>(halfW - 4), 12, juce::Justification::centredLeft);

        // Current mood text
        g.setColour(juce::Colours::white);
        g.setFont(12.0f);
        g.drawText(juce::String(moodQuadrantToString(quadrant)).toUpperCase(),
                   bounds.toNearestInt(), juce::Justification::centred);
    }

private:
    float arousal = 0.5f;
    float valence = 0.5f;
    MoodQuadrant quadrant = MoodQuadrant::Chill;
};

//==============================================================================
/**
 * MetricsDisplay - BPM, RMS, and other metrics
 */
class MetricsDisplay : public juce::Component
{
public:
    void updateMetrics(float bpm, float rms, float beatPhase, bool beatDetected)
    {
        this->bpm = bpm;
        this->rms = rms;
        this->beatPhase = beatPhase;
        this->beatDetected = beatDetected;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Background
        g.setColour(juce::Colour(0x20ffffff));
        g.fillRoundedRectangle(bounds, 4.0f);

        g.setColour(juce::Colours::white);
        g.setFont(14.0f);

        // BPM
        g.drawText(juce::String::formatted("%.1f BPM", bpm),
                   bounds.removeFromTop(25.0f).toNearestInt(),
                   juce::Justification::centred);

        // RMS meter
        auto meterBounds = bounds.removeFromTop(20.0f).reduced(10.0f, 2.0f);
        g.setColour(juce::Colour(0x40ffffff));
        g.fillRoundedRectangle(meterBounds, 2.0f);

        g.setColour(juce::Colour::fromHSV(0.3f - rms * 0.3f, 0.8f, 0.8f, 1.0f));
        g.fillRoundedRectangle(meterBounds.getX(), meterBounds.getY(),
                               meterBounds.getWidth() * rms, meterBounds.getHeight(), 2.0f);

        // Beat indicator
        auto beatBounds = bounds.removeFromTop(25.0f);
        if (beatDetected) {
            g.setColour(juce::Colours::white);
        } else {
            g.setColour(juce::Colours::grey);
        }
        g.fillEllipse(beatBounds.getCentreX() - 8, beatBounds.getCentreY() - 8, 16, 16);

        // Beat phase arc
        g.setColour(juce::Colours::white.withAlpha(0.3f));
        juce::Path arc;
        arc.addCentredArc(beatBounds.getCentreX(), beatBounds.getCentreY(),
                          12.0f, 12.0f, 0.0f,
                          0.0f, beatPhase * juce::MathConstants<float>::twoPi, true);
        g.strokePath(arc, juce::PathStrokeType(2.0f));
    }

private:
    float bpm = 120.0f;
    float rms = 0.0f;
    float beatPhase = 0.0f;
    bool beatDetected = false;
};

//==============================================================================
/**
 * LuminaMix Plugin Editor (UI)
 */
class LuminaMixEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit LuminaMixEditor(LuminaMixProcessor&);
    ~LuminaMixEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    LuminaMixProcessor& processorRef;

    // UI Components
    juce::Label titleLabel;
    SpectrumDisplay spectrumDisplay;
    MoodDisplay moodDisplay;
    MetricsDisplay metricsDisplay;

    // Output toggles
    juce::ToggleButton midiToggle{"MIDI"};
    juce::ToggleButton oscToggle{"OSC"};
    juce::ToggleButton artnetToggle{"Art-Net"};
    juce::ToggleButton sacnToggle{"sACN"};

    juce::TextButton obsidianButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LuminaMixEditor)
};

} // namespace LuminaMix
