# Vita ARM bring-up — isolated guest address translation

Not a playable build. No VPK. The fork's Linux host uses a 4 GiB virtual reservation plus a tail guard, and src/host64/guest_memory.c explicitly rejects 32-bit hosts. The lifted code uses a linear g_mem_base; merely removing the #error cannot work on ARMv7.

This prototype maps guest 32-bit ranges to caller-owned memory via a sorted region table. It tests guest image, DLL, heap and high addresses, bounds, write permissions and reverse mapping. No 4 GiB reservation. It is not yet wired into pcrecomp, PE loading, memory allocation, game callbacks or HLE. Read/write protection is a lookup policy, not hardware page protection. Cross-segment accesses are rejected. A production solution must address unaligned accesses, cross-page loads, stable backing allocations, guest pointer arithmetic, x87 semantics and throughput. Start with lift116, then bring up the other profiles. Preserve upstream notices and check rights before distributing lifted game code.

Local results, 2026-12-13: 20 assertions passed, also with ASan/UBSan; Cortex-A9 ARM EABI5 relocatable object compiled. No VitaSDK or Vita3K available locally; no gameplay tested.

Reproduce:
```sh
cc -std=c11 -Wall -Wextra -Werror -O2 vita-lab/guest_map.c vita-lab/test_guest_map.c -o /tmp/jpt-map
/tmp/jpt-map
clang --target=armv7a-none-eabi -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp -ffreestanding -std=c11 -O2 -c vita-lab/guest_map.c -o /tmp/jpt-map.arm.o
```

Next gates: pcrecomp memory access lowering and guest heap/PE integration; real guest startup through CRT; DirectDraw software first or vitaGL backend via jpt_render_seam.h; SDL/input/audio; original Beach load, movement, interactions and sound at 960x544. Compare against upstream headless tests, then Vita3K and hardware. No release until validated.
