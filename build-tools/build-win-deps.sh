set -e
P=$HOME/win64
W=$HOME/winbuild
mkdir -p $P/lib $P/include $P/cmake $W
N=$(nproc)
cd $W

echo "== sources"
[ -d src ] || { mkdir -p src; cd src; apt-get source glfw3 portaudio19 zlib >/dev/null 2>&1; cd ..; }

echo "== zlib"
Z=$(ls -d $W/src/zlib-*/ | head -1)
cd $Z
[ -f zconf.h ] || cp zconf.h.in zconf.h
rm -rf obj && mkdir obj
for f in adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate inftrees trees uncompr zutil; do
  x86_64-w64-mingw32-gcc -O2 -c $f.c -o obj/$f.o
done
x86_64-w64-mingw32-ar rcs $P/lib/libz.a obj/*.o
cp zlib.h zconf.h $P/include/

echo "== fftw"
cd $W
[ -f fftw.tar.gz ] || curl -sSL -o fftw.tar.gz http://www.fftw.org/fftw-3.3.10.tar.gz
rm -rf fftw-3.3.10 && tar xf fftw.tar.gz && cd fftw-3.3.10
./configure --host=x86_64-w64-mingw32 --enable-static --disable-shared --enable-float \
  --disable-fortran --disable-doc CFLAGS="-O2" >$W/fftw_conf.log 2>&1
make -j$N >$W/fftw_build.log 2>&1
cp .libs/libfftw3f.a $P/lib/; cp api/fftw3.h $P/include/

echo "== glfw"
G=$(ls -d $W/src/glfw3-*/ | head -1)
cd $G
cmake -S . -B b -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
  -DCMAKE_INSTALL_PREFIX=$P -DBUILD_SHARED_LIBS=OFF -DGLFW_BUILD_EXAMPLES=OFF \
  -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_DOCS=OFF >$W/glfw_conf.log 2>&1
cmake --build b -j$N >$W/glfw_build.log 2>&1
cmake --install b >/dev/null

echo "== portaudio"
A=$(ls -d $W/src/portaudio19-*/ | head -1)
cd $A
cmake -S . -B b -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
  -DCMAKE_INSTALL_PREFIX=$P -DBUILD_SHARED_LIBS=OFF -DPA_BUILD_SHARED=OFF \
  -DPA_BUILD_STATIC=ON -DPA_BUILD_EXAMPLES=OFF -DPA_BUILD_TESTS=OFF \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >$W/pa_conf.log 2>&1
cmake --build b -j$N >$W/pa_build.log 2>&1
cmake --install b >/dev/null

echo ALL_DONE
ls -la $P/lib
