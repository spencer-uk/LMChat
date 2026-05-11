#!/bin/sh
set -e
# Heavy layers end at stage "toolchain"; tag survives failed app compile.
# buildfile only needs toolchain + bind-mounted src + make (see Dockerfile).
TOOLCHAIN=lmchat-toolchain

if ! docker image inspect "$TOOLCHAIN" >/dev/null 2>&1; then
	echo "Image $TOOLCHAIN not found — docker build --target toolchain (needs linuxbin/*.deb — see linuxbin/README.txt)..."
	docker build --platform linux/amd64 --target toolchain -t "$TOOLCHAIN" .
else
	echo "Image $TOOLCHAIN exists — skipping heavy docker build."
fi

mkdir -p output
docker run --rm --platform linux/amd64 \
	-v "$(pwd)/src:/build/src" \
	-v "$(pwd)/output:/output" \
	"$TOOLCHAIN" \
	sh -c 'cd /build/src && make && cp lmchat /output/lmchat && echo "output/lmchat ready."'
