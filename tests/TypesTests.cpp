#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "common/Types.h"

using namespace LuminaMix;
using Catch::Approx;

TEST_CASE("HSV to RGB conversion", "[types][color]")
{
    SECTION("Red (0 degrees)")
    {
        HSV hsv{0.0f, 1.0f, 1.0f};
        RGB rgb = hsvToRgb(hsv);

        REQUIRE(rgb.r == Approx(1.0f));
        REQUIRE(rgb.g == Approx(0.0f));
        REQUIRE(rgb.b == Approx(0.0f));
    }

    SECTION("Green (120 degrees)")
    {
        HSV hsv{120.0f, 1.0f, 1.0f};
        RGB rgb = hsvToRgb(hsv);

        REQUIRE(rgb.r == Approx(0.0f));
        REQUIRE(rgb.g == Approx(1.0f));
        REQUIRE(rgb.b == Approx(0.0f));
    }

    SECTION("Blue (240 degrees)")
    {
        HSV hsv{240.0f, 1.0f, 1.0f};
        RGB rgb = hsvToRgb(hsv);

        REQUIRE(rgb.r == Approx(0.0f));
        REQUIRE(rgb.g == Approx(0.0f));
        REQUIRE(rgb.b == Approx(1.0f));
    }

    SECTION("White (saturation 0)")
    {
        HSV hsv{180.0f, 0.0f, 1.0f};
        RGB rgb = hsvToRgb(hsv);

        REQUIRE(rgb.r == Approx(1.0f));
        REQUIRE(rgb.g == Approx(1.0f));
        REQUIRE(rgb.b == Approx(1.0f));
    }

    SECTION("Black (value 0)")
    {
        HSV hsv{60.0f, 1.0f, 0.0f};
        RGB rgb = hsvToRgb(hsv);

        REQUIRE(rgb.r == Approx(0.0f));
        REQUIRE(rgb.g == Approx(0.0f));
        REQUIRE(rgb.b == Approx(0.0f));
    }

    SECTION("Yellow (60 degrees)")
    {
        HSV hsv{60.0f, 1.0f, 1.0f};
        RGB rgb = hsvToRgb(hsv);

        REQUIRE(rgb.r == Approx(1.0f));
        REQUIRE(rgb.g == Approx(1.0f));
        REQUIRE(rgb.b == Approx(0.0f));
    }
}

TEST_CASE("Mood quadrant to string", "[types][mood]")
{
    REQUIRE(std::string(moodQuadrantToString(MoodQuadrant::Euphoric)) == "euphoric");
    REQUIRE(std::string(moodQuadrantToString(MoodQuadrant::Aggressive)) == "aggressive");
    REQUIRE(std::string(moodQuadrantToString(MoodQuadrant::Chill)) == "chill");
    REQUIRE(std::string(moodQuadrantToString(MoodQuadrant::Melancholic)) == "melancholic");
}

TEST_CASE("FeatureVector default initialization", "[types][feature]")
{
    FeatureVector fv;

    SECTION("Band energies are zero")
    {
        for (size_t i = 0; i < fv.bandEnergy.size(); ++i)
        {
            REQUIRE(fv.bandEnergy[i] == 0.0f);
        }
    }

    SECTION("Spectral features are zero")
    {
        REQUIRE(fv.spectralCentroid == 0.0f);
        REQUIRE(fv.spectralFlux == 0.0f);
        REQUIRE(fv.spectralFlatness == 0.0f);
    }

    SECTION("BPM has default value")
    {
        REQUIRE(fv.bpm == 120.0f);
    }

    SECTION("Chroma is 12 elements")
    {
        REQUIRE(fv.chroma.size() == 12);
    }
}

TEST_CASE("MoodState default initialization", "[types][mood]")
{
    MoodState mood;

    REQUIRE(mood.arousal == 0.5f);
    REQUIRE(mood.valence == 0.5f);
    REQUIRE(mood.quadrant == MoodQuadrant::Chill);
    REQUIRE(mood.confidence == 0.0f);
}

TEST_CASE("AnalysisFrame alignment", "[types][performance]")
{
    REQUIRE(alignof(AnalysisFrame) == 64);
    REQUIRE(sizeof(AnalysisFrame) % 64 == 0);
}
