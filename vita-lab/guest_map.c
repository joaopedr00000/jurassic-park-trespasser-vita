#include "guest_map.h"
void jpt_vm_init(jpt_vm_map *m) { m->count = 0; }
int jpt_vm_add(jpt_vm_map *m, uint32_t va, uint32_t size, void *bytes, unsigned prot) {
    unsigned i=0, j;
    uintptr_t host=(uintptr_t)bytes;
    uint64_t end=(uint64_t)va+size;
    if (!bytes || va<0x10000u || !size || (va%JPT_VM_PAGE) || (size%JPT_VM_PAGE) ||
        (prot!=JPT_VM_R && prot!=JPT_VM_RW) || end>0x100000000ull ||
        size>UINTPTR_MAX-host || m->count>=JPT_VM_MAX) return 0;
    for (j=0;j<m->count;j++) {
        uintptr_t old=(uintptr_t)m->regions[j].bytes;
        if (host<old+m->regions[j].size && old<host+size) return 0;
    }
    while (i<m->count && m->regions[i].va<va) i++;
    if (i && (uint64_t)m->regions[i-1].va+m->regions[i-1].size>va) return 0;
    if (i<m->count && end>m->regions[i].va) return 0;
    for (j=m->count;j>i;j--) m->regions[j]=m->regions[j-1];
    m->regions[i]=(jpt_vm_region){va,size,bytes,prot}; m->count++; return 1;
}
int jpt_vm_remove(jpt_vm_map *m, uint32_t va) {
    unsigned i=0;
    while (i<m->count && m->regions[i].va!=va) i++;
    if (i==m->count) return 0;
    for (;i+1<m->count;i++) m->regions[i]=m->regions[i+1];
    m->count--; return 1;
}
void *jpt_vm_ptr(const jpt_vm_map *m, uint32_t va, uint32_t size, unsigned write) {
    unsigned lo=0,hi=m->count;
    if (!size) return 0;
    while (lo<hi) {
        unsigned mid=lo+(hi-lo)/2;
        const jpt_vm_region *r=&m->regions[mid];
        if (va<r->va) hi=mid;
        else if ((uint64_t)va >= (uint64_t)r->va+r->size) lo=mid+1;
        else {
            uint32_t off=va-r->va;
            if (size>r->size-off || (write && !(r->prot&2u))) return 0;
            return r->bytes+off;
        }
    }
    return 0;
}
int jpt_vm_reverse(const jpt_vm_map *m, const void *p, uint32_t size, uint32_t *va) {
    uintptr_t a=(uintptr_t)p;
    if (!p || !size || !va) return 0;
    for (unsigned i=0;i<m->count;i++) {
        const jpt_vm_region *r=&m->regions[i]; uintptr_t b=(uintptr_t)r->bytes;
        if (a>=b && a-b<r->size && size<=r->size-(a-b)) {
            *va=r->va+(uint32_t)(a-b); return 1;
        }
    }
    return 0;
}
