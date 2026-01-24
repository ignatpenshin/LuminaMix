FROM mcr.microsoft.com/devcontainers/cpp:1-ubuntu-24.04

# Install JUCE dependencies and build tools
RUN apt-get update && export DEBIAN_FRONTEND=noninteractive \
    && apt-get -y install --no-install-recommends \
        cmake \
        ninja-build \
        # ALSA
        libasound2-dev \
        # JACK
        libjack-jackd2-dev \
        # Freetype
        libfreetype6-dev \
        # X11
        libx11-dev \
        libxcomposite-dev \
        libxcursor-dev \
        libxext-dev \
        libxinerama-dev \
        libxrandr-dev \
        libxrender-dev \
        # OpenGL
        libgl1-mesa-dev \
        # WebKit (for JUCE web browser component)
        libwebkit2gtk-4.1-dev \
        # Curl (optional)
        libcurl4-openssl-dev \
        # pkg-config
        pkg-config \
    && apt-get autoremove -y && apt-get clean -y \
    && rm -rf /var/lib/apt/lists/*
