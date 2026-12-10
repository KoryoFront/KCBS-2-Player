# KCBS-2 Player

**A receiver and playback application for KCBS-2 — 조선중앙제2라지오방송 (Korean Central Broadcasting Station, Second Programme) — the North Korean state radio service that broadcasts DRM (Digital Radio Mondiale) on shortwave at 3205 kHz and 6140 kHz.**

This is a **receive-only** application. It contains no transmitter, no modulator, and no code that can put a signal on air. It takes an IQ (in-phase/quadrature) recording or a live stream from a public software-defined radio, demodulates the DRM signal, decrypts the station's proprietary payload masking, decodes the audio with the 3GPP EVS codec, and plays it back — live, or from a recording you make.

![KCBS-2 Player main window](docs/screenshot-main.png)

![Signal chain](docs/architecture.svg)

---

## What KCBS-2 is, and why decoding it is interesting

KCBS-2 is the second programme of North Korea's state broadcaster, aimed at domestic and regional listeners. It transmits in **DRM**, a digital shortwave standard that packs a full audio service plus data into a 10 kHz channel. DRM is used precisely because it survives the fading and multipath of HF skywave propagation far better than analogue AM.

Three things make this particular service unusual, and they are the reason this player exists rather than an off-the-shelf DRM receiver:

1. **The audio codec is EVS** (Enhanced Voice Services, 3GPP TS 26.443) at **13.2 kbit/s**, not the MPEG-4 AAC or xHE-AAC you would normally find in DRM. EVS is a cellular voice codec, adapted here to a broadcast transport.
2. **The payload is masked.** Eleven bytes in every 33-byte EVS frame are XOR-masked with a rotating key. A standard DRM decoder produces noise where those bytes should be.
3. **Four audio "roles" are interleaved** across each 1.2-second superframe, each with its own independent mask.

A conventional receiver gets nothing usable. This application reconstructs the masks and decodes all four roles.

---

## How it works, end to end

### 1. Radio front end

An IQ recording is a sequence of complex samples at a known rate (typically 48 kHz for the network sources, or 0.912–2.4 MSPS for a hardware radio). The application:

- **Frequency-shifts** the signal to baseband with a numerically controlled oscillator (NCO).
- **Decimates and filters** with a cascaded Blackman-Harris windowed-sinc FIR, which suppresses adjacent-channel interference before the DRM demodulator sees it.
- **Resamples** to exactly 48,000 Hz with SpeexDSP.

The result is a clean 10 kHz-wide DRM channel centred on 0 Hz.

### 2. DRM demodulation

The Dream DRM receiver (GPL-2.0, bundled under `third_party/dream`) handles the standard's physical and transport layers:

- **OFDM demodulation.** DRM Mode B uses 91 carriers in a 10 kHz channel, with a 5.3 ms guard interval. The demodulator acquires time and frequency synchronisation from the FAC (Fast Access Channel) and SDC (Service Description Channel).
- **Channel estimation and equalisation** using scattered pilots, producing a channel impulse response that the UI displays live.
- **FAC and SDC decoding** to discover the service label, codec, and bitrate.
- **MSC (Main Service Channel) demultiplexing** into 728-byte super-frame records.

Each 728-byte record becomes **four 182-byte packets** (1 header + 179 payload + 2 CRC-16). Four packets concatenate into a **716-byte data unit (DU)**. CRC-16 is the CCITT polynomial `0x1021` with initial value `0xFFFF` and a final complement; a DU whose CRCs fail is discarded rather than guessed at.

### 3. The 1.2-second superframe

Three DUs form one group. The phase index is `du[1] >> 4`, giving phases 0, 1 and 2. A group is **60 slots of 20 ms**. The frame layout inside a DU is:

| item | position |
|---|---|
| per-slot mode byte | `2 + c` for role 0, else `39/72/105 + 131c` |
| per-slot payload (32 bytes) | `7 + 131c` for role 0, else `40/73/106 + 131c` |
| group counter (big-endian) | `du[664:668]`, in phase 0 |
| 16-byte text tail | `du[698:714]` |

