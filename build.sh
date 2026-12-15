#!/usr/bin/env bash
set -euo pipefail
kit="$PWD/kit"
mb="$kit/build/cpp"
sr="$mb/guest-sysroot"
cpp="$sr/include/c++/$(gcc -dumpfullversion)"
mkdir -p build
python3 -I upstream/tools/akgen/gen_interp.py build/z80_interp.cpp
g++ -std=c++20 -O2 -ffp-contract=off -specs "$sr/lib/musl-gcc.specs" \
  -fvisibility=hidden -mcmodel=large -fcf-protection=none -fno-stack-protector \
  -mstack-protector-guard=global -fno-pic -fno-pie -DCHIMERA_GUEST \
  -I"$kit/extern/emulibc" -I"$kit/source/guest/include" -I"$kit/extern/jsmn" \
  -I"$cpp" -I"$cpp/x86_64-linux-musl" -Iupstream/src -Iupstream/src/z80 \
  src/guest.cpp upstream/src/sms/{sms,vdp,psg}.cpp build/z80_interp.cpp \
  -static -no-pie -Wl,--eh-frame-hdr,-O2,--no-relax,-z,stack-size=8388608 \
  -T "$kit/source/guest/linkscript.T" -Wl,-u,pthread_once,-u,pthread_cond_wait \
  -Wl,-u,pthread_cond_broadcast,-u,pthread_key_create \
  "$mb/source/guest/"{cxxglue,emulibc}.c.o -L"$sr/lib" -lstdc++ -lgcc -lgcc_eh -lc \
  -o build/core.wbx
gcc -std=gnu11 -O2 -Ikit/source/host tests/sandbox.c -L"$mb/source/host" \
  -Wl,-rpath,"$mb/source/host" -lminiboxhost -o build/check
build/check
python3 package.py
