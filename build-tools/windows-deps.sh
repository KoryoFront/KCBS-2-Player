set -e
P=$HOME/win64
mkdir -p $P/lib $P/include /tmp/winbuild
N=$(nproc)
TC="--host=x86_64-w64-mingw32"

echo "== zlib"
cd /tmp/winbuild
[ -f zlib.tar.gz ] || curl -sL -o zlib.tar.gz https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
rm -rf zlib-1.3.1; tar xf zlib.tar.gz; cd zlib-1.3.1
make -f win32/Makefile.gcc CC=x86_64-w64-mingw32-gcc AR=x86_64-w64-mingw32-ar PREFIX=x86_64-w64-mingw32- CFLAGS="-O2" libz.a >/dev/null
cp libz.a $P/lib/; cp zlib.h zconf.h $P/include/

echo "== fftw"
cd /tmp/winbuild
[ -f fftw.tar.gz ] || curl -sL -o fftw.tar.gz http://www.fftw.org/fftw-3.3.10.tar.gz
rm -rf fftw-3.3.10; tar xf fftw.tar.gz; cd fftw-3.3.10
./configure $TC --enable-static --disable-shared --enable-float --disable-fortran --disable-doc CFLAGS="-O2" >/tmp/fftw_conf.log 2>&1
make -j$N >/tmp/fftw_build.log 2>&1
cp .libs/libfftw3f.a $P/lib/; cp api/fftw3.h $P/include/

echo "== portaudio"
cd /tmp/winbuild
[ -d portaudio ] || git clone -q --depth 1 https://github.com/PortAudio/portaudio.git
cd portaudio
cmake -S . -B b -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_INSTALL_PREFIX=$P -DBUILD_SHARED_LIBS=OFF -DPA_BUILD_SHARED=OFF \
  -DPA_BUILD_STATIC=ON -DPA_BUILD_EXAMPLES=OFF -DPA_BUILD_TESTS=OFF \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/tmp/pa_conf.log 2>&1 || { tail -20 /tmp/pa_conf.log; exit 1; }
cmake --build b -j$N >/tmp/pa_build.log 2>&1 || { tail -20 /tmp/pa_build.log; exit 1; }
cmake --install b >/dev/null

echo "== glfw"
cd /tmp/winbuild
[ -d glfw ] || git clone -q --depth 1 --branch 3.4 https://github.com/glfw/glfw.git
cd glfw
cmake -S . -B b -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_INSTALL_PREFIX=$P -DBUILD_SHARED_LIBS=OFF -DGLFW_BUILD_EXAMPLES=OFF \
  -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_DOCS=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/tmp/glfw_conf.log 2>&1 || { tail -20 /tmp/glfw_conf.log; exit 1; }
cmake --build b -j$N >/tmp/glfw_build.log 2>&1 || { tail -20 /tmp/glfw_build.log; exit 1; }
cmake --install b >/dev/null

echo ALL_DONE
ls $P/lib
