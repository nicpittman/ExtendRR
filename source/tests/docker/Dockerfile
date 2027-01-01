# The test container for ExtendRR: the ARM compiler, the emulator, and the memory and race checkers.
# Built and used by tools/docker_test.sh. Holds no firmware, no keys and nothing of the player.
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    gcc gcc-arm-linux-gnueabi libc6-dev-armel-cross libc6-dev libasan8 libtsan2 libubsan1 \
    qemu-user-static ffmpeg lame python3 patch git ccache \
    && rm -rf /var/lib/apt/lists/*
