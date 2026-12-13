#ifndef JPT_VITA_GUEST_MAP_H
#define JPT_VITA_GUEST_MAP_H
#include <stddef.h>
#include <stdint.h>
#define JPT_VM_MAX 128u
#define JPT_VM_PAGE 4096u
#define JPT_VM_R 1u
#define JPT_VM_RW 3u
/* Caller owns all backing storage and serializes mutations with guest execution.
 * Contiguous access cannot cross segment boundaries. Guest addresses are tokens,
 * never host pointers. No allocation or 4 GiB address reservation. */
typedef struct { uint32_t va, size; unsigned char *bytes; unsigned prot; } jpt_vm_region;
typedef struct { jpt_vm_region regions[JPT_VM_MAX]; unsigned count; } jpt_vm_map;
void jpt_vm_init(jpt_vm_map *m);
int jpt_vm_add(jpt_vm_map *m, uint32_t va, uint32_t size, void *bytes, unsigned prot);
int jpt_vm_remove(jpt_vm_map *m, uint32_t va);
void *jpt_vm_ptr(const jpt_vm_map *m, uint32_t va, uint32_t size, unsigned write);
int jpt_vm_reverse(const jpt_vm_map *m, const void *p, uint32_t size, uint32_t *va);
#endif
