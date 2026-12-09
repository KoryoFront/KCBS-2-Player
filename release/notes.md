# KCBS-2 Player v1.0.3

The interface now fits the window with **no scrolling**.

- **No scrollbars anywhere.** The main window, top bar, spectrum panel and details panels
  are all sized from the available content region, so everything is on screen.
- **Top bar has room for three rows** — transport controls, record buttons, and the source
  row — instead of clipping the second row.
- **Role 0–3 strip fixed.** It used a hard-coded 13 px row height that did not scale with
  the font, so the four rows overlapped. Rows now follow the text height.
- **Readable numeric fields.** Center, Offset and Vol are wide enough to show their values.
- **Home page sits below the tab bar**, so Home/Player remain visible and clickable.
- Window sizes itself from the monitor work area (95% × 92%, capped at 1920×1200).

Download `KCBS-2-Player-windows-x86_64.zip`, unzip, run `KCBS-2-Player.exe`.
Receive-only; no transmitter or modulator.