Slot `s` belongs to role `s % 4`, and cycle `s // 4`. So each role owns 15 frames per superframe.

### 4. The masking, and the one place it leaks

Each EVS frame is **33 bytes**: one mode byte plus a 32-byte payload. The mask touches **eleven payload offsets**, at stride 3:

```
KEYED = [0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30]
plain[3j] = cipher[3j] XOR ks[11*role + j]     for j = 0..10
```

`ks` is a 44-byte keystream per group: 11 bytes per role. Two-thirds of every payload is plaintext, which is what makes the rest recoverable.

**The leak.** `du[698:714]` is a 16-byte text tail. When the station has nothing to send, that tail is idle fill — all `0xFF` — and because it is unmasked, it exposes the keystream directly:

```
ks[0:16] = tail XOR 0xFF
```

Those 16 bytes are exactly **role 0's complete 11-byte mask** plus **role 1's first five**. The application detects an idle tail (phase 0 of each group on the March capture), verifies it by decrypting the sibling phases of the same group into readable text, and uses the result as a hard anchor. On other captures it reconstructs the same 16 bytes by Hangul bigram beam search over the scrolling UTF-16LE text service, with a carousel collision cache.

### 5. Recovering the remaining roles

Role 0 comes free. Role 1 is five bytes known, six unknown. Roles 2 and 3 are entirely unknown. The solvers differ by codec mode, because the codecs differ in one crucial respect:

| mode | bytes | structure | what can be checked |
|---|---|---|---|
| **TCX20** | `0xFC`–`0xFF` | variable-length arithmetic coder (`ACcontextMapping`) | a wrong bit desynchronises the coder, so bit consumption changes |
| **ACELP** | `0x50`–`0x63` | fixed-width fields | nothing: the fixed codebook is a bijection, any key decodes legally |
| **HQ_CORE** | `0xF8`–`0xFA` | TCQ with an explicit bit budget | the bit budget is consumed differently by a wrong key |

- **TCX20** (`core/dprk_tcx_rt.cpp`): arithmetic-coder termination constraints, LTP/IGF/MDCT continuity across the 20 ms role boundary, and joint LSF refinement.
- **ACELP** (`core/dprk_acelp_rt.cpp`): a joint `(j0, j1)` LSF sweep re-ranked by a Gaussian mixture prior trained on real LSF trajectories, plus pitch continuity and a 13-bit gain solver.
- **HQ** (`core/dprk_hq_rt.cpp`): an 8-thread beam over `(p0, p3, p6, p9)` scored by 22-band log2 spectral-envelope distance to the adjacent decoded role-0 frames.

Each solver reports per-role confidence. A role that fails its check is **not** filled with a guess: the frame is marked unrecovered and the decoder conceals it, so you can always tell decoded audio from concealed audio.

### 6. EVS synthesis

Recovered frames are written as a G.192 stream (`0x6B21, 264` sync words, `0x81`/`0x7f` bit words) and decoded by the bundled 3GPP TS 26.443 floating-point reference decoder. Output is 16-bit PCM at 48 kHz, written to a PortAudio sink for live playback.

---

## The receivers

The player ships with the public receivers used to make the reference recordings, plus a tunnel:

| preset | host | port | protocol | location |
|---|---|---|---|---|
| **Daegu, KR (HL5NTR KiwiSDR)** | `hl5ntr.ddns.net` | 8074 | KiwiSDR WS | Daegu, South Korea |
| Custom | — | — | any KiwiSDR / UberSDR / rtl_tcp | — |

Select one from the **Receiver** dropdown. It fills the host, port, path and TLS settings and sets the centre frequency. **Custom** lets you enter any KiwiSDR, UberSDR or `rtl_tcp` endpoint by hand.

The player has two sources: **IQ File** (open a recording) and **Network SDR (KiwiSDR)** (live stream from the receiver above).

---

## Recording and playback

