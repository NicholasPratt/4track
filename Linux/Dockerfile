# Build environment for the Linux version of Hachi Studio (Debian 13, the base the appliance
# image will use too). From the repository root:
#   docker build -t hachi-linux Linux
#   docker run --rm -v "$PWD":/src -w /src hachi-linux Linux/build.sh
FROM debian:trixie

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential clang lld cmake ninja-build pkg-config git ca-certificates \
        libasound2-dev libjack-jackd2-dev \
        libfreetype-dev libfontconfig1-dev \
        libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxi-dev libxinerama-dev libxrandr-dev libxrender-dev \
        libgl-dev \
        libmp3lame-dev libmpg123-dev \
        xvfb xauth fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*

# Clang, like the Mac build: GCC rejects some of JUCE's SIMD templates that Clang accepts.
ENV CC=clang CXX=clang++
