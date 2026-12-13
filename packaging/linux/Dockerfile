# Build environment for the Linux package: Ubuntu 22.04 (glibc 2.35), so the
# plug-ins also run on older distributions than the one they are built on.
# xvfb: the editor tests in ctest get a virtual display.
FROM ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        g++ make ninja-build git ca-certificates python3-pip pkg-config file \
        libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev \
        libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
        libxrandr-dev libxrender-dev libxi-dev libgl1-mesa-dev libcurl4-openssl-dev \
        xvfb xauth \
    && pip3 install --no-cache-dir "cmake>=3.25,<4" \
    && rm -rf /var/lib/apt/lists/*
