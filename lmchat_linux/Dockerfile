# Dockerfile - builds lmchat for ELKS / 8088
#
# Strategy:
#   1. Base Ubuntu 22.04 (glibc) — no apt to Ubuntu mirrors
#   2. Unpack ia16 toolchain from linuxbin/*.deb (see linuxbin/README.txt)
#   3. Fetch ELKS v0.9.0 source over HTTPS (GitHub)
#   4. Stage toolchain: ia16 + ELKS tree (no app source) — tag lmchat-toolchain
#   5. Stage builder: COPY src + make; optional full image for baked binary
#
# The output file is a native ELKS executable ready to copy to target.
# On Apple Silicon build with: docker build --platform linux/amd64 ...

FROM ubuntu:22.04 AS toolchain

# ── ia16 toolchain from host (Launchpad .debs in linuxbin/) ─────────
COPY linuxbin/ /tmp/linuxbin/
RUN set -e; \
    count="$(find /tmp/linuxbin -maxdepth 1 -name '*.deb' | wc -l)"; \
    if [ "$count" -lt 1 ]; then \
      echo "linuxbin/: add at least one *.deb — see linuxbin/README.txt"; \
      exit 1; \
    fi; \
    find /tmp/linuxbin -maxdepth 1 -name '*.deb' -exec dpkg-deb -x {} / \; && \
    rm -rf /tmp/linuxbin

# Host libs for ia16-elf-gcc’s cc1 (matches gcc-ia16-elf Depends; not in minimal ubuntu).
# Fetched as plain .deb URLs — no apt. Jammy amd64 pool on archive.ubuntu.com:
ADD http://archive.ubuntu.com/ubuntu/pool/main/g/gmp/libgmp10_6.2.1+dfsg-3ubuntu1_amd64.deb /tmp/udeb/
ADD http://archive.ubuntu.com/ubuntu/pool/main/m/mpfr4/libmpfr6_4.1.0-3build3_amd64.deb /tmp/udeb/
ADD http://archive.ubuntu.com/ubuntu/pool/main/m/mpclib3/libmpc3_1.2.1-2build1_amd64.deb /tmp/udeb/
RUN dpkg-deb -x /tmp/udeb/libgmp10_6.2.1+dfsg-3ubuntu1_amd64.deb / && \
    dpkg-deb -x /tmp/udeb/libmpfr6_4.1.0-3build3_amd64.deb / && \
    dpkg-deb -x /tmp/udeb/libmpc3_1.2.1-2build1_amd64.deb / && \
    rm -rf /tmp/udeb

RUN ia16-elf-gcc --version

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends make && \
    rm -rf /var/lib/apt/lists/*

# ── ELKS v0.9.0 headers / tree (HTTPS only) ────────────────────────
ADD https://github.com/ghaerr/elks/archive/refs/tags/v0.9.0.tar.gz /tmp/elks.tar.gz
RUN mkdir -p /build && tar -xzf /tmp/elks.tar.gz -C /build && rm -f /tmp/elks.tar.gz

ENV TOPDIR=/build/elks-0.9.0
ENV PATH="/build/elks-0.9.0/cross/bin:${PATH}"

# Optional: partial libc build for extra headers (needs make — skipped;
# elks-libc-gcc-ia16-elf deb + tarball headers are enough for lmchat.)

# ── App: compile in image (buildfile.sh uses toolchain + bind-mount instead) ──
FROM toolchain AS builder
COPY src/ /build/src/
WORKDIR /build/src
ENV CFLAGS="-melks -mcmodel=small -mtune=i8086 -Os -Wall"
ENV CC=ia16-elf-gcc
RUN make

# ── copy baked binary at container run (default target = builder) ───
CMD ["sh", "-c", "cp /build/src/lmchat /output/lmchat && echo \"Build complete: /output/lmchat is ready for ELKS.\""]
