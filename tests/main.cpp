// Catch2 main is provided by Catch2::Catch2WithMain
// This file is kept for potential future customization

#include <catch2/catch_session.hpp>

int main(int argc, char* argv[])
{
    return Catch::Session().run(argc, argv);
}
