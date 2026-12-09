set -e
P=$HOME/win64
cd $HOME/winbuild
[ -f fftw.tar.gz ] || curl -sSL -o fftw.tar.gz http://www.fftw.org/fftw-3.3.10.tar.gz
rm -rf fftw-d && mkdir fftw-d && cd fftw-d && tar xf ../fftw.tar.gz
cd fftw-3.3.10
./configure --host=x86_64-w64-mingw32 --enable-static --disable-shared \
  --disable-fortran --disable-doc CFLAGS="-O2" > $HOME/winbuild/fftwd_conf.log 2>&1
make -j$(nproc) > $HOME/winbuild/fftwd_build.log 2>&1
cp .libs/libfftw3.a $P/lib/
echo FFTW_DOUBLE_OK
