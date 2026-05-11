linuxbin/ — vendored Ubuntu amd64 .deb packages for ia16-elf-gcc (offline / no apt)
===================================================================================

Place one or more *.deb files in this directory before `docker build`. The
Dockerfile unpacks every .deb with `dpkg-deb -x` into `/` (no apt, no Ubuntu
archive mirror).

Required (from TK Chia’s PPA, jammy amd64 — versions must match each other)
-------------------------------------------------------------------------------
1. binutils-ia16-elf_*_amd64.deb
2. gcc-ia16-elf_*_amd64.deb
3. libnewlib-ia16-elf_*_amd64.deb     (version must satisfy gcc-ia16-elf Depends)
4. elks-libc-gcc-ia16-elf_*_amd64.deb (for -melks)

Exact source URLs used for this project (Launchpad; HTTP 303 → launchpadlibrarian.net)
---------------------------------------------------------------------------------------
PPA index: https://launchpad.net/~tkchia/+archive/ubuntu/build-ia16/+packages

Per-file +files links (curl/wget should follow redirects; use -L if needed):

https://launchpad.net/~tkchia/+archive/ubuntu/build-ia16/+files/binutils-ia16-elf_2.39-20260423.22-ppa260423230~jammy_amd64.deb

https://launchpad.net/~tkchia/+archive/ubuntu/build-ia16/+files/gcc-ia16-elf_6.3.0-20260423.05-ppa260423073~jammy_amd64.deb

https://launchpad.net/~tkchia/+archive/ubuntu/build-ia16/+files/libnewlib-ia16-elf_2.4.0-20260316.15-stage1gcc6.3.0-20260423.05-binutils2.39-20260422.16-ppa260423060~jammy_amd64.deb

https://launchpad.net/~tkchia/+archive/ubuntu/build-ia16/+files/elks-libc-gcc-ia16-elf_0.9.0-20260419.14.4-stage1gcc6.3.0-20260423.05-binutils2.39-20260422.16-ppa260423071~jammy_amd64.deb

ELKS source tarball (Dockerfile ADD; GitHub):

https://github.com/ghaerr/elks/archive/refs/tags/v0.9.0.tar.gz

Tip: run  dpkg-deb -I gcc-ia16-elf_*_amd64.deb  on any Ubuntu box to see exact
Depends lines, then download matching .deb filenames from the same PPA publish
date.

On a machine where apt works, after adding the PPA you can also run:

  apt-get download binutils-ia16-elf gcc-ia16-elf libnewlib-ia16-elf elks-libc-gcc-ia16-elf

Then copy the resulting .deb files here.

Host runtime libs for cc1 (libgmp / libmpfr / libmpc): the Dockerfile ADDs these
official Jammy pool packages (no apt). Exact URLs:

http://archive.ubuntu.com/ubuntu/pool/main/g/gmp/libgmp10_6.2.1+dfsg-3ubuntu1_amd64.deb

http://archive.ubuntu.com/ubuntu/pool/main/m/mpfr4/libmpfr6_4.1.0-3build3_amd64.deb

http://archive.ubuntu.com/ubuntu/pool/main/m/mpclib3/libmpc3_1.2.1-2build1_amd64.deb

If `ia16-elf-gcc` still fails with another missing .so, add that .deb into
linuxbin/ (same pattern) or extend the Dockerfile ADD/RUN block.

Host architecture
-----------------
These packages are amd64. On Apple Silicon use:

  docker build --platform linux/amd64 --target toolchain -t lmchat-toolchain .
  (or from repo root:  ./buildfile.sh  — builds that image once, then make+copy.)

This README is small and is synced to editors; *.deb files are listed in
.cursorignore and .gitignore so they are not sent to Cursor or committed by default.
