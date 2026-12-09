set -e
SRC=/mnt/c/Users/culli/OneDrive/Documents/Claude/KCBS/KCBSDRM/KCBS-2-Player
cd $SRC
rm -rf build-win
cmake -S . -B build-win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake \
  -DCMAKE_BUILD_TYPE=Release "$@"
