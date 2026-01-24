#pragma once

#include "common/Types.h"
#include "common/Constants.h"
#include <juce_core/juce_core.h>
#include <array>
#include <cstring>

namespace LuminaMix {

/**
 * sACNOutput
 *
 * Sends DMX data over sACN (E1.31) protocol via multicast UDP.
 */
class sACNOutput
{
public:
    /**
     * Configuration for sACN output.
     */
    struct Config {
        bool enabled = false;
        int universe = 1;
        int priority = DSPConstants::sACN::DEFAULT_PRIORITY;
        bool unicastMode = false;
        juce::String unicastIP = "";
    };

    sACNOutput()
    {
        // Generate a unique CID (Component Identifier)
        auto uuid = juce::Uuid();
        std::memcpy(cid.data(), uuid.getRawData(), 16);
    }

    ~sACNOutput()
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

        // Enable multicast
        socket->setEnablePortReuse(true);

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
     * Send lighting parameters as sACN DMX.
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

        // Build DMX data (same format as Art-Net)
        std::array<uint8_t, 512> dmxData{};
        buildDmxData(mood, features, lighting, dmxData);

        // Send sACN packet
        sendUniverse(config.universe, dmxData.data(), dmxData.size(), config.priority);
    }

    /**
     * Send raw DMX data on a specific universe.
     *
     * @param universe sACN universe (1-63999)
     * @param data DMX channel data
     * @param length Number of channels (1-512)
     * @param priority Priority (0-200, default 100)
     */
    void sendUniverse(int universe, const uint8_t* data, size_t length, int priority = 100)
    {
        if (!isOpen || !socket) return;

        // sACN packet structure (simplified)
        // Full packet: Root Layer + Framing Layer + DMP Layer + Data
        static constexpr int ROOT_LAYER_SIZE = 38;
        static constexpr int FRAMING_LAYER_SIZE = 77;
        static constexpr int DMP_HEADER_SIZE = 11;

        std::array<uint8_t, ROOT_LAYER_SIZE + FRAMING_LAYER_SIZE + DMP_HEADER_SIZE + 512> packet{};

        int totalLength = ROOT_LAYER_SIZE + FRAMING_LAYER_SIZE + DMP_HEADER_SIZE + static_cast<int>(length);

        // Root Layer
        int pos = 0;

        // Preamble Size (16-bit, always 0x0010)
        packet[pos++] = 0x00;
        packet[pos++] = 0x10;

        // Postamble Size (16-bit, always 0)
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;

        // ACN Packet Identifier (12 bytes)
        std::memcpy(packet.data() + pos, "ASC-E1.17\0\0\0", 12);
        pos += 12;

        // Flags and Length (16-bit) - 0x7000 | (length - 16)
        uint16_t rootFlagsLength = 0x7000 | (totalLength - 16);
        packet[pos++] = (rootFlagsLength >> 8) & 0xFF;
        packet[pos++] = rootFlagsLength & 0xFF;

        // Vector (32-bit) - VECTOR_ROOT_E131_DATA = 0x00000004
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;
        packet[pos++] = 0x04;

        // CID (16 bytes)
        std::memcpy(packet.data() + pos, cid.data(), 16);
        pos += 16;

        // Framing Layer
        // Flags and Length
        uint16_t framingFlagsLength = 0x7000 | (totalLength - ROOT_LAYER_SIZE);
        packet[pos++] = (framingFlagsLength >> 8) & 0xFF;
        packet[pos++] = framingFlagsLength & 0xFF;

        // Vector (32-bit) - VECTOR_E131_DATA_PACKET = 0x00000002
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;
        packet[pos++] = 0x02;

        // Source Name (64 bytes, null-padded)
        const char* sourceName = "LuminaMix";
        std::memset(packet.data() + pos, 0, 64);
        std::memcpy(packet.data() + pos, sourceName, std::strlen(sourceName));
        pos += 64;

        // Priority (8-bit)
        packet[pos++] = static_cast<uint8_t>(std::clamp(priority, 0, 200));

        // Synchronization Address (16-bit, 0 = no sync)
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;

        // Sequence Number (8-bit)
        packet[pos++] = sequence++;

        // Options (8-bit, 0 = streaming data)
        packet[pos++] = 0x00;

        // Universe (16-bit, big-endian)
        packet[pos++] = (universe >> 8) & 0xFF;
        packet[pos++] = universe & 0xFF;

        // DMP Layer
        // Flags and Length
        uint16_t dmpFlagsLength = 0x7000 | (DMP_HEADER_SIZE + static_cast<int>(length));
        packet[pos++] = (dmpFlagsLength >> 8) & 0xFF;
        packet[pos++] = dmpFlagsLength & 0xFF;

        // Vector (8-bit) - VECTOR_DMP_SET_PROPERTY = 0x02
        packet[pos++] = 0x02;

        // Address Type & Data Type (8-bit) - 0xA1
        packet[pos++] = 0xA1;

        // First Property Address (16-bit, 0)
        packet[pos++] = 0x00;
        packet[pos++] = 0x00;

        // Address Increment (16-bit, 1)
        packet[pos++] = 0x00;
        packet[pos++] = 0x01;

        // Property Value Count (16-bit, 1 + length)
        uint16_t valueCount = static_cast<uint16_t>(1 + length);
        packet[pos++] = (valueCount >> 8) & 0xFF;
        packet[pos++] = valueCount & 0xFF;

        // Start Code (8-bit, 0 for DMX)
        packet[pos++] = 0x00;

        // DMX Data
        std::memcpy(packet.data() + pos, data, length);
        pos += static_cast<int>(length);

        // Send to multicast or unicast address
        juce::String targetIP;
        if (config.unicastMode && config.unicastIP.isNotEmpty()) {
            targetIP = config.unicastIP;
        } else {
            // Multicast: 239.255.x.x where x.x is universe
            targetIP = juce::String::formatted("239.255.%d.%d",
                (universe >> 8) & 0xFF,
                universe & 0xFF);
        }

        socket->write(targetIP, DSPConstants::sACN::PORT, packet.data(), pos);
    }

private:
    void buildDmxData(const MoodState& mood,
                      const FeatureVector& features,
                      const LightingParams& lighting,
                      std::array<uint8_t, 512>& data)
    {
        // Same channel layout as Art-Net for consistency
        data[0] = to8bit(lighting.intensity);
        data[1] = to8bit(lighting.colorRGB.r);
        data[2] = to8bit(lighting.colorRGB.g);
        data[3] = to8bit(lighting.colorRGB.b);
        data[4] = 0;  // White
        data[5] = 0;  // Amber
        data[6] = 0;  // UV
        data[7] = lighting.strobeTriggered ? to8bit(lighting.strobeIntensity) : 0;

        uint16_t pan = static_cast<uint16_t>(lighting.panPosition * 65535.0f);
        data[8] = (pan >> 8) & 0xFF;
        data[9] = pan & 0xFF;

        uint16_t tilt = static_cast<uint16_t>(lighting.tiltPosition * 65535.0f);
        data[10] = (tilt >> 8) & 0xFF;
        data[11] = tilt & 0xFF;

        data[12] = to8bit(lighting.movementSpeed);

        for (int i = 0; i < 8; ++i) {
            data[24 + i] = to8bit(features.bandEnergy[i]);
        }

        uint16_t bpmEncoded = static_cast<uint16_t>(features.bpm * 100.0f);
        data[32] = (bpmEncoded >> 8) & 0xFF;
        data[33] = bpmEncoded & 0xFF;
        data[34] = to8bit(features.beatPhase);
        data[35] = to8bit(mood.arousal);
        data[36] = to8bit(mood.valence);
    }

    static uint8_t to8bit(float value)
    {
        return static_cast<uint8_t>(std::clamp(value * 255.0f, 0.0f, 255.0f));
    }

    Config config;
    std::unique_ptr<juce::DatagramSocket> socket;
    std::array<uint8_t, 16> cid{};
    bool isOpen = false;
    uint8_t sequence = 0;
};

} // namespace LuminaMix
