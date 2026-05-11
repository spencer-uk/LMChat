# ============================================================================
# lmchat Dockerfile
# Builds lmchat.exe (DOS 8088 real-mode) using Open Watcom 1.9 on Linux.
#
# Base image: fedora:38
#
#   WHY FEDORA instead of Ubuntu/Debian?
#   -------------------------------------
#   The Open Watcom 1.9 Linux binaries (wpp, wlink, wmake, etc.) are
#   dynamically linked against glibc.  Ubuntu 22.04 and recent Debian images
#   ship glibc 2.35+ and have repeatedly broken compatibility with older
#   pre-built tool binaries due to changes in glibc symbol versioning and
#   the way apt handles multilib / 32-bit support.  Fedora ships a stable,
#   predictable glibc environment, its dnf package manager handles 32-bit
#   dependencies (glibc.i686) cleanly, and the base image is reliably
#   maintained.  Alpine would require gcompat shims for every glibc binary
#   and is not recommended.  Fedora is the safest glibc-based choice for
#   Open Watcom cross-compilation containers.
#
# Layout expected by this file:
#   ./src/          - lmchat.cpp, jsmn.h, lmchat.cfg, makefile
#   ./mtcp/         - official mTCP source tree (same layout as Brutman's zip)
#   ./output/       - produced lmchat.exe lands here (host-mounted volume)
#
# Build & run:
#   docker build -t lmchat-build .
#   docker run --rm -v "$(pwd)/output:/build/output" lmchat-build
# ============================================================================

# Force amd64: Open Watcom Linux binaries are 32-bit x86 (glibc.i686); Apple
# Silicon hosts must build/run this image under x86_64 emulation.
FROM --platform=linux/amd64 fedora:38

LABEL description="lmchat DOS 8088 build (Open Watcom 1.9, Fedora 38)"

# ---------------------------------------------------------------------------
# 1. System packages
#    - wget / unzip  : fetch Open Watcom installer
#    - glibc.i686    : 32-bit glibc for OW Linux x86 binaries (they are
#                      32-bit ELF even on a 64-bit host)
#    - libstdc++.i686: 32-bit C++ runtime (some OW tools need it)
# ---------------------------------------------------------------------------
RUN dnf install -y \
        wget \
        unzip \
        glibc.i686 \
        libstdc++.i686 \
    && dnf clean all

# ---------------------------------------------------------------------------
# 2. Open Watcom 1.9 - Linux x86 (32-bit) pre-built binaries
#
#    open-watcom-c-linux-1.9 is a self-extracting ZIP (ELF stub + zip payload).
#    Extract it with unzip directly to avoid executing the old installer binary
#    under emulation (which can crash on Apple Silicon Docker/qemu).
# ---------------------------------------------------------------------------
ARG OW_URL=https://openwatcom.org/ftp/install/open-watcom-c-linux-1.9

WORKDIR /opt
RUN wget -q "${OW_URL}" -O ow19.bin && \
    unzip -q ow19.bin -d watcom_tmp && \
    mkdir -p /opt/watcom && \
    mv watcom_tmp/binl   /opt/watcom/binl && \
    mv watcom_tmp/h      /opt/watcom/h && \
    mv watcom_tmp/lib286 /opt/watcom/lib286 && \
    mv watcom_tmp/lib386 /opt/watcom/lib386 && \
    chmod +x /opt/watcom/binl/* && \
    rm -rf watcom_tmp ow19.bin && \
    test -x /opt/watcom/binl/wmake && \
    test -x /opt/watcom/binl/wpp && \
    test -x /opt/watcom/binl/wlink && \
    echo "Open Watcom installed:" && \
    ls /opt/watcom/binl/wmake /opt/watcom/binl/wpp /opt/watcom/binl/wlink

# Open Watcom environment
ENV WATCOM=/opt/watcom
ENV PATH="${WATCOM}/binl:${PATH}"
ENV INCLUDE="${WATCOM}/h"
ENV EDPATH="${WATCOM}/eddat"

# ---------------------------------------------------------------------------
# 3. mTCP source (official tree from host ./mtcp — same as Brutman's release zip)
# ---------------------------------------------------------------------------
WORKDIR /build
COPY mtcp/ /build/mtcp/

# Brutman's tree is built on case-insensitive DOS; Linux needs every #include
# spelling.  Link each distinct "name.h" from sources to the real *.H file.
RUN cd /build/mtcp && \
    for inc in $(grep -Rho '#include "[^"]*"' TCPINC TCPLIB INCLUDE 2>/dev/null | \
                 sed 's/#include "//;s/"$//' | sort -u); do \
      for d in TCPINC INCLUDE; do \
        found=""; \
        for f in "$d"/*; do \
          [ -f "$f" ] || continue; \
          b=$(basename "$f"); \
          if [ "${b,,}" = "${inc,,}" ]; then found="$b"; break; fi; \
        done; \
        if [ -n "$found" ] && [ ! -e "$d/$inc" ]; then ln -sf "$found" "$d/$inc"; fi; \
      done; \
    done

ENV MTCP_SRC=/build/mtcp

# ---------------------------------------------------------------------------
# 4. lmchat source + build (HTGET-style: compile TCPLIB .cpp/.asm + lmchat.cpp)
# ---------------------------------------------------------------------------
COPY src/ /build/src/

WORKDIR /build/src

RUN wmake -f makefile MTCP_SRC="${MTCP_SRC}" && \
    echo "=== Build complete ===" && \
    ls -lh lmchat.exe

# ---------------------------------------------------------------------------
# 5. Default CMD: copy exe to the host-mounted output volume
# ---------------------------------------------------------------------------
RUN mkdir -p /build/output

CMD cp /build/src/lmchat.exe /build/output/ && \
    echo "lmchat.exe -> /build/output/" && \
    ls -lh /build/output/lmchat.exe
