#include "guest_map.h"
#include <assert.h>
#include <stdio.h>
static unsigned char image[8192], dll[4096], heap[4096], tail[4096];
int main(void) {
    jpt_vm_map m; uint32_t va=0;
    jpt_vm_init(&m);
    assert(jpt_vm_add(&m,0x10000000,4096,dll,JPT_VM_R));
    assert(jpt_vm_add(&m,0x00400000,8192,image,JPT_VM_RW));
    assert(jpt_vm_add(&m,0x01000000,4096,heap,JPT_VM_RW));
    assert(jpt_vm_add(&m,0xfffff000,4096,tail,JPT_VM_RW));
    assert(!jpt_vm_add(&m,0x00401000,4096,heap,JPT_VM_RW));
    assert(!jpt_vm_add(&m,0x02000000,4096,heap,JPT_VM_RW));
    assert(!jpt_vm_add(&m,0,4096,heap,JPT_VM_RW));
    assert(!jpt_vm_add(&m,0x02000001,4096,heap,JPT_VM_RW));
    assert(jpt_vm_ptr(&m,0x00400100,4,1)==image+256);
    assert(jpt_vm_ptr(&m,0x10000000,1,0)==dll);
    assert(!jpt_vm_ptr(&m,0x10000000,1,1));
    assert(!jpt_vm_ptr(&m,0x00401fff,2,0));
    assert(!jpt_vm_ptr(&m,0x00500000,1,0));
    assert(jpt_vm_ptr(&m,0xffffffff,1,1)==tail+4095);
    assert(!jpt_vm_ptr(&m,0xffffffff,2,1));
    assert(jpt_vm_reverse(&m,heap+42,4,&va) && va==0x0100002a);
    assert(!jpt_vm_reverse(&m,heap+4095,2,&va));
    assert(jpt_vm_remove(&m,0x01000000));
    assert(!jpt_vm_ptr(&m,0x01000000,1,0));
    assert(!jpt_vm_remove(&m,0x01000000));
    puts("20 assertions passed: sparse guest address translation");
    return 0;
}
