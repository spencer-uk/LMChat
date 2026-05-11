#!/bin/sh
# build.sh  -  build lmchat.exe inside Docker and copy to ./output/
# Run from the project root (the directory containing Dockerfile).
set -e

IMAGE=lmchat-dos-build

echo "=== Building Docker image (Fedora 38 + Open Watcom 1.9 via unzip extract) ==="
docker build --platform linux/amd64 -t "${IMAGE}" .

echo ""
echo "=== Extracting lmchat.exe to ./output/ ==="
mkdir -p output
docker run --platform linux/amd64 --rm -v "$(pwd)/output:/build/output" "${IMAGE}"

echo ""
echo "Done.  Binary is at: ./output/lmchat.exe"
ls -lh output/lmchat.exe
