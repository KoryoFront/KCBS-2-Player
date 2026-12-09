set -e
D=$HOME/win64/shim
mkdir -p $D
printf '%s\n' '#pragma once' '#include <winsock2.h>' > $D/Winsock2.h
ls -la $D
