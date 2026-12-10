set -e
SRC=${SRC:-$(cd "$(dirname "$0")/.." && pwd)}
cd $SRC
rm -rf build-win
cmake -S . -B build-win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake \
  -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build-win -j"$(nproc)"
