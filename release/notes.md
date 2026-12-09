# KCBS-2 Player v1.0.4

**Verified end to end on a real recording.**

- **`.cs8` support.** Our own captures are 8-bit signed complex; the file source now reads
  `.cs8` alongside `.cf32`, `.cs16` and `.cu8`.
- A 20-second slice of the 6140 kHz capture at 0.912 MSPS decodes cleanly:
  `FAC=44/47 SDC=13/18 SNR=16.83 dB sync=1 pcm=710400 rms=0.052 clips=0 evs_frames=760 drops=0`,
  exit status 0 — with real bulletin text recovered (sea weather warnings and the city
  temperature list).

Includes the v1.0.3 layout work: no scrolling, top bar fits three rows, role strip readable,
Home page below the tab bar.

Download `KCBS-2-Player-windows-x86_64.zip`, unzip, run `KCBS-2-Player.exe`.
Receive-only; no transmitter or modulator.
