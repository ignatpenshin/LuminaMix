# Output Protocols Specification

## Overview

LuminaMix supports multiple industry-standard protocols for maximum compatibility with lighting controllers, software, and fixtures.

## Supported Protocols

| Protocol | Transport | Resolution | Channels | Latency | Use Case |
|----------|-----------|------------|----------|---------|----------|
| MIDI | USB/DIN | 7-bit (128) | 16 ch × 128 CC | < 5ms | Universal, legacy systems |
| Art-Net | UDP/IP | 8-bit (256) | 32,768 universes | < 10ms | Professional lighting |
| sACN (E1.31) | UDP/IP | 8-bit (256) | 63,999 universes | < 10ms | Broadcast lighting |
| OSC | UDP/IP | 32-bit float | Unlimited | < 5ms | Modern controllers |

## MIDI Output

### Channel Assignment

```
Channel 1-6:   STEM-specific controls (when in STEM mode)
Channel 7-10:  Master controls
Channel 11-14: Triggers and events
Channel 15:    Clock/sync
Channel 16:    System/configuration
```

### Control Change Mapping

#### Master Controls (Channel 7)

| CC | Parameter | Range | Description |
|----|-----------|-------|-------------|
| 1 | Intensity | 0-127 | Global intensity (0-100%) |
| 2 | Color Hue | 0-127 | Primary hue (0-360° mapped) |
| 3 | Color Saturation | 0-127 | Primary saturation (0-100%) |
| 4 | Color Value | 0-127 | Primary brightness (0-100%) |
| 5 | Movement Speed | 0-127 | Pan/tilt movement rate |
| 6 | Effect Rate | 0-127 | Effect/chase speed |
| 7 | Strobe Rate | 0-127 | Strobe frequency (0=off) |
| 8 | Fog Intensity | 0-127 | Fog/haze machine level |

#### Mood Parameters (Channel 8)

| CC | Parameter | Range | Description |
|----|-----------|-------|-------------|
| 1 | Arousal | 0-127 | Current arousal level |
| 2 | Valence | 0-127 | Current valence level |
| 3 | Mood Quadrant | 0-3 | 0=Euphoric, 1=Aggressive, 2=Chill, 3=Melancholic |
| 4 | Confidence | 0-127 | Mood detection confidence |
| 5 | Energy | 0-127 | Raw energy level |
| 6 | BPM Integer | 0-127 | BPM (60-187 mapped) |
| 7 | Beat Phase | 0-127 | Phase within beat (0-1 mapped) |
| 8 | Bar Phase | 0-127 | Phase within bar (0-1 mapped) |

#### Frequency Bands (Channel 9)

| CC | Parameter | Range | Description |
|----|-----------|-------|-------------|
| 1-8 | Band Energy 1-8 | 0-127 | Sub to Ultra-high energy |
| 9 | Spectral Centroid | 0-127 | Brightness |
| 10 | Spectral Flux | 0-127 | Change rate |

#### Triggers (Channel 11) - Note On/Off

| Note | Trigger | Velocity | Description |
|------|---------|----------|-------------|
| C3 (60) | Beat | 1-127 | Beat onset, velocity = strength |
| D3 (62) | Downbeat | 1-127 | Bar start |
| E3 (64) | Transient | 1-127 | General transient |
| F3 (65) | Kick | 1-127 | Kick drum hit |
| G3 (67) | Snare | 1-127 | Snare hit |
| A3 (69) | Drop | 127 | Drop detected |
| B3 (71) | Build-up | 1-127 | Build-up progress |

### MIDI Clock

```
Channel 15 transmits MIDI Clock:
- 0xF8: Timing Clock (24 ppqn)
- 0xFA: Start
- 0xFB: Continue
- 0xFC: Stop
```

### Implementation

```cpp
class MIDIOutput {
    MidiOutput* device;

    void sendCC(int channel, int cc, int value) {
        uint8_t msg[3] = {
            static_cast<uint8_t>(0xB0 | (channel - 1)),
            static_cast<uint8_t>(cc),
            static_cast<uint8_t>(clamp(value, 0, 127))
        };
        device->sendMessage(msg, 3);
    }

    void sendNoteOn(int channel, int note, int velocity) {
        uint8_t msg[3] = {
            static_cast<uint8_t>(0x90 | (channel - 1)),
            static_cast<uint8_t>(note),
            static_cast<uint8_t>(velocity)
        };
        device->sendMessage(msg, 3);
    }

    void sendClock() {
        uint8_t msg = 0xF8;
        device->sendMessage(&msg, 1);
    }
};
```

