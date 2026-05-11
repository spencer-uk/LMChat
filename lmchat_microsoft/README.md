# lmchat — LM Studio chat client for DOS / 8088

**Runs on 8088-class machines — including real IBM PC XTs and PCjrs from 1981.**

lmchat connects to an [LM Studio](https://lmstudio.ai/) (or any OpenAI-compatible)
server and lets you chat with an AI model from a DOS command prompt.

![lmchat on DOS talking to TII Falcon Mamba 7B](../screenshots/IMG_5946.jpg)

*lmchat v1.35 on the **Dubai PC XT clone**, chatting interactively with
**TII Falcon Mamba 7B** (UAE-made, MIT-licensed) served locally by LM Studio.*

---

## Requirements (DOS machine)

| Requirement | Notes |
|---|---|
| CPU | 8088 or better |
| RAM | ~200 KB free (mTCP + buffers) |
| DOS | MS-DOS / PC-DOS / FreeDOS 2.1 or newer |
| Network | Ethernet card with a **packet driver** loaded |
| Config | `MTCPCFG` environment variable pointing to your mTCP config file |

---

## Usage

```
lmchat <host> <port> <model> [prompt] [-i]

  host    IP address or hostname of the LM Studio server
  port    Port LM Studio listens on (default: 1234)
  model   Model identifier string (as shown in LM Studio)
  prompt  Optional initial prompt (quote it if it contains spaces)
  -i      Interactive / chat mode — keeps full conversation history

Examples:
  lmchat 192.168.1.1 1234 granite-3b "Hi!"
  lmchat 192.168.1.1 1234 llama3 -i
  lmchat 192.168.1.1 1234 llama3 "Hello, introduce yourself" -i
```

### Single-shot mode

Sends one message, prints the reply, exits.

```
C:\> lmchat 192.168.1.10 1234 granite-3b "What is the capital of France?"
AI>  The capital of France is Paris.
```

### Interactive mode (`-i`)

Keeps a running conversation. Full message history is sent each turn.
Type `quit`, `exit` or `bye` to leave.

```
C:\> lmchat 192.168.1.10 1234 llama3 -i
lmchat v1.0 - interactive mode  (type 'quit' or 'exit' to leave)
Model: llama3  Server: 192.168.1.10:1234

You> Tell me a DOS joke
AI>  Why did the programmer quit DOS? He couldn't find the EXIT!
You> quit
Goodbye.
```

---

## Building from source

### Prerequisites

- Docker (any recent version)
- The `mtcp/` source tree present at `./mtcp/` (see [Recreating `mtcp/`](#recreating-mtcp) below — the folder is kept out of Cursor's index via `.cursorignore`)

### Steps

```sh
git clone <this-repo>
cd lmchat_microsoft
chmod +x build.sh
./build.sh
```

The compiled `lmchat.exe` will appear in the `output/` folder.

### Recreating `mtcp/`

The build needs Michael B. Brutman's official mTCP source tree at
`./mtcp/`. A `sha256sum -c`-compatible manifest of all 114 files lives at
[`mtcp/mtcpfilelist.txt`](mtcp/mtcpfilelist.txt), with upstream download
URLs in the header. Quick path:

```sh
mkdir -p mtcp && cd mtcp
# Option A: Brutman's upstream zip
curl -LO http://www.brutman.com/mTCP/mTCP-src_2025-01-10.zip
unzip -q mTCP-src_2025-01-10.zip
# Option B: GitHub mirror (already in the right layout)
# git clone --depth 1 https://github.com/retrohun/mTCP tmp && mv tmp/* . && rm -rf tmp

shasum -a 256 -c mtcpfilelist.txt   # macOS
sha256sum    -c mtcpfilelist.txt    # Linux
```

All 114 files must report `OK` before you run `./build.sh`.

---

## Docker base image: why Fedora 38?

The build container uses **`fedora:38`** rather than Ubuntu or Debian.
Here is why that matters:

### The root problem: Open Watcom binaries are 32-bit glibc ELFs

The official Open Watcom v2 Linux tools (`wpp86`, `wlink`, `wmake`, etc.) are
pre-built **32-bit x86 ELF binaries** dynamically linked against **glibc**.
This creates two constraints:

1. The container must provide **32-bit glibc** (`glibc.i686`).
2. The container's glibc must be **ABI-compatible** with the version the
   tools were compiled against.

### Why Ubuntu/Debian fail

- Ubuntu 22.04 and Debian 12 have progressively changed how they expose
  multilib/32-bit support. The `libc6:i386` package and its interactions
  with `apt` and the dynamic linker have become unreliable in Docker
  contexts — missing symlinks, conflicting package pins, and broken
  `ld-linux.so.2` paths are common.
- Some Ubuntu versions outright refuse to install `libc6:i386` alongside
  `libc6` without manual `dpkg --add-architecture i386` dance that is
  fragile inside a Dockerfile `RUN` layer.

### Why Alpine does NOT work

Alpine Linux uses **musl libc**, not glibc. The Open Watcom binaries will
not run on musl without a compatibility shim (`gcompat`). Even with
`gcompat` installed, symbol mismatches cause crashes at runtime. Alpine is
not a viable option for running pre-built glibc binaries.

### Why Fedora works reliably

- Fedora uses glibc natively, so no shims are needed.
- `dnf` resolves 32-bit packages cleanly with `glibc.i686` — no
  architecture pinning or extra repository setup required.
- Fedora 38 ships glibc 2.37, which is new enough to satisfy Open Watcom
  but does not have the packaging instability seen in recent Ubuntu/Debian
  Docker images.
- The resulting image is predictable and reproducible across host platforms
  (Linux, macOS with Docker Desktop, Windows with WSL2/Docker Desktop).

### Summary table

| Base image | Works? | Reason |
|---|---|---|
| `fedora:38` | ✅ Yes | glibc + clean i686 multilib via dnf |
| `rockylinux:9` | ✅ Yes | Same glibc ecosystem as Fedora |
| `ubuntu:22.04` | ⚠️ Unreliable | i386 multilib setup brittle in Docker |
| `debian:12` | ⚠️ Unreliable | Same i386 multilib issues |
| `alpine:3` | ❌ No | musl libc — OW binaries will not run |

---

## What the Docker build does

1. Installs `glibc.i686` so 32-bit Open Watcom binaries can execute.
2. Downloads **official Open Watcom v2** (Linux x86 build) from the Open Watcom team releases.
3. Clones [retrohun/mTCP](https://github.com/retrohun/mTCP) and builds
   the large-model mTCP library (`mtcplibL.lib`) using `wmake`.
4. Compiles `lmchat.cpp` with:
   - `-ml` — large memory model (far code + far data)
   - `-0`  — 8088 target (no 286+ instructions generated)
   - `-zm` — one segment per function (avoids 64 KB segment overflow)
5. Links against the mTCP library to produce `lmchat.exe`.

---

## Source layout

```
lmchat/
├── Dockerfile          # Fedora 38 + official Open Watcom v2 build environment
├── build.sh            # Convenience script: docker build + run
├── output/             # lmchat.exe lands here after build
├── README.md
└── src/
    ├── lmchat.cpp      # Main source (HTTP POST + response parser)
    ├── jsmn.h          # JSON tokenizer — https://github.com/zserge/jsmn  (MIT)
    └── makefile        # wmake Makefile (Open Watcom, DOS large model)
```

---

## mTCP setup on DOS

1. Download mTCP from http://www.brutman.com/mTCP/
2. Load your Ethernet packet driver before running lmchat.
3. Create a minimal `mtcp.cfg`:
   ```
   PACKETINT 0x60
   HOSTNAME  mypc
   ```
4. Get an IP address:
   ```
   SET MTCPCFG=C:\MTCP\MTCP.CFG
   DHCP
   ```
5. Run lmchat as shown in the Usage section above.

---

## Protocol notes

lmchat uses **HTTP/1.0 POST** to `/v1/chat/completions` with a JSON body
matching the OpenAI chat completions format. Streaming is **disabled**
(`"stream": false`) — the full response arrives as one HTTP reply, which is
ideal for 8088 machines that cannot reliably stream-parse JSON in real time.

---

## Third-party components

| Component | Source | License |
|---|---|---|
| mTCP TCP/IP library | http://www.brutman.com/mTCP | GPL v3 |
| jsmn JSON tokenizer | https://github.com/zserge/jsmn | MIT |

---

## License

**GPL v3** — same as [mTCP](http://www.brutman.com/mTCP/), which this
program links against. Linking against a GPL v3 library places the
combined work under GPL v3. See [`LICENSE`](LICENSE) for the full text
(custom header + verbatim GNU GPL v3 from the FSF).

---

## Acknowledgements

- [LM Studio](https://lmstudio.ai/) — the local LLM runner this client
  talks to. Free of charge, runs entirely on your own hardware.
- [TII Falcon Mamba 7B](https://huggingface.co/tiiuae/falcon-mamba-7b-instruct)
  — the UAE-made Mamba-architecture LLM by the
  [Technology Innovation Institute](https://www.tii.ae/), released under
  the TII Falcon-Mamba 7B License (MIT-compatible). Runs locally with no
  cloud calls.
- [IBM Granite](https://www.ibm.com/granite) — IBM's open-weight Granite
  series of code-and-language models. Also used during development.
- [mTCP TCP/IP library](http://www.brutman.com/mTCP/) by Michael B.
  Brutman — GPL v3. The TCP stack that makes any of this possible on an
  8088.
- [retrohun/mTCP fork](https://github.com/retrohun/mTCP) — the buildable
  source mirror this Dockerfile clones for `wmake`.
- [jsmn JSON tokenizer](https://github.com/zserge/jsmn) by Serge Zaitsev
  — MIT. Embedded into `src/jsmn.h`.
- [Open Watcom v2](https://github.com/open-watcom/open-watcom-v2) — the
  16-bit C/C++ compiler used inside the Fedora 38 Docker image.
