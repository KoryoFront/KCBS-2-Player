cd /mnt/c/Users/culli/OneDrive/Documents/Claude/KCBS/KCBSDRM/KCBS-2-Player/build-win
ninja -t commands kcbs2-drm-player.exe 2>/dev/null | tail -1 | tr " " "\n" | grep -i "fftw\|\.a$" | head -12