## Art-Net Output

### Protocol Specification

Art-Net 4 (revision 14) compatible.

```
Port:     6454 (UDP)
Packet:   ArtDmx (OpCode 0x5000)
Header:   18 bytes
Data:     Up to 512 channels per universe
```

### Universe Allocation

```
Universe 0:    Master controls (intensity, color, movement)
Universe 1:    Mood/analysis data
Universe 2-7:  STEM-specific data (one per stem)
Universe 8+:   User-configurable fixture mapping
```

### Channel Layout - Universe 0 (Master)

| Channel | Parameter | Range | Description |
|---------|-----------|-------|-------------|
| 1 | Master Dimmer | 0-255 | Global intensity |
| 2 | Red | 0-255 | Primary color R |
| 3 | Green | 0-255 | Primary color G |
| 4 | Blue | 0-255 | Primary color B |
| 5 | White | 0-255 | Primary color W (RGBW) |
| 6 | Amber | 0-255 | Primary color A (RGBWA) |
| 7 | UV | 0-255 | UV channel |
| 8 | Strobe | 0-255 | 0=off, 1-255=speed |
| 9 | Pan | 0-255 | Coarse pan |
| 10 | Pan Fine | 0-255 | Fine pan (16-bit) |
| 11 | Tilt | 0-255 | Coarse tilt |
| 12 | Tilt Fine | 0-255 | Fine tilt (16-bit) |
| 13 | Movement Speed | 0-255 | Pan/tilt speed |
| 14 | Gobo | 0-255 | Gobo selection |
| 15 | Gobo Rotation | 0-255 | Gobo rotation speed |
| 16 | Prism | 0-255 | Prism on/rotation |
| 17-24 | Reserved | - | Future use |
| 25-32 | Band Energy 1-8 | 0-255 | Frequency bands |
| 33 | BPM High | 0-255 | BPM MSB |
| 34 | BPM Low | 0-255 | BPM LSB (BPM = High*256 + Low)/100 |
| 35 | Beat Phase | 0-255 | Phase in beat cycle |
| 36 | Mood Arousal | 0-255 | Arousal 0-1 mapped |
| 37 | Mood Valence | 0-255 | Valence 0-1 mapped |
| 38-40 | Secondary RGB | 0-255 | Secondary color |
| 41-48 | Trigger States | 0-255 | Bit-packed triggers |

### Art-Net Packet Structure

```cpp
struct ArtDmxPacket {
    char id[8] = "Art-Net";      // Protocol ID
    uint16_t opCode = 0x5000;    // ArtDmx
    uint16_t protVer = 14;       // Protocol version
    uint8_t sequence;            // Sequence number (0-255)
    uint8_t physical;            // Physical port
    uint16_t universe;           // Universe (little-endian!)
    uint16_t length;             // Data length (big-endian!)
    uint8_t data[512];           // DMX data
};

class ArtNetOutput {
    int socket;
    sockaddr_in destAddr;
    uint8_t sequence = 0;

    void send(int universe, const uint8_t* data, int length) {
        ArtDmxPacket packet;
        packet.sequence = sequence++;
        packet.universe = universe;  // Note: little-endian
        packet.length = htons(length);  // Note: big-endian
        memcpy(packet.data, data, length);

        sendto(socket, &packet, 18 + length, 0,
               (sockaddr*)&destAddr, sizeof(destAddr));
    }
};
```

### Broadcast vs Unicast

```cpp
// Broadcast (default) - all devices on network receive
destAddr.sin_addr.s_addr = htonl(INADDR_BROADCAST);

// Unicast (specific device)
inet_pton(AF_INET, "192.168.1.100", &destAddr.sin_addr);

// Art-Net broadcast subnet
// 2.x.x.x or 10.x.x.x are common Art-Net subnets
```

## sACN (E1.31) Output

### Protocol Specification

ANSI E1.31-2018 (Streaming ACN)

```
Port:        5568 (UDP)
Multicast:   239.255.x.x (universe-based)
Unicast:     Supported
Priority:    0-200 (default 100)
```

### Multicast Addressing

```
Universe 1:     239.255.0.1
Universe 256:   239.255.1.0
Universe 63999: 239.255.249.255

Formula: 239.255.(universe >> 8).(universe & 0xFF)
```

### Packet Structure

