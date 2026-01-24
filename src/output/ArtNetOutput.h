#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <juce_core/juce_core.h>
#include <array>
#include <cstring>

namespace LuminaMix {

/**
 * ArtNetOutput
 *
 * Sends DMX data over Art-Net protocol (UDP port 6454).
 * Implements Art-Net 4 ArtDmx packets.
 */
class ArtNetOutput
{
public:
    /**
     * Configuration for Art-Net output.
     */
    struct Config {
        bool enabled = false;
        juce::String targetIP = "255.255.255.255";  // Broadcast
        int targetPort = DSPConstants::ArtNet::PORT;
        int universe = 0;
        bool broadcastMode = true;
    };

    ArtNetOutput() = default;

    ~ArtNetOutput()
    {
        close();
    }

    /**
     * Set the configuration.
     */
    void setConfig(const Config& cfg)
    {
        config = cfg;
        if (config.enabled && !isOpen) {
            open();
        } else if (!config.enabled && isOpen) {
            close();
        }
    }

    /**
     * Get the configuration.
     */
    const Config& getConfig() const { return config; }

    /**
     * Open the UDP socket.
     */
    bool open()
    {
        if (isOpen) return true;

        socket = std::make_unique<juce::DatagramSocket>();
        if (!socket->bindToPort(0)) {
            socket.reset();
            return false;
        }

        if (config.broadcastMode) {
            socket->setEnablePortReuse(true);
        }

        isOpen = true;
        return true;
    }

    /**
     * Close the UDP socket.
     */
    void close()
    {
        if (socket) {
            socket->shutdown();
            socket.reset();
        }
        isOpen = false;
    }

    /**
     * Send lighting parameters as Art-Net DMX.
     *
     * @param mood Current mood state
     * @param features Current feature vector
     * @param lighting Current lighting parameters
     */
    void send(const MoodState& mood,
              const FeatureVector& features,
              const LightingParams& lighting)
    {
        if (!config.enabled || !isOpen) return;

        // Build DMX data
        std::array<uint8_t, 512> dmxData{};
        buildDmxData(mood, features, lighting, dmxData);

        // Send Art-Net packet
        sendArtDmx(config.universe, dmxData.data(), dmxData.size());
    }

    /**
     * Send raw DMX data on a specific universe.
     *
     * @param universe Art-Net universe (0-32767)
     * @param data DMX channel data
     * @param length Number of channels (1-512)
     */
    void sendArtDmx(int universe, const uint8_t* data, size_t length)
    {
        if (!isOpen || !socket) return;

        // Build ArtDmx packet
        std::array<uint8_t, 18 + 512> packet{};

        // Art-Net header
        std::memcpy(packet.data(), "Art-Net", 8);  // ID
        packet[8] = DSPConstants::ArtNet::OPCODE_DMX & 0xFF;         // OpCode low
        packet[9] = (DSPConstants::ArtNet::OPCODE_DMX >> 8) & 0xFF;  // OpCode high
        packet[10] = 0;  // Protocol version high
        packet[11] = DSPConstants::ArtNet::PROTOCOL_VERSION;  // Protocol version low
        packet[12] = sequence++;  // Sequence
        packet[13] = 0;  // Physical
        packet[14] = universe & 0xFF;  // Universe low (SubUni)
        packet[15] = (universe >> 8) & 0xFF;  // Universe high (Net)
        packet[16] = (length >> 8) & 0xFF;  // Length high (big-endian!)
        packet[17] = length & 0xFF;  // Length low

        // DMX data
        std::memcpy(packet.data() + 18, data, std::min(length, size_t(512)));

        // Send packet
        socket->write(config.targetIP, config.targetPort,
                      packet.data(), static_cast<int>(18 + length));
    }

private:
    void buildDmxData(const MoodState& mood,
                      const FeatureVector& features,
                      const LightingParams& lighting,
                      std::array<uint8_t, 512>& data)
    {
        // Channel layout per protocols.md specification

        // Channel 1: Master Dimmer
        data[0] = to8bit(lighting.intensity);

        // Channels 2-4: RGB
        data[1] = to8bit(lighting.colorRGB.r);
        data[2] = to8bit(lighting.colorRGB.g);
        data[3] = to8bit(lighting.colorRGB.b);

        // Channel 5: White (from intensity)
        data[4] = 0;

        // Channel 6: Amber
        data[5] = 0;

        // Channel 7: UV
        data[6] = 0;

        // Channel 8: Strobe
        data[7] = lighting.strobeTriggered ? to8bit(lighting.strobeIntensity) : 0;

        // Channels 9-10: Pan (16-bit)
        uint16_t pan = static_cast<uint16_t>(lighting.panPosition * 65535.0f);
        data[8] = (pan >> 8) & 0xFF;  // Coarse
        data[9] = pan & 0xFF;         // Fine

        // Channels 11-12: Tilt (16-bit)
        uint16_t tilt = static_cast<uint16_t>(lighting.tiltPosition * 65535.0f);
        data[10] = (tilt >> 8) & 0xFF;  // Coarse
        data[11] = tilt & 0xFF;         // Fine

        // Channel 13: Movement Speed
        data[12] = to8bit(lighting.movementSpeed);

        // Channels 14-16: Gobo, Gobo Rotation, Prism
        data[13] = 0;
        data[14] = 0;
        data[15] = 0;

        // Channels 17-24: Reserved
        // (already zeroed)

        // Channels 25-32: Band Energy 1-8
        for (int i = 0; i < 8; ++i) {
            data[24 + i] = to8bit(features.bandEnergy[i]);
        }

        // Channels 33-34: BPM (16-bit, value * 100)
        uint16_t bpmEncoded = static_cast<uint16_t>(features.bpm * 100.0f);
        data[32] = (bpmEncoded >> 8) & 0xFF;  // High
        data[33] = bpmEncoded & 0xFF;          // Low

        // Channel 35: Beat Phase
        data[34] = to8bit(features.beatPhase);

        // Channel 36: Mood Arousal
        data[35] = to8bit(mood.arousal);

        // Channel 37: Mood Valence
        data[36] = to8bit(mood.valence);

        // Channels 38-40: Secondary RGB
        data[37] = to8bit(lighting.secondaryColorRGB.r);
        data[38] = to8bit(lighting.secondaryColorRGB.g);
        data[39] = to8bit(lighting.secondaryColorRGB.b);

        // Channels 41-48: Trigger States (bit-packed)
        uint8_t triggers = 0;
        if (lighting.beatTrigger) triggers |= 0x01;
        if (lighting.downbeatTrigger) triggers |= 0x02;
        if (lighting.transientTrigger) triggers |= 0x04;
        if (lighting.kickTrigger) triggers |= 0x08;
        if (lighting.snareTrigger) triggers |= 0x10;
        if (lighting.dropTrigger) triggers |= 0x20;
        data[40] = triggers;

        // Channel 42: Build-up progress
        data[41] = to8bit(lighting.buildUpProgress);
    }

    static uint8_t to8bit(float value)
    {
        return static_cast<uint8_t>(std::clamp(value * 255.0f, 0.0f, 255.0f));
    }

    Config config;
    std::unique_ptr<juce::DatagramSocket> socket;
    bool isOpen = false;
    uint8_t sequence = 0;
};

} // namespace LuminaMix
