#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <algorithm>

#include "common/Constants.h"

using namespace LuminaMix::DSPConstants;
using Catch::Approx;

TEST_CASE("FFT configuration constants", "[constants][fft]")
{
    SECTION("FFT size is power of 2")
    {
        REQUIRE((FFT_SIZE & (FFT_SIZE - 1)) == 0);
    }

    SECTION("Hop size provides overlap")
    {
        REQUIRE(HOP_SIZE < FFT_SIZE);
        float overlap = 1.0f - static_cast<float>(HOP_SIZE) / FFT_SIZE;
        REQUIRE(overlap == Approx(0.75f));
    }

    SECTION("Frequency resolution is correct")
    {
        float expectedResolution = DEFAULT_SAMPLE_RATE / FFT_SIZE;
        REQUIRE(FREQ_RESOLUTION == Approx(expectedResolution));
    }

    SECTION("Number of bands is 8")
    {
        REQUIRE(NUM_BANDS == 8);
        REQUIRE(BAND_DEFINITIONS.size() == NUM_BANDS);
    }
}

TEST_CASE("Band definitions cover frequency range", "[constants][bands]")
{
    SECTION("Bands are contiguous")
    {
        for (size_t i = 1; i < BAND_DEFINITIONS.size(); ++i)
        {
            REQUIRE(BAND_DEFINITIONS[i].binStart == BAND_DEFINITIONS[i - 1].binEnd);
        }
    }

    SECTION("First band starts at audible frequencies")
    {
        REQUIRE(BAND_DEFINITIONS[0].freqLow == Approx(20.0f));
    }

    SECTION("Last band extends to high frequencies")
    {
        REQUIRE(BAND_DEFINITIONS[NUM_BANDS - 1].freqHigh == Approx(20000.0f));
    }
}

TEST_CASE("A-weighting coefficients", "[constants][bands]")
{
    REQUIRE(A_WEIGHT_COEFFICIENTS.size() == NUM_BANDS);

    SECTION("Mid frequencies have highest weight")
    {
        float maxWeight = *std::max_element(A_WEIGHT_COEFFICIENTS.begin(),
                                            A_WEIGHT_COEFFICIENTS.end());
        REQUIRE(A_WEIGHT_COEFFICIENTS[4] == maxWeight);  // Upper-mid
    }

    SECTION("Sub-bass has lowest weight")
    {
        float minWeight = *std::min_element(A_WEIGHT_COEFFICIENTS.begin(),
                                            A_WEIGHT_COEFFICIENTS.end());
        REQUIRE(A_WEIGHT_COEFFICIENTS[0] == minWeight);
    }
}

TEST_CASE("dB conversion functions", "[constants][utility]")
{
    SECTION("Unity gain is 0 dB")
    {
        REQUIRE(linearToDb(1.0f) == Approx(0.0f));
        REQUIRE(dbToLinear(0.0f) == Approx(1.0f));
    }

    SECTION("-6 dB is approximately half")
    {
        REQUIRE(dbToLinear(-6.0f) == Approx(0.5f).margin(0.02f));
    }

    SECTION("+6 dB is approximately double")
    {
        REQUIRE(dbToLinear(6.0f) == Approx(2.0f).margin(0.05f));
    }

    SECTION("Round trip conversion")
    {
        float original = 0.7f;
        float db = linearToDb(original);
        float back = dbToLinear(db);
        REQUIRE(back == Approx(original));
    }
}

TEST_CASE("MIDI/frequency conversion", "[constants][utility]")
{
    SECTION("A4 is 440 Hz")
    {
        REQUIRE(midiToFreq(69.0f) == Approx(440.0f));
        REQUIRE(freqToMidi(440.0f) == Approx(69.0f));
    }

    SECTION("Octave is 12 semitones")
    {
        float a4 = midiToFreq(69.0f);
        float a5 = midiToFreq(81.0f);
        REQUIRE(a5 == Approx(a4 * 2.0f));
    }

    SECTION("Middle C (C4) is MIDI note 60")
    {
        float c4 = midiToFreq(60.0f);
        REQUIRE(c4 == Approx(261.63f).margin(0.1f));
    }
}

TEST_CASE("Normalization function", "[constants][utility]")
{
    SECTION("Values at bounds")
    {
        REQUIRE(normalize(0.0f, 0.0f, 1.0f) == Approx(0.0f));
        REQUIRE(normalize(1.0f, 0.0f, 1.0f) == Approx(1.0f));
    }

    SECTION("Mid value")
    {
        REQUIRE(normalize(50.0f, 0.0f, 100.0f) == Approx(0.5f));
    }

    SECTION("Clamping below min")
    {
        REQUIRE(normalize(-10.0f, 0.0f, 100.0f) == Approx(0.0f));
    }

    SECTION("Clamping above max")
    {
        REQUIRE(normalize(150.0f, 0.0f, 100.0f) == Approx(1.0f));
    }
}

TEST_CASE("Linear interpolation", "[constants][utility]")
{
    SECTION("t=0 returns a")
    {
        REQUIRE(lerp(10.0f, 20.0f, 0.0f) == Approx(10.0f));
    }

    SECTION("t=1 returns b")
    {
        REQUIRE(lerp(10.0f, 20.0f, 1.0f) == Approx(20.0f));
    }

    SECTION("t=0.5 returns midpoint")
    {
        REQUIRE(lerp(10.0f, 20.0f, 0.5f) == Approx(15.0f));
    }
}

TEST_CASE("BPM range constants", "[constants][bpm]")
{
    REQUIRE(BPM_MIN == 60.0f);
    REQUIRE(BPM_MAX == 200.0f);
    REQUIRE(BPM_MIN < BPM_MAX);
}

TEST_CASE("Key profiles have 12 elements", "[constants][harmonic]")
{
    REQUIRE(MAJOR_KEY_PROFILE.size() == 12);
    REQUIRE(MINOR_KEY_PROFILE.size() == 12);
}

TEST_CASE("Output rate constants", "[constants][output]")
{
    REQUIRE(OUTPUT_RATE_HZ == 40.0f);
    REQUIRE(OUTPUT_INTERVAL_MS == Approx(25.0f));
}

TEST_CASE("Protocol constants", "[constants][protocol]")
{
    SECTION("Art-Net")
    {
        REQUIRE(ArtNet::PORT == 6454);
        REQUIRE(ArtNet::OPCODE_DMX == 0x5000);
        REQUIRE(ArtNet::MAX_UNIVERSE_CHANNELS == 512);
    }

    SECTION("sACN")
    {
        REQUIRE(sACN::PORT == 5568);
        REQUIRE(sACN::DEFAULT_PRIORITY == 100);
    }

    SECTION("MIDI channels")
    {
        REQUIRE(MIDI::MASTER_CHANNEL == 7);
        REQUIRE(MIDI::TRIGGERS_CHANNEL == 11);
        REQUIRE(MIDI::PPQN == 24);
    }
}