```cpp
struct sACNPacket {
    // Root Layer (38 bytes)
    uint16_t preambleSize = 0x0010;
    uint16_t postambleSize = 0x0000;
    char acnPacketId[12] = "ASC-E1.17\0\0\0";
    uint16_t flagsAndLength;
    uint32_t vector = 0x00000004;  // VECTOR_ROOT_E131_DATA
    char cid[16];                   // Component ID (UUID)

    // Framing Layer (77 bytes)
    uint16_t framingFlagsLength;
    uint32_t framingVector = 0x00000002;  // VECTOR_E131_DATA_PACKET
    char sourceName[64];
    uint8_t priority = 100;
    uint16_t syncAddress = 0;
    uint8_t sequenceNumber;
    uint8_t options = 0;
    uint16_t universe;

    // DMP Layer (523 bytes max)
    uint16_t dmpFlagsLength;
    uint8_t dmpVector = 0x02;      // VECTOR_DMP_SET_PROPERTY
    uint8_t addressType = 0xA1;
    uint16_t firstPropertyAddr = 0;
    uint16_t addressIncrement = 1;
    uint16_t propertyValueCount;    // 1 + DMX channels
    uint8_t startCode = 0;
    uint8_t dmxData[512];
};
```

### Implementation

```cpp
class sACNOutput {
    int socket;
    char cid[16];  // Unique component ID
    uint8_t sequence = 0;

    void sendUniverse(int universe, const uint8_t* data, int length, int priority = 100) {
        sACNPacket packet;

        // Set flags and lengths
        int totalLength = 126 + length;
        packet.flagsAndLength = htons(0x7000 | (totalLength - 16));
        packet.framingFlagsLength = htons(0x7000 | (totalLength - 38));
        packet.dmpFlagsLength = htons(0x7000 | (11 + length));

        memcpy(packet.cid, cid, 16);
        strcpy(packet.sourceName, "LuminaMix");
        packet.priority = priority;
        packet.sequenceNumber = sequence++;
        packet.universe = htons(universe);
        packet.propertyValueCount = htons(1 + length);
        memcpy(packet.dmxData, data, length);

        // Multicast address
        sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_port = htons(5568);
        uint32_t ip = 0xEFFF0000 | universe;  // 239.255.x.x
        addr.sin_addr.s_addr = htonl(ip);

        sendto(socket, &packet, 126 + length, 0,
               (sockaddr*)&addr, sizeof(addr));
    }
};
```

## OSC Output

### Namespace Design

```
/lumina/                         Root namespace
├── master/                      Master controls
│   ├── intensity    [0.0-1.0]   Global intensity
│   ├── color        [h,s,v]     Primary HSV
│   ├── rgb          [r,g,b]     Primary RGB (0-1)
│   ├── movement     [0.0-1.0]   Movement speed
│   └── strobe       [0.0-1.0]   Strobe rate
│
├── mood/                        Mood analysis
│   ├── arousal      [0.0-1.0]   Arousal level
│   ├── valence      [0.0-1.0]   Valence level
│   ├── quadrant     [i]         0-3 quadrant index
│   ├── confidence   [0.0-1.0]   Detection confidence
│   └── name         [s]         "euphoric"/"aggressive"/etc
│
├── analysis/                    Audio analysis
│   ├── rms          [0.0-1.0]   RMS level
│   ├── peak         [0.0-1.0]   Peak level
│   ├── bands        [f,f,f...] 8 band energies
│   ├── centroid     [0.0-1.0]   Spectral centroid
│   ├── flux         [0.0-1.0]   Spectral flux
│   ├── bpm          [f]         Current BPM
│   ├── beat_phase   [0.0-1.0]   Phase in beat
│   └── bar_phase    [0.0-1.0]   Phase in bar
│
├── trigger/                     Event triggers
│   ├── beat         [velocity]  Beat trigger
│   ├── downbeat     [velocity]  Bar start
│   ├── kick         [velocity]  Kick hit
│   ├── snare        [velocity]  Snare hit
│   ├── drop         []          Drop detected
│   └── buildup      [0.0-1.0]   Build-up progress
│
├── stem/[n]/                    Per-stem controls (n=1-6)
│   ├── level        [0.0-1.0]   Stem level
│   ├── trigger      [velocity]  Stem trigger
│   └── active       [0/1]       Stem active
│
└── config/                      Configuration
    ├── mode         [s]         "master"/"stem"
    └── protocol     [s]         Active output protocol
```

### OSC Bundle for Frame Updates

