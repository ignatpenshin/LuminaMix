#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <array>

namespace LuminaMix {

/**
 * MIDIOutput
 *
 * Generates MIDI CC messages, note triggers, and clock from
 * lighting parameters and audio features.
 */
class MIDIOutput
{
public:
    /**
     * Configuration for MIDI output.
     */
    struct Config {
        bool enabled = true;
        bool sendClock = false;
        bool sendCC = true;
        bool sendNotes = true;

        // Channel assignments
        int masterChannel = DSPConstants::MIDI::MASTER_CHANNEL;
        int moodChannel = DSPConstants::MIDI::MOOD_CHANNEL;
        int bandsChannel = DSPConstants::MIDI::BANDS_CHANNEL;
        int triggersChannel = DSPConstants::MIDI::TRIGGERS_CHANNEL;
    };

    MIDIOutput() = default;

    /**
     * Set the configuration.
     */
    void setConfig(const Config& cfg) { config = cfg; }

    /**
     * Get the configuration.
     */
    const Config& getConfig() const { return config; }

    /**
     * Reset state.
     */
    void reset()
    {
        std::fill(prevCC.begin(), prevCC.end(), -1);
        std::fill(activeNotes.begin(), activeNotes.end(), false);
        clockAccumulator = 0.0;
    }

    /**
     * Generate MIDI messages for the current frame.
     *
     * @param mood Current mood state
     * @param features Current feature vector
     * @param lighting Current lighting parameters
     * @param midiBuffer Buffer to add messages to
     * @param sampleOffset Sample position for message timing
     */
    void generate(const MoodState& mood,
                  const FeatureVector& features,
                  const LightingParams& lighting,
                  juce::MidiBuffer& midiBuffer,
                  int sampleOffset = 0)
    {
        if (!config.enabled) return;

        if (config.sendCC) {
            generateControlChanges(mood, features, lighting, midiBuffer, sampleOffset);
        }

        if (config.sendNotes) {
            generateTriggers(features, lighting, midiBuffer, sampleOffset);
        }
    }

    /**
     * Generate MIDI clock messages.
     *
     * @param bpm Current BPM
     * @param numSamples Number of samples in this block
     * @param sampleRate Audio sample rate
     * @param midiBuffer Buffer to add messages to
     */
    void generateClock(float bpm, int numSamples, double sampleRate,
                       juce::MidiBuffer& midiBuffer)
    {
        if (!config.enabled || !config.sendClock) return;

        // MIDI clock: 24 pulses per quarter note
        double samplesPerBeat = sampleRate * 60.0 / bpm;
        double samplesPerClock = samplesPerBeat / DSPConstants::MIDI::PPQN;

        for (int sample = 0; sample < numSamples; ++sample) {
            clockAccumulator++;
            if (clockAccumulator >= samplesPerClock) {
                clockAccumulator -= samplesPerClock;
                midiBuffer.addEvent(juce::MidiMessage(0xF8), sample);
            }
        }
    }

    /**
     * Send MIDI Start message.
     */
    static juce::MidiMessage createStartMessage()
    {
        return juce::MidiMessage(0xFA);
    }

    /**
     * Send MIDI Stop message.
     */
    static juce::MidiMessage createStopMessage()
    {
        return juce::MidiMessage(0xFC);
    }

private:
    void generateControlChanges(const MoodState& mood,
                                const FeatureVector& features,
                                const LightingParams& lighting,
                                juce::MidiBuffer& midiBuffer,
                                int sampleOffset)
    {
        // Master controls (Channel 7)
        sendCCIfChanged(config.masterChannel, 1, toMidi(lighting.intensity), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 2, toMidi(lighting.colorHSV.h / 360.0f), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 3, toMidi(lighting.colorHSV.s), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 4, toMidi(lighting.colorHSV.v), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 5, toMidi(lighting.movementSpeed), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 6, toMidi(lighting.effectRate), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 7, toMidi(lighting.strobeRate), midiBuffer, sampleOffset);
        sendCCIfChanged(config.masterChannel, 8, toMidi(lighting.fogIntensity), midiBuffer, sampleOffset);

        // Mood parameters (Channel 8)
        sendCCIfChanged(config.moodChannel, 1, toMidi(mood.arousal), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 2, toMidi(mood.valence), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 3, static_cast<int>(mood.quadrant), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 4, toMidi(mood.confidence), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 5, toMidi(features.rmsNormalized), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 6, bpmToMidi(features.bpm), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 7, toMidi(features.beatPhase), midiBuffer, sampleOffset);
        sendCCIfChanged(config.moodChannel, 8, toMidi(features.barPhase), midiBuffer, sampleOffset);

        // Frequency bands (Channel 9)
        for (int i = 0; i < 8; ++i) {
            sendCCIfChanged(config.bandsChannel, 1 + i, toMidi(features.bandEnergy[i]), midiBuffer, sampleOffset);
        }
        sendCCIfChanged(config.bandsChannel, 9, toMidi(features.spectralCentroid), midiBuffer, sampleOffset);
        sendCCIfChanged(config.bandsChannel, 10, toMidi(features.spectralFlux), midiBuffer, sampleOffset);
    }

