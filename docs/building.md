# Building

## Linux

```bash
sudo apt install build-essential cmake pkg-config \
    libfftw3-dev portaudio19-dev libglfw3-dev libssl-dev zlib1g-dev \
    libgl1-mesa-dev fonts-noto-cjk
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/kcbs2-drm-player
```

Optional hardware backends are `dlopen`ed at runtime if the libraries are installed:
`libsndfile1`, `librtlsdr0`, `libuhd`, `libairspyhf1`, `libhackrf0`.

## Windows (cross-build from Linux)

The published `KCBS-2-Player.exe` is built this way: mingw-w64, statically linked, no
DLLs and no installer.

```bash
sudo apt install mingw-w64 cmake ninja-build
bash build-tools/build-win-deps.sh      # zlib, fftw (float+double), glfw, portaudio
bash build-tools/build-windows.sh
```

`build-tools/build-windows.sh` configures with `cmake/toolchain-mingw64.cmake` and writes
`build-win/KCBS-2-Player.exe`.

### What the port changes, and why

- **Timers**: Winsock takes `SO_RCVTIMEO` as `DWORD` milliseconds, not `struct timeval`.
- **Resolver**: `ws2tcpip.h` is unusable on this toolchain, so the Windows path uses
  `gethostbyname` and `sockaddr_in` directly.
- **TLS**: the Windows build is compiled with `KCBS2_NO_TLS`; the Daegu receiver is plain
  `ws`, and this removes any dependency on OpenSSL for the release binary.
- **Dream MDI**: Dream includes `<windows.h>` before `<winsock2.h>` in places; the build
  supplies `build-tools/win-include/win_compat.h` and compiles Dream as C++14 so that
  C++17's `std::byte` does not collide with the Windows `byte` typedef.
- **Dream sound**: Dream's Windows sound backend is absent from its source tree, so the
  null backend is selected. The player never uses Dream for audio; it drives PortAudio
  directly.
- **EVS typedefs**: `typedef.h` has no mingw entry, so `__unix__` selects the plain
  32-bit `Word16`/`Flag` definitions that are validated on Linux.
- **Case folding**: `Winsock2.h` is provided in a case-sensitive shim directory, because
  the project tree sits on a case-insensitive filesystem where a shim would shadow the
  real header.
