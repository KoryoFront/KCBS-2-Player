cd /mnt/c/Users/culli/OneDrive/Documents/Claude/KCBS/KCBSDRM/KCBS-2-Player
x86_64-w64-mingw32-g++ -std=gnu++17 -DKCBS2_NO_TLS=1 -I src -I build-tools/win-include -E src/sources/net_iq_source.cpp > /tmp/pp.txt 2>/tmp/pperr.txt
echo ERR:; head -3 /tmp/pperr.txt
grep -c "typedef UINT_PTR SOCKET" /tmp/pp.txt
grep -n "winsock2.h" /tmp/pp.txt | head -3
