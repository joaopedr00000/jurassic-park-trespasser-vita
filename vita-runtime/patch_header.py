#!/usr/bin/env python3
"""Build-only adaptation of pinned PCRecomp header; desktop build unchanged."""
from pathlib import Path
import sys
src=Path(sys.argv[1]); dst=Path(sys.argv[2]); h=src.read_text()
needle="#ifdef RECOMP_FLAT_MEMORY"
assert h.count(needle)==1
h=h.replace(needle, """#if defined(JPT_VITA_SEGMENTED)
extern void* jpt_arm_addr(uint32_t va, uint32_t size);
#define ADDR(va) ((uintptr_t)jpt_arm_addr((uint32_t)(va), 1))
#elif defined(RECOMP_FLAT_MEMORY)""")
# GNU packed/may_alias struct members implement x86 unaligned scalar lvalues.
for name,typ in [('8','uint8_t'),('16','uint16_t'),('32','uint32_t'),('64','uint64_t'),('F','float'),('D','double')]:
    import re
    pattern=r'^#define MEM'+name+r'\(addr\).*?$'
    m=re.search(pattern,h,re.M); assert m, name
    h=h[:m.start()]+f"""#if defined(JPT_VITA_SEGMENTED)
typedef struct __attribute__((packed,may_alias)) {{ {typ} v; }} jpt_mem_{name};
#define MEM{name}(addr) (((volatile jpt_mem_{name}*)jpt_arm_addr((uint32_t)(addr),sizeof({typ})))->v)
#else
{m.group(0)}
#endif"""+h[m.end():]
dst.parent.mkdir(parents=True,exist_ok=True);dst.write_text(h)
