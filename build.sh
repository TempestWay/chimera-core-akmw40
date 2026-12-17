#!/usr/bin/env bash
set -euo pipefail
kit="$PWD/kit"
mb="$kit/build/cpp"
sr="$mb/guest-sysroot"
cpp="$sr/include/c++/$(gcc -dumpfullversion)"
mkdir -p build
root="$PWD"
glad --quiet --reproducible --api gl:core=4.6 --out-path build/gl c
grep -oE ', gl[A-Za-z0-9_]+,' upstream/src/render/gl.h | tr -d ', ' > build/gl.list
python3 kit/source/gl/gen-gl-bridge.py build/gl/include/glad/gl.h kit/source/gl/gl-entry-points.txt build --only build/gl.list
flags=(-O2 -ffunction-sections -fdata-sections -ffp-contract=off -specs "$sr/lib/musl-gcc.specs"
  -fvisibility=hidden -mcmodel=large -fcf-protection=none -fno-stack-protector
  -mstack-protector-guard=global -fno-pic -fno-pie -DCHIMERA_GUEST
  -I"$kit/extern/emulibc" -I"$kit/source/guest/include" -I"$kit/extern/jsmn"
  -I"$kit/source/gl" -I"$root/build/gl/include" -I"$root/upstream/src"
  -I"$root/upstream/src/z80" -I"$root/upstream/build/gen")
cxx=(-std=c++20 "${flags[@]}" -I"$cpp" -I"$cpp/x86_64-linux-musl")
make -C upstream ROM=disasm build/gen/{ak_rec.cpp,z80_interp.cpp,shaders.cpp}
make -s -C upstream ROM=disasm --eval='sources: ; @echo $(CORE) $(RENDER)' sources > build/sources
compile() {
  local path=$1 out=build/$(basename "$1").o
  if [[ "$path" == *.cpp ]]; then g++ "${cxx[@]}" -c "$path" -o "$out"
  else gcc "${flags[@]}" -c "$path" -o "$out"; fi
}
# Compile independent translation units in batches on a clean runner.
jobs=()
for file in build/gl/src/gl.c src/guest.cpp upstream/src/host/menu.cpp build/gl-bridge-guest.cpp $(sed 's@[^ ]\+@upstream/&@g' build/sources); do
  compile "$file" &
  jobs+=("$!")
  if (( ${#jobs[@]} == 4 )); then
    for pid in "${jobs[@]}"; do wait "$pid"; done
    jobs=()
  fi
done
for pid in "${jobs[@]}"; do wait "$pid"; done
g++ "${cxx[@]}" build/*.o \
  -static -no-pie -Wl,--eh-frame-hdr,-O2,--no-relax,-z,stack-size=8388608 \
  -T "$kit/source/guest/linkscript.T" -Wl,-u,pthread_once,-u,pthread_cond_wait \
  -Wl,-u,pthread_cond_broadcast,-u,pthread_key_create \
  "$mb/source/guest/"{cxxglue,emulibc}.c.o -L"$sr/lib" -lstdc++ -lgcc -lgcc_eh -lc \
  -o build/core.wbx
python3 package.py
