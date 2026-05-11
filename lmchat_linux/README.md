# lmchat — LM Studio chat client for ELKS / 8088

HTTP client for [LM Studio](https://lmstudio.ai/) (OpenAI-compatible API),
targeting **8086 / 8088 / V20** CPUs running **ELKS v0.9.0** (the Embeddable
Linux Kernel Subset).

Copyright (c) 2026 Spencer. MIT-licensed. Third-party code (jsmn, ELKS
networking borrowings) — see [`LICENSE`](LICENSE).

![lmchat on ELKS talking to IBM Granite 3B](../screenshots/IMG_5952.jpg)

*lmchat on an IBM PC XT clone running ELKS, chatting with **IBM Granite 3B**
served locally by LM Studio.*

---

## Quick start

### 0. Vendor the toolchain (once)

Copy the four Ubuntu jammy amd64 `.deb` files for ia16-elf-gcc into
[`linuxbin/`](linuxbin/). The exact Launchpad URLs, SHA-256 hashes, and a
one-liner verification command are in
[`linuxbin/linuxfilelist.txt`](linuxbin/linuxfilelist.txt). Older notes
(troubleshooting, host runtime libs) are in
[`linuxbin/README.txt`](linuxbin/README.txt).

The `.deb` files are gitignored / cursorignored so they are never committed
or synced as huge blobs.

### 1. Build the toolchain image (once per machine)

The `Dockerfile` does not use apt for the ia16 debs; it unpacks
`linuxbin/*.deb` and fetches the ELKS source tarball from GitHub.

On Apple Silicon (or any non-amd64 host):

```sh
docker build --platform linux/amd64 --target toolchain -t lmchat-toolchain .
```

Day-to-day rebuilds:

```sh
./buildfile.sh
```

`buildfile.sh` skips the toolchain step if `lmchat-toolchain` already exists,
bind-mounts `src/`, runs make, and copies the binary to `output/lmchat`.

Optional full image (binary baked inside):

```sh
docker build --platform linux/amd64 -t lmchat-builder .
mkdir -p output
docker run --rm -v "$(pwd)/output:/output" lmchat-builder
```

The resulting `output/lmchat` is the ELKS binary. Copy it to your ELKS
machine via FTP, kermit, or a disk image.

### 2. Run on ELKS

```sh
chmod +x /bin/lmchat
lmchat 192.168.146.62 1234 granite-3b "Hello, who are you?"
```

Interactive single-line prompt (no last argument):

```sh
lmchat 192.168.146.62 1234 granite-3b
```

Continuous chat (until Ctrl+C or EOF):

```sh
lmchat 192.168.146.62 1234 granite-3b -i
```

---

## Usage

```
lmchat <host> <port> <model> [prompt|-i]

  host    IP address of the machine running LM Studio
  port    LM Studio server port (default: 1234)
  model   Model identifier shown in LM Studio (e.g. granite-3b)
  prompt  Optional. If omitted, lmchat reads one line from stdin (single turn).
  -i      Chat mode: repeat prompts until EOF on stdin or Ctrl+C (SIGINT).
          Each turn is one independent request (no prior-turn context in JSON).
```

---

## Prerequisites

- The four `ia16-elf-gcc` `.deb` packages in `linuxbin/` — see
  [`linuxbin/linuxfilelist.txt`](linuxbin/linuxfilelist.txt) for filenames,
  SHA-256 hashes, and download URLs.
- Docker (any recent version) on the build machine.
- LM Studio running on a reachable host with the server started
  (Developer tab → **Start Server**).
- No authentication needed by default; LM Studio accepts plain HTTP on
  port 1234.

---

## Files

| Path | Purpose |
|---|---|
| `src/lmchat.c` | Main program: prompt loop, JSON build, response parse |
| `src/net.c` | TCP connect/close (derived from ELKS `urlget/net.c`) |
| `src/http.c` | HTTP POST sender and response reader |
| `src/jsmn.h` | Embedded JSON tokenizer ([github.com/zserge/jsmn](https://github.com/zserge/jsmn)) |
| `src/Makefile` | Drives `ia16-elf-gcc` cross-compilation (local / non-Docker) |
| `linuxbin/` | Vendored `*.deb` for `ia16-elf-gcc` (see `linuxfilelist.txt`) |
| `Dockerfile` | Unpacks `linuxbin/` debs; HTTPS-fetches ELKS; compiles without apt |
| `LICENSE` | MIT license for lmchat and jsmn; acknowledgements |

---

## Troubleshooting

- **Build fails with `libmpc.so.3: cannot open shared object file`** — the
  Dockerfile now fetches `libgmp10`, `libmpfr6`, and `libmpc3` from
  `archive.ubuntu.com` (see `Dockerfile` and `linuxbin/README.txt`). If
  another `.so` is missing, extend that block.
- **Docker build fails with "no space left on device"** while unpacking
  `linuxbin/*.deb` — the toolchain is large (~50 MB+ compressed, much
  larger extracted). In Docker Desktop, increase the disk image size, run
  `docker system prune`, or remove old images, then rebuild.
- **`linuxbin/: add at least one *.deb`** — populate `linuxbin/` per
  [`linuxbin/linuxfilelist.txt`](linuxbin/linuxfilelist.txt).
- **`ia16-elf-gcc --version` fails** with a missing host `.so` — add that
  library's jammy amd64 `.deb` from packages.ubuntu.com into `linuxbin/`.
- **Docker build still needs network** for the GitHub ELKS tarball (`ADD`
  URL) unless you switch to a local `COPY` of the archive.
- **Older apt-based setups**: if "invalid signature" on Ubuntu/Debian
  mirrors appears, that is a network/proxy/Docker issue — try a different
  network, or `docker build --platform linux/amd64` on Apple Silicon.

---

## Notes

- The binary is compiled with `-mcmodel=small -mtune=i8086 -Os` for minimum
  size and compatibility with all IA-16 processors (8086, 8088, V20, V30,
  80186, 80286 real mode).
- The HTTP response buffer is 16 KB (headers + JSON). LM Studio adds extra
  fields, so very long assistant replies may still be truncated.
- `scripts/test_granite.sh` — `curl` LM Studio with the same API as
  lmchat; useful as a quick sanity check from a Linux box.
- Streaming is disabled (`"stream": false`) to keep the code simple — the
  full reply arrives as one HTTP response, which is easier to parse on a
  16-bit machine.

---

## License

MIT. See [`LICENSE`](LICENSE) for the full text plus jsmn and ELKS
attributions.

---

## Acknowledgements

- [LM Studio](https://lmstudio.ai/) — the local LLM runner this client talks to.
- [ELKS](https://github.com/ghaerr/elks) — the OS this binary runs on.
  `net.c` is derived from the `urlget` utility in `elkscmd/inet/urlget/`,
  originally by Michael Temari (2000) and ported to ELKS by Harry
  Kalogirou. ELKS is distributed under the GNU GPL v2.
- [jsmn](https://github.com/zserge/jsmn) by Serge Zaitsev — chosen because
  it is ~200 lines of C89, requires no dynamic allocation, has no external
  dependencies (not even libc), and a 64-entry token array costs only 512
  bytes on a 16-bit system.
- [ia16-elf-gcc / gcc-ia16](https://github.com/tkchia/gcc-ia16) by TK Chia
  — the cross-compiler that makes this build possible.
