# The build image: Ubuntu 24.04 with its distro Wine (32-bit) and Python 3,
# objdump (binutils), which the reconstruction tools disassemble with, what
# the scripted playtest needs (Xvfb, xdotool, xwd, ImageMagick, Mesa), and
# 7-Zip (p7zip-full), with which build/discs.py unpacks the 7-Zip repack
# of the 2.2 patch, if that is the form you have (it uses the BCJ2 filter,
# which Python's lzma module does not have; Monolith's own zip needs
# nothing).
#
# The Makefile builds it as `shogosrc-build` and runs every step in a throwaway
# container with the checkout mounted at /repo, as the invoking user.
# Nothing from the repository, the toolchain or the game is in the image.
#
# The modern build's open-source middleware in ext/ is built with
# (build/ext.sh): Zig (ZIG_VERSION below), pinned to the version
# ext/openmiles declares -- the compiler for OpenMiles, and (`zig cc`, clang
# with its own mingw-w64 headers and libraries) the 32-bit Windows C
# cross-compiler for FFmpeg and our smackw32.dll; curl and xz-utils fetch
# and unpack it, and patch applies ext/patches/. Their layers come after the
# first one, so that it stays as it was. As in the references (avp2src,
# tron20src).
#
# Why a container: Wine is the only way to run the 2000-era compilers, and
# Ubuntu 24.04's Wine 9.0 is the one our other projects' builds are known to
# work with.
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive PYTHONDONTWRITEBYTECODE=1
RUN dpkg --add-architecture i386 \
 && apt-get update -qq \
 && apt-get install -y -qq \
        wine wine32:i386 \
        python3 binutils \
        xvfb xauth xdotool x11-apps imagemagick \
        libgl1:i386 libglu1-mesa:i386 libgl1-mesa-dri:i386 \
        procps make p7zip-full \
 && rm -rf /var/lib/apt/lists/*

RUN apt-get update -qq \
 && apt-get install -y -qq curl ca-certificates xz-utils patch \
 && rm -rf /var/lib/apt/lists/*

ARG ZIG_VERSION=0.17.1
ARG ZIG_SHA256=3581863e3cbcfd0fce0efc682ce7e9e93da96668a977791d356a26d2a7e9b17a
RUN curl -fsSL -o /tmp/zig.tar.xz \
        "https://ziglang.org/download/${ZIG_VERSION}/zig-x86_64-linux-${ZIG_VERSION}.tar.xz" \
 && echo "${ZIG_SHA256}  /tmp/zig.tar.xz" | sha256sum -c - \
 && mkdir /opt/zig && tar -C /opt/zig --strip-components=1 -xJf /tmp/zig.tar.xz \
 && ln -s /opt/zig/zig /usr/local/bin/zig && rm /tmp/zig.tar.xz

COPY entry.sh /usr/local/bin/shogosrc-entry
RUN chmod 755 /usr/local/bin/shogosrc-entry
ENTRYPOINT ["/usr/local/bin/shogosrc-entry"]
CMD ["bash"]
