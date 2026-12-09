cd /mnt/c/Users/culli/OneDrive/Documents/Claude/KCBS/KCBSDRM/KCBS-2-Player/build-win
ninja -t commands core/CMakeFiles/kcbs2_drm_core.dir/__/third_party/dream/src/MDI/RSISubscriber.cpp.obj | tail -1 | sed "s/ -MD .*//" > /tmp/c.sh
sed -i "s/-o [^ ]*\\.obj/-E -o \/tmp\/pp.cpp/" /tmp/c.sh
bash /tmp/c.sh 2>&1 | head -3
grep -c "struct sockaddr_in" /tmp/pp.cpp
grep -c "_WINSOCK2API_" /tmp/pp.cpp
