cd /mnt/c/Users/culli/OneDrive/Documents/Claude/KCBS/KCBSDRM/KCBS-2-Player
x86_64-w64-mingw32-g++ -std=gnu++17 -I src -E src/sources/net_iq_source.cpp 2>/dev/null | grep -n "_WINSOCKAPI_\|windows.h" | head -5
