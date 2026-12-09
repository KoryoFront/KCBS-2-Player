set -e
P=$HOME/win64; mkdir -p $P/lib $P/include
Z=$(ls -d /tmp/winbuild/src/zlib-*/ | head -1)
cd $Z
[ -f zconf.h ] || cp zconf.h.in zconf.h 2>/dev/null || true
CC=x86_64-w64-mingw32-gcc
rm -rf obj && mkdir obj
for f in adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate inftrees trees uncompr zutil; do
  $CC -O2 -c $f.c -o obj/$f.o
done
x86_64-w64-mingw32-ar rcs $P/lib/libz.a obj/*.o
cp zlib.h zconf.h $P/include/
echo ZLIB_DONE; ls -la $P/lib/libz.a
