# armv7 userland matching the Miyoo Mini's glibc 2.28, with stock SDL 1.2
# (dummy/disk drivers) to run the cross-compiled binary under emulation.
FROM --platform=linux/arm/v7 debian:buster
RUN printf '%s\n' \
      "deb http://archive.debian.org/debian buster main" \
      "deb http://archive.debian.org/debian-security buster/updates main" \
      > /etc/apt/sources.list \
 && apt-get update \
 && apt-get install -y libsdl1.2debian procps \
 && rm -rf /var/lib/apt/lists/*
