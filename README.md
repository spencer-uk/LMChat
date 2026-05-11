# lmchat

**The world's first [LM Studio](https://lmstudio.ai/) AI client built for
V20-class processors and fully IBM PC compatible machines.**

Two tiny chat clients — one for one for
**ELKS** (Embeddable Linux Kernel Subset) one for **MS-DOS / FreeDOS**  — that let a  IBM
PC XT compatible (8088, V20, or any IA-16 CPU) hold a real conversation
with a modern Large Language Model.

By Felipe Spencer Picada — 2026.

![Dubai PC XT clone chatting with TII Falcon Mamba 7B](screenshots/IMG_5946.jpg)

*The Dubai-built PC XT clone running the DOS build of `lmchat v1.35`,
mid-conversation with **TII Falcon Mamba 7B** over the local LAN.*

---

## The story

A IBM PC XT clone — designed and built in **Dubai**, powered by an
Intel 8088 (or a slightly racier NEC V20) - The processor the created the concept of Personal Computer. It cannot run a tokenizer.
It cannot hold a 7-billion-parameter model in memory. It cannot do
anything resembling matrix multiplication at a speed that matters.

But it _can_ open a TCP socket, send an HTTP POST, and read a JSON
response. That is all you need to chat with an LLM in 2026 — provided
the heavy lifting happens elsewhere.

