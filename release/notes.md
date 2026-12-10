# KCBS-2 Player v1.0.6

Fixes from an external Windows bug report (all eight issues verified against the source
before applying).

## Live streaming from the KiwiSDR now works

- **Request path.** KiwiSDR only answers `/<timestamp>/SND`; the Daegu preset's bare
  `/SND` got no reply at all.
- **Windows timeouts.** A timed-out `recv()` is reported through `WSAGetLastError()`, not
  `errno`, so any 1-second lull was being treated as a dropped connection.
- **Handshake order.** Receiver setup now follows kiwirecorder: authenticate, then send
  `mod`/`agc`/`squelch`/`compression` after the server announces `sample_rate`, and
  acknowledge `audio_rate` with `SET AR OK`.
- **Control lines.** KiwiSDR sends `MSG` lines in binary frames too; they are now
  recognised by prefix rather than by WebSocket opcode.
- **GPS header.** Each IQ packet carries a further 10-byte GPS header after the 10-byte
  `SND` header. Reading samples from offset 10 instead of 20 shifted every sample by
  half, swapping I and Q and mirroring the spectrum so DRM could never lock.
- **Status.** `too_busy`, `badp` and `down` are reported instead of "Stream closed".

## Other fixes

- **WAV input** uses a built-in PCM reader, so `.wav` IQ opens without libsndfile.
  Verified: a 16-bit stereo WAV of the same capture decodes identically to the `.cs8`.
- **Network SDR layout** gets the extra toolbar height it needs.
- **TLS** warns that it is unavailable in the Windows build rather than failing silently.
- **6140 kHz** explains that only one of the two DRM channels is on air at a time.
- **Build tooling:** `build-windows.sh` finds its own path and builds; `build-win-deps.sh`
  uses upstream tarballs (no `deb-src`) and builds FFTW in both precisions.

Verified decode, 20 s of the 6140 kHz capture:
`FAC=44/47 SDC=13/18 SNR=16.83 dB sync=1 pcm=710400 clips=0 evs_frames=760 drops=0`.

Download `KCBS-2-Player-windows-x86_64.zip`, unzip, run `KCBS-2-Player.exe`.
Receive-only; no transmitter or modulator.