```cpp
void sendOSCFrame(const LightingParams& params, const FeatureVector& features) {
    OSCBundle bundle;
    bundle.setTimeTag(OSCTimeTag::immediate());

    // Master controls
    bundle.addMessage("/lumina/master/intensity", params.intensity);
    bundle.addMessage("/lumina/master/color",
                      params.color.h, params.color.s, params.color.v);
    bundle.addMessage("/lumina/master/rgb",
                      params.r, params.g, params.b);

    // Mood
    bundle.addMessage("/lumina/mood/arousal", mood.arousal);
    bundle.addMessage("/lumina/mood/valence", mood.valence);
    bundle.addMessage("/lumina/mood/quadrant", (int)mood.quadrant);

    // Analysis (bands as array)
    bundle.addMessage("/lumina/analysis/bands",
                      features.bandEnergy, 8);
    bundle.addMessage("/lumina/analysis/bpm", features.bpm);
    bundle.addMessage("/lumina/analysis/beat_phase", features.beatPhase);

    sender.send(bundle);
}
```

### OSC Implementation

```cpp
class OSCOutput {
    int socket;
    sockaddr_in destAddr;

    void sendFloat(const char* address, float value) {
        char buffer[256];
        int len = 0;

        // Address (null-padded to 4-byte boundary)
        int addrLen = strlen(address) + 1;
        int padLen = (4 - (addrLen % 4)) % 4;
        memcpy(buffer + len, address, addrLen);
        len += addrLen;
        memset(buffer + len, 0, padLen);
        len += padLen;

        // Type tag
        const char* typeTag = ",f";
        int typeLen = 4;  // ",f\0\0"
        memcpy(buffer + len, typeTag, 2);
        len += 2;
        buffer[len++] = 0;
        buffer[len++] = 0;

        // Data (big-endian float)
        uint32_t* intVal = (uint32_t*)&value;
        uint32_t bigEndian = htonl(*intVal);
        memcpy(buffer + len, &bigEndian, 4);
        len += 4;

        sendto(socket, buffer, len, 0,
               (sockaddr*)&destAddr, sizeof(destAddr));
    }
};
```

## Protocol Selection Guide

| Requirement | Recommended Protocol |
|-------------|---------------------|
| Legacy equipment | MIDI |
| Professional installation | Art-Net or sACN |
| Modern software (TouchDesigner, Resolume) | OSC |
| Broadcast to multiple devices | sACN (multicast) |
| Low latency triggers | MIDI or OSC |
| High channel count | Art-Net or sACN |
| Complex data types | OSC |

## Network Configuration

### Recommended Setup

```
┌─────────────────────────────────────────────────────────────────┐
│                     Network Topology                            │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  ┌─────────┐                         ┌──────────────────┐      │
│  │   DAW   │                         │  Lighting Desk   │      │
│  │ Computer├─────┐                   │  (Art-Net Node)  │      │
│  └─────────┘     │                   └────────┬─────────┘      │
│                  │                            │                 │
│             ┌────▼────┐                       │                 │
│             │ Gigabit │                       │                 │
│             │ Switch  ├───────────────────────┘                 │
│             └────┬────┘                                         │
│                  │                                              │
│      ┌───────────┼───────────┐                                 │
│      │           │           │                                 │
│  ┌───▼───┐   ┌───▼───┐   ┌───▼───┐                            │
│  │ Node  │   │ Node  │   │ Node  │   (Art-Net/sACN nodes)     │
│  │   1   │   │   2   │   │   3   │                            │
│  └───┬───┘   └───┬───┘   └───┬───┘                            │
│      │           │           │                                 │
│   Fixtures    Fixtures    Fixtures                             │
│                                                                 │
└─────────────────────────────────────────────────────────────────┘
```

### IP Configuration

```
Art-Net Primary:   2.x.x.x/8 or 10.x.x.x/8
sACN:              Any subnet (multicast)
OSC:               Any subnet (unicast typically)

Recommended:
- DAW Computer:     2.0.0.1
- Lighting Desk:    2.0.0.2
- Art-Net Nodes:    2.0.0.10-250
- Subnet Mask:      255.0.0.0
```

## Frame Rate and Timing

| Protocol | Max Frame Rate | Recommended Rate | Notes |
|----------|----------------|------------------|-------|
| MIDI CC | ~1000 msg/sec | 40 Hz | Rate limit to avoid buffer overflow |
| Art-Net | 44 Hz | 40 Hz | DMX spec limitation |
| sACN | 44 Hz | 40 Hz | DMX spec limitation |
| OSC | Unlimited | 60 Hz | Network bandwidth dependent |

### Timing Implementation

```cpp
class OutputScheduler {
    std::chrono::steady_clock::time_point lastSend;
    int frameRateHz = 40;

    bool shouldSend() {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - lastSend
        ).count();

        if (elapsed >= 1000 / frameRateHz) {
            lastSend = now;
            return true;
        }
        return false;
    }
};
```