- **Live playback.** Select a receiver, press START, and decoded audio plays as it arrives.
- **Record to WAV.** The **Rec WAV** button writes 16-bit PCM of the decoded output to `kcbs2_decoded.wav`. **Stop WAV** closes the file cleanly.
- **Record IQ.** Any live source can be captured as raw IQ for later offline analysis; the player reads `.cf32`, `.cs16`, `.cu8`, `.wav` and `.flac`.
- **Offline playback.** Open an IQ file, set its sample rate, and scrub, pause, loop and change speed (0.5×–4×).

### Verified end to end

A 20-second slice of a 0.912 MSPS `.cs8` capture of the 6140 kHz transmission decodes cleanly:

```
elapsed_ms=6664 rate=912000 FAC=44/47 SDC=13/18 SNR=16.83dB sync=1
pcm_samples=710400 rms=0.052269 clips=0 evs_frames=760 drops=0
```

with recovered bulletin text such as `상경보입니다. 오늘과 래일 조선동해의 대부분해상과 …` and the
city temperature list `강계 -10℃, 청진 -7℃, 혜산 -15℃, 남포 -1℃, 라선 -7℃, 개성 -3℃`.

---

## Building

### Linux

```bash
sudo apt install build-essential cmake pkg-config \
    libfftw3-dev portaudio19-dev libglfw3-dev libssl-dev zlib1g-dev \
    libgl1-mesa-dev fonts-noto-cjk
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/kcbs2-drm-player
```

Optional runtime libraries are loaded with `dlopen` if present: `libsndfile1`, `librtlsdr0`, `libuhd`, `libairspyhf1`, `libhackrf0`.

### Windows

A self-contained `KCBS-2-Player.exe` is published in [Releases](../../releases). It needs no installer, no Python and no extra DLLs: the exe imports only system libraries. Unzip and run.

WAV IQ input uses a built-in PCM reader, so `.wav` recordings open without libsndfile. FLAC and OGG still need libsndfile installed.

### Headless verification

```bash
./kcbs2-drm-player --verify-iq capture.cf32 --rate 48000 --max-sec 15
```

Prints FAC/SDC counts, SNR, PCM statistics, EVS frame count and the latest decoded text, then exits with status 0 if the signal locked and no samples clipped.

---

## Reading the interface

- **Sync pills** — `TIME`, `FAC`, `SDC`, `AUDIO`, `EVS`. All five lit means a complete decode.
- **4-Role EVS timeline** — 120 rolling superframes, colour-coded by codec mode, with a recovery flag per role.
- **Constellations and CIR** — FAC/SDC/MSC constellation diagrams and the channel impulse response.
- **Live subtitles** — the station's scrolling UTF-16LE text service, rendered in Hangul.
- **Telemetry** — SNR, frequency offset, RMS, AGC, clip counter, dropped chunks.

---

## Honest limits

- **Reception quality is the ceiling.** DRM on shortwave from 5,000 km away depends on the ionosphere. A weak or fading signal loses whole groups; those become silence, never invented audio.
- **Holes are key-recovery, not RF.** Measured on a 300 s decode: 215 of 246 groups were keyed (87.4 %), and the silent fraction of the audio tracks that 12.6 % almost exactly (9.4–12.1 % measured). Where a group's 16-byte keystream cannot be recovered, its audio is concealed rather than guessed. In those gaps the RF is still present — the IQ power during silent frames is within 11 % of the level during decoded frames.
- **Recovery is per-role and verifiable.** The player never claims a role it did not check. Unrecovered frames are concealed by the codec, and the timeline shows it.
- **ACELP is the hardest mode.** Its fixed-width fields give no bit-level check, so the solver relies on statistical priors. It reaches 98–99% on good captures and lower on poor ones.
- **This is receive-only.** There is no transmit capability anywhere in this codebase.

---

## Licence

`src/` and `core/` are **GPL-2.0-or-later**, matching the statically linked Dream DRM receiver and the SDR++ `radio` module lineage this was extracted from. Bundled third-party components keep their own licences — see [ACKNOWLEDGMENTS.md](ACKNOWLEDGMENTS.md) and [LICENSE](LICENSE).

`third_party/evs/` is 3GPP TS 26.443 reference software under the 3GPP terms in its file headers; verify redistribution permissions in your jurisdiction before commercial use.
