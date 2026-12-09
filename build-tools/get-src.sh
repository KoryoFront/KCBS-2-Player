set -x
sudo -n sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/*.sources 2>/dev/null
sudo -n apt-get update -q 2>&1 | tail -2
cd /tmp/winbuild && mkdir -p src && cd src
apt-get source glfw3 portaudio19 zlib 2>&1 | tail -6
ls -d /tmp/winbuild/src/*/ 2>/dev/null
