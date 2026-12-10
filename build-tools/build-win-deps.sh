#!/usr/bin/env bash
# Build the static Windows libraries KCBS-2 Player needs, with mingw-w64.
#
# Everything is fetched as an upstream release tarball: no deb-src repositories are
# required (Ubuntu 24.04 does not enable them by default).
#
#   sudo apt install mingw-w64 cmake ninja-build curl
#   bash build-tools/build-win-deps.sh
#
# Result goes to $HOME/win64 (lib/ + include/).
set -e

P=${PREFIX:-$HOME/win64}
W=${WORK:-$HOME/winbuild}
N=$(nproc)
mkdir -p "$P/lib" "$P/include" "$W"
cd "$W"

fetch() {  # fetch <url> <file>
    [ -f "$2" ] || curl -fsSL -o "$2" "$1"
}

echo "== zlib 1.3.1"
fetch https://zlib.net/fossils/zlib-1.3.1.tar.gz zlib.tar.gz
rm -rf zlib-1.3.1 && tar xf zlib.tar.gz && cd zlib-1.3.1
make -f win32/Makefile.gcc CC=x86_64-w64-mingw32-gcc AR=x86_64-w64-mingw32-ar \
     PREFIX=x86_64-w64-mingw32- CFLAGS="-O2" libz.a >/dev/null
cp libz.a "$P/lib/"; cp zlib.h zconf.h "$P/include/"
cd "$W"

# FFTW is needed twice: Dream uses the double-precision API, the player's spectrum
# display uses the single-precision one.
build_fftw() {  # build_fftw <float|double>
    local prec=$1 extra=""
    [ "$prec" = float ] && extra="--enable-float"
    echo "== fftw 3.3.10 ($prec)"
    fetch http://www.fftw.org/fftw-3.3.10.tar.gz fftw.tar.gz
    rm -rf "fftw-$prec" && mkdir "fftw-$prec" && tar xf fftw.tar.gz -C "fftw-$prec" --strip-components=1
    cd "fftw-$prec"
    ./configure --host=x86_64-w64-mingw32 --enable-static --disable-shared $extra \
        --disable-fortran --disable-doc CFLAGS="-O2" >/dev/null
    make -j"$N" >/dev/null
    if [ "$prec" = float ]; then
        cp .libs/libfftw3f.a "$P/lib/"
    else
        cp .libs/libfftw3.a "$P/lib/"; cp api/fftw3.h "$P/include/"
    fi
    cd "$W"
}
build_fftw double
build_fftw float

echo "== glfw 3.4"
fetch https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz glfw.tar.gz
rm -rf glfw-3.4 && tar xf glfw.tar.gz && cd glfw-3.4
cmake -S . -B b -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
    -DCMAKE_INSTALL_PREFIX="$P" -DBUILD_SHARED_LIBS=OFF \
    -DGLFW_BUILD_EXAMPLES=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_DOCS=OFF >/dev/null
cmake --build b -j"$N" >/dev/null
cmake --install b >/dev/null
cd "$W"

echo "== portaudio 19.7.0"
fetch https://github.com/PortAudio/portaudio/archive/refs/tags/v19.7.0.tar.gz pa.tar.gz
rm -rf portaudio-19.7.0 && tar xf pa.tar.gz && cd portaudio-19.7.0
cmake -S . -B b -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
    -DCMAKE_INSTALL_PREFIX="$P" -DBUILD_SHARED_LIBS=OFF \
    -DPA_BUILD_SHARED=OFF -DPA_BUILD_STATIC=ON \
    -DPA_BUILD_EXAMPLES=OFF -DPA_BUILD_TESTS=OFF >/dev/null
cmake --build b -j"$N" >/dev/null
cmake --install b >/dev/null
cd "$W"

echo
echo "Built into $P:"
ls -la "$P/lib"
echo
echo "Next: bash build-tools/make-shims.sh && bash build-tools/build-windows.sh"
