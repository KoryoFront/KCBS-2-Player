# Receivers

## The one we use

| field | value |
|---|---|
| name | Daegu, South Korea — HL5NTR |
| host | `hl5ntr.ddns.net` |
| port | `8074` |
| protocol | KiwiSDR WebSocket |
| path | `/SND` |
| TLS | no (plain `ws`) |
| coverage | 3205 kHz and 6140 kHz shortwave |

Select **Daegu, KR (HL5NTR KiwiSDR)** in the *Receiver* dropdown. It fills every field
above and sets the centre frequency. Press START.

The player opens the KiwiSDR channel in **IQ mode**:

```
SET mod=iq low_cut=-6000 high_cut=6000 freq=3205.000
```

and then requests the `/SND` stream in `iq48` format, so what arrives is the raw 48 kHz
IQ of the DRM channel, not demodulated audio. That is what lets the player do its own
DRM demodulation and its own mask recovery.

## Custom endpoints

Any KiwiSDR, UberSDR or `rtl_tcp` server works: choose **Custom**, set protocol, host,
port, path and TLS by hand.

## Why only one is listed

The receiver list in this build is deliberately minimal: it is the hardware the
reference recordings were made with, so every example in the documentation can be
reproduced. Add your own under **Custom** — the network backend is not restricted to
this list.

## Antenna notes for 3205 / 6140 kHz

Both frequencies are in the 90 m and 49 m broadcast bands. At night the ionosphere
supports propagation over thousands of kilometres, which is why a receiver in South
Korea can hear the station clearly while one in Europe cannot, and vice versa depending
on the hour. If the waterfall shows a flat 10 kHz-wide block with no structure, check
the frequency, then the time of day, then SNR: below roughly 8 dB the DRM
synchroniser will not lock and the player will show `TIME`/`FAC` unlit.