`lmchat` makes that elsewhere a **local** machine on the same LAN
running [LM Studio](https://lmstudio.ai/). No cloud. No API key. No
subscription. No telemetry. Two LLMs in particular turbo-charge this XT
clone beyond what its designers could have imagined:

- **[TII Falcon Mamba 7B](https://huggingface.co/tiiuae/falcon-mamba-7b-instruct)**
  — built in the **United Arab Emirates** by the
  [Technology Innovation Institute](https://www.tii.ae/), Abu Dhabi.
  An open-weight Mamba-architecture model released under a permissive
  license. Local, free, fast.
- **[IBM Granite](https://www.ibm.com/granite)** — IBM's open Granite
  series of code-and-language models. Equally local, equally free, with
  an Apache 2.0 license.

Both models run on a separate machine on the LAN. The Dubai XT Clone just sends
HTTP. It is possibly the slowest piece of hardware in any conversation
it participates in, and that is fine. It works!

---

## What it actually does

```mermaid
flowchart LR
    XT["IBM PC XT clone<br/>8088 / V20<br/>(DOS or ELKS)"]
    XT -->|"HTTP/1.0 POST<br/>/v1/chat/completions"| LAN[Ethernet LAN]
    LAN --> LM["LM Studio server<br/>OpenAI-compatible API"]
    LM --> Falcon["TII Falcon Mamba 7B<br/>(UAE, TII)"]
    LM --> Granite["IBM Granite 3B<br/>(IBM)"]
    LM -->|"JSON reply"| LAN
    LAN --> XT
```

- The XT runs `lmchat` from a DOS prompt or an ELKS shell.
- `lmchat` opens a plain TCP connection to the LM Studio host on port
  1234 and POSTs an OpenAI-format chat completion.
- LM Studio returns the full reply as a single non-streamed JSON
  response (8088s cannot stream-parse JSON in real time).
- `lmchat` parses the JSON with [jsmn](https://github.com/zserge/jsmn)
  and prints the assistant's message.

That is the entire program.

---

## The two clients

### [`lmchat_microsoft/`](lmchat_microsoft/) — DOS / 8088

- Compiled with **Open Watcom v2** in a Fedora 38 Docker build image.
- Networking via **mTCP** (Michael B. Brutman's GPL-v3 TCP/IP stack for
  DOS — the only reason any of this is possible on a real 8088).
- Targets the 8088 instruction set (`-0` flag) so it runs on every IBM
  PC compatible ever made, including the original 1981 XT and the PCjr.
- License: **GPL v3** (inherited from mTCP). See
  [`lmchat_microsoft/LICENSE`](lmchat_microsoft/LICENSE).

### [`lmchat_linux/`](lmchat_linux/) — ELKS / IA-16

- Cross-compiled with **`ia16-elf-gcc`** (TK Chia's GCC port) inside a
  Docker image.
- Networking borrowed from the ELKS `urlget` utility.
- Runs on ELKS v0.9.0 — a Linux-flavored OS that fits on a floppy and
  boots on a stock IBM PC XT.
- License: **MIT** (plus jsmn MIT and ELKS GPL-v2 attributions). See
  [`lmchat_linux/LICENSE`](lmchat_linux/LICENSE).

Same wire protocol. Same JSON. Same `<host> <port> <model> [prompt|-i]`
command line. Two completely different stacks underneath.

---

## Screenshots

| | |
|---|---|
| ![DOS + Falcon Mamba 7B](screenshots/IMG_5946.jpg) | **DOS client + Falcon Mamba 7B (UAE / TII).** `lmchat v1.35` on the Dubai PC XT clone, mTCP packet driver at `int 0x60`, talking to LM Studio over the LAN. |
| ![ELKS + IBM Granite 3B](screenshots/IMG_5952.jpg) | **ELKS client + IBM Granite 3B.** Same physical machine, booted into ELKS. Notice the shell prompt `dxbxtclone#` and `lmchat v1.33 — LM Studio client (ELKS)`. |
| ![ELKS generating C code](screenshots/IMG_5953.jpg) | **IBM Granite writing C on an 8088.** Granite emits a small `printf` loop. The model running on a modern host fits in two megabytes; the machine displaying it fits in 640 KB. |

---

## Quick start

Both projects build with Docker only — no host toolchain required.

```sh
# DOS / 8088 client
cd lmchat_microsoft
./build.sh                # produces output/lmchat.exe

# ELKS / IA-16 client
cd lmchat_linux
# first time: populate linuxbin/ — see "Recreating linuxbin/" below
./buildfile.sh            # produces output/lmchat
```

See each subproject's README for full instructions:

- [`lmchat_microsoft/README.md`](lmchat_microsoft/README.md)
- [`lmchat_linux/README.md`](lmchat_linux/README.md)

You will also need a host running LM Studio with the server started
(Developer tab → **Start Server**), at least one model loaded, and an
Ethernet packet driver on the DOS side.

---

## Recreating the vendored folders

Two folders in this repo hold third-party content that is intentionally
either gitignored (`linuxbin/`) or kept out of Cursor's index (`mtcp/`).
Both ship with a `sha256sum -c`-compatible manifest so you can recreate
them from upstream and prove byte-for-byte fidelity.

### `lmchat_linux/linuxbin/` — ia16-elf-gcc toolchain (4 .deb files)

Ubuntu jammy amd64 packages from TK Chia's Launchpad PPA, ~50 MB
compressed.

1. Create the folder and `cd` into it:
   ```sh
   mkdir -p lmchat_linux/linuxbin && cd lmchat_linux/linuxbin
   ```
2. Open [`lmchat_linux/linuxbin/linuxfilelist.txt`](lmchat_linux/linuxbin/linuxfilelist.txt) —
   it lists every required `.deb` with its upstream URL and SHA-256 hash.
3. Download each URL (`curl -LO` or `wget`; Launchpad 303-redirects to
   `launchpadlibrarian.net`).
4. Verify:
   ```sh
   sha256sum -c linuxfilelist.txt        # Linux
   shasum -a 256 -c linuxfilelist.txt    # macOS
   ```
   You should see one `OK` per `.deb`.
5. Now `./buildfile.sh` works end-to-end.

For more background (host runtime libs for `cc1`, the older troubleshooting
notes) see [`lmchat_linux/linuxbin/README.txt`](lmchat_linux/linuxbin/README.txt).

### `lmchat_microsoft/mtcp/` — official mTCP source tree (~114 files)

Michael B. Brutman's mTCP source release (GPL v3). The DOS Dockerfile
`COPY`s this entire tree into the build image and compiles it into
`mtcplibL.lib`.

1. Create the folder and `cd` into it:
   ```sh
   mkdir -p lmchat_microsoft/mtcp && cd lmchat_microsoft/mtcp
   ```
2. Either download Brutman's upstream zip:
   ```sh
   curl -LO http://www.brutman.com/mTCP/mTCP-src_2025-01-10.zip
   unzip -q mTCP-src_2025-01-10.zip
   ```
   (See [download.html](http://www.brutman.com/mTCP/download.html) for
   newer releases.) Or clone the maintained GitHub mirror, which is
   already in the right layout:
   ```sh
   git clone --depth 1 https://github.com/retrohun/mTCP tmp
   mv tmp/* . && rm -rf tmp
   ```
3. Verify against [`mtcpfilelist.txt`](lmchat_microsoft/mtcp/mtcpfilelist.txt):
   ```sh
   sha256sum -c mtcpfilelist.txt
   ```
   You should see one `OK` per file (114 files).
4. Now `./build.sh` works end-to-end.

Each `*filelist.txt` is the single source of truth for its folder — if
any file is wrong, missing, or replaced, the hash check flags it
immediately.

---

## Licenses

The two clients are licensed differently because they link against
differently-licensed libraries:

| Client | License | Why |
|---|---|---|
| [`lmchat_microsoft/`](lmchat_microsoft/) | **GPL v3** | Links against [mTCP](http://www.brutman.com/mTCP/), which is GPL v3. Linking a GPL v3 library places the combined work under GPL v3. |
| [`lmchat_linux/`](lmchat_linux/) | **MIT** | The ELKS network code borrowed into `net.c` is derived from ELKS (GPL v2), but the rest is original. The MIT license here applies to the original lmchat code; the ELKS-derived portions retain their original license. |

Full text:

- [`lmchat_microsoft/LICENSE`](lmchat_microsoft/LICENSE) — custom header +
  verbatim GNU GPL v3 from the FSF.
- [`lmchat_linux/LICENSE`](lmchat_linux/LICENSE) — MIT for lmchat and
  jsmn, with explicit ELKS / jsmn / ia16-elf-gcc acknowledgements.

---

## Acknowledgements

This project is a thin glue layer on top of a large amount of other
people's work. In rough order of "without this, nothing happens":

- **[LM Studio](https://lmstudio.ai/)** — the local LLM runner.
  Provides the OpenAI-compatible HTTP API both clients talk to. Free for
  personal use.
- **[TII Falcon Mamba 7B](https://huggingface.co/tiiuae/falcon-mamba-7b-instruct)**
  — released by the
  [Technology Innovation Institute (TII)](https://www.tii.ae/) in Abu
  Dhabi, UAE. The first production-grade pure-Mamba LLM at the 7B scale,
  open-weight under the TII Falcon Mamba 7B License.
- **[IBM Granite](https://www.ibm.com/granite)** — IBM's open Granite
  series, Apache 2.0. Used for the ELKS-side screenshots.
- **[mTCP](http://www.brutman.com/mTCP/)** by **Michael B. Brutman** —
  the TCP/IP stack that runs on an 8088 in 640 KB. GPL v3. Without mTCP
  the DOS client could not exist.
- **[retrohun/mTCP](https://github.com/retrohun/mTCP)** — the
  buildable-source GitHub mirror used by the DOS Dockerfile.
- **[ELKS](https://github.com/ghaerr/elks)** — the Embeddable Linux
  Kernel Subset, by **Greg Haerr** and many contributors. The ELKS
  client's `net.c` is derived from `elkscmd/inet/urlget/`, originally
  by **Michael Temari** (2000) and ported to ELKS by
  **Harry Kalogirou**. GPL v2.
- **[jsmn](https://github.com/zserge/jsmn)** by **Serge Zaitsev** —
  MIT. A ~200-line C89 JSON tokenizer with no `malloc`, no libc
  dependency, and a 64-token array that costs only 512 bytes in the
  small memory model. Ideal for both clients.
- **[ia16-elf-gcc / gcc-ia16](https://github.com/tkchia/gcc-ia16)** by
  **TK Chia** — GCC ported to 16-bit IA-16, used to cross-compile the
  ELKS binary.
- **[Open Watcom v2](https://github.com/open-watcom/open-watcom-v2)** —
  Open Watcom maintainers. The DOS-friendly 16-bit C/C++ compiler used
  inside the Fedora 38 build image for the DOS client.

If your library or your name belongs on this list and is missing,
please open an issue or PR — credit is owed.

---

## Author

**Felipe Spencer Picada** — 2026. Dubai / UAE

If you build, port, or extend this, I would love to see a photo of it
running on your own hardware, like I did.
