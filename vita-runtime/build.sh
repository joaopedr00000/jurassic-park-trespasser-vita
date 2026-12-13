#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
out="$root/build-vita-runtime"
mkdir -p "$out/include" "$out/gen" "$out/obj"
if [ ! -d external/pcrecomp/.git ]; then
  git clone --filter=blob:none https://github.com/sp00nznet/pcrecomp external/pcrecomp
  git -C external/pcrecomp checkout --detach 91998d6d1be9482946a23b7f441062e27d88a152
fi
python3 tools/fetch_pcrecomp.py
python3 vita-runtime/patch_header.py external/pcrecomp/runtime/recomp32/recomp_types.h "$out/include/recomp_types.h"
# Pin and verify actual generated game C archive.
python3 - <<'PY'
import json, hashlib, pathlib
m=json.load(open('lifts/manifest.json'))['lifts']['lift116']
p=pathlib.Path('lifts')/m['archive']
assert hashlib.sha256(p.read_bytes()).hexdigest()==m['archive_sha256']
PY
tar -xJf lifts/lift116.tar.xz -C "$out/gen"
cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread -Isrc/host64 -Iexternal/pcrecomp/runtime/win32hle vita-runtime/guest_memory_segmented.c vita-runtime/host_lock.c vita-runtime/guest_ptr_segmented.c vita-runtime/test_memory.c -o "$out/test_memory"
"$out/test_memory"
# Real ARM compilation of original lift116, not a mock interface.
export VITASDK=${VITASDK:-/usr/local/vitasdk}
export PATH="$VITASDK/bin:$PATH"
flags=(-std=gnu11 -O1 -g0 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp -DJPT_VITA_SEGMENTED -DRECOMP_LOCAL_REGS -DRECOMP_X87_RING -DRECOMP_X87_RING_DEPTH -DRECOMP_ICALL_SITE_RANGE -I"$out/include" -Iexternal/pcrecomp/runtime/recomp32 -Isrc/common -Isrc/host64 -Iexternal/pcrecomp/runtime/win32hle)
arm-vita-eabi-gcc "${flags[@]}" -c vita-runtime/guest_memory_segmented.c -o "$out/obj/guest_memory.o"
arm-vita-eabi-gcc "${flags[@]}" -c vita-runtime/host_lock.c -o "$out/obj/host_lock.o"
arm-vita-eabi-gcc "${flags[@]}" -c vita-runtime/guest_ptr_segmented.c -o "$out/obj/guest_ptr.o"
mapfile -t sources < <(find "$out/gen" -name 'recomp_*.c' | sort)
test "${#sources[@]}" -gt 10
export ROOT="$root" OUT="$out"
printf '%s\0' "${sources[@]}" | xargs -0 -P 4 -I '{}' bash -c 'f="$1"; cd "$ROOT"; echo "ARM LIFT: $(basename "$f")"; arm-vita-eabi-gcc -std=gnu11 -O0 -g0 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp -DJPT_VITA_SEGMENTED -DRECOMP_LOCAL_REGS -DRECOMP_X87_RING -DRECOMP_X87_RING_DEPTH -DRECOMP_ICALL_SITE_RANGE -I"$OUT/include" -Iexternal/pcrecomp/runtime/recomp32 -Isrc/common -w -c "$f" -o "$OUT/obj/$(basename "$f" .c).o"' _ '{}'
arm-vita-eabi-ar rcs "$out/libjpt_lift116_arm.a" "$out"/obj/*.o
arm-vita-eabi-nm --defined-only "$out/libjpt_lift116_arm.a" > "$out/symbols.txt"
grep lift116_dispatch_table "$out/symbols.txt"
echo "ARM_LIFT_OBJECTS $(find "$out/obj" -name '*.o' | wc -l)"
echo ARM_LIFT116_ARCHIVE_PASS
