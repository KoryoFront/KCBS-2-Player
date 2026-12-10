# KCBS-2 Player v1.0.5

Control layout cleanup.

- **Labels precede their controls**: `Source`, `Center`, `Offset`, `Vol` now read left to
  right, and the Center `-`/`+` step buttons sit with the value.
- **No truncated combos**: widths are measured from the longest entry, so
  `Network SDR (KiwiSDR)` and the receiver preset show in full.
- **Min/Max dB sliders** are right-aligned by measurement instead of a fixed offset, so
  they are no longer cut off.
- `Raw SR` and `Spd` combos widened.
- Preset labels shortened to `Daegu, KR (HL5NTR)` and `Custom`; the stale Minoh hint is gone.

Verified end to end on a 20 s slice of the 6140 kHz `.cs8` capture:
`FAC=44/47 SDC=13/18 SNR=16.83 dB sync=1 pcm=710400 rms=0.052 clips=0 evs_frames=760 drops=0`.

Download `KCBS-2-Player-windows-x86_64.zip`, unzip, run `KCBS-2-Player.exe`.
Receive-only; no transmitter or modulator.