    void generateTriggers(const FeatureVector& features,
                          const LightingParams& lighting,
                          juce::MidiBuffer& midiBuffer,
                          int sampleOffset)
    {
        // Beat trigger
        if (lighting.beatTrigger) {
            sendNoteOn(DSPConstants::MIDI::NOTE_BEAT, toMidi(lighting.beatVelocity), midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_BEAT, midiBuffer, sampleOffset);
        }

        // Downbeat trigger
        if (lighting.downbeatTrigger) {
            sendNoteOn(DSPConstants::MIDI::NOTE_DOWNBEAT, 100, midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_DOWNBEAT, midiBuffer, sampleOffset);
        }

        // Transient trigger
        if (lighting.transientTrigger) {
            sendNoteOn(DSPConstants::MIDI::NOTE_TRANSIENT, toMidi(lighting.transientVelocity), midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_TRANSIENT, midiBuffer, sampleOffset);
        }

        // Kick trigger
        if (lighting.kickTrigger) {
            sendNoteOn(DSPConstants::MIDI::NOTE_KICK, toMidi(lighting.kickVelocity), midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_KICK, midiBuffer, sampleOffset);
        }

        // Snare trigger
        if (lighting.snareTrigger) {
            sendNoteOn(DSPConstants::MIDI::NOTE_SNARE, toMidi(lighting.snareVelocity), midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_SNARE, midiBuffer, sampleOffset);
        }

        // Drop trigger
        if (lighting.dropTrigger) {
            sendNoteOn(DSPConstants::MIDI::NOTE_DROP, 127, midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_DROP, midiBuffer, sampleOffset);
        }

        // Build-up (continuous, velocity = progress)
        if (lighting.buildUpProgress > 0.1f) {
            sendNoteOn(DSPConstants::MIDI::NOTE_BUILDUP, toMidi(lighting.buildUpProgress), midiBuffer, sampleOffset);
        } else {
            sendNoteOffIfActive(DSPConstants::MIDI::NOTE_BUILDUP, midiBuffer, sampleOffset);
        }
    }

    void sendCCIfChanged(int channel, int cc, int value,
                         juce::MidiBuffer& midiBuffer, int sampleOffset)
    {
        int index = (channel - 1) * 128 + cc;
        if (index >= 0 && index < static_cast<int>(prevCC.size())) {
            if (prevCC[index] != value) {
                prevCC[index] = value;
                midiBuffer.addEvent(
                    juce::MidiMessage::controllerEvent(channel, cc, value),
                    sampleOffset);
            }
        }
    }

    void sendNoteOn(int note, int velocity, juce::MidiBuffer& midiBuffer, int sampleOffset)
    {
        int index = note - 60;
        if (index >= 0 && index < static_cast<int>(activeNotes.size())) {
            if (!activeNotes[index]) {
                activeNotes[index] = true;
                midiBuffer.addEvent(
                    juce::MidiMessage::noteOn(config.triggersChannel, note, static_cast<uint8_t>(velocity)),
                    sampleOffset);
            }
        }
    }

    void sendNoteOffIfActive(int note, juce::MidiBuffer& midiBuffer, int sampleOffset)
    {
        int index = note - 60;
        if (index >= 0 && index < static_cast<int>(activeNotes.size())) {
            if (activeNotes[index]) {
                activeNotes[index] = false;
                midiBuffer.addEvent(
                    juce::MidiMessage::noteOff(config.triggersChannel, note),
                    sampleOffset);
            }
        }
    }

    static int toMidi(float value)
    {
        return std::clamp(static_cast<int>(value * 127.0f), 0, 127);
    }

    static int bpmToMidi(float bpm)
    {
        // Map 60-187 BPM to 0-127
        return std::clamp(static_cast<int>(bpm - 60.0f), 0, 127);
    }

    Config config;

    // State tracking for change detection
    std::array<int, 16 * 128> prevCC;  // 16 channels × 128 CCs
    std::array<bool, 16> activeNotes;  // Track active note triggers

    // MIDI clock accumulator
    double clockAccumulator = 0.0;
};

} // namespace LuminaMix
