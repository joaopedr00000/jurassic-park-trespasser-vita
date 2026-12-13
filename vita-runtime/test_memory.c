#include "guest_memory.h"
#include "guest_ptr.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
int main(void){
 assert(gm_init(0,0));assert(!gm_base());
 uint32_t image=gm_alloc_pages(0x00400000,0x347000,"game"),dll=gm_alloc_pages(0x780A0000,0x12000,"msvcirt");
 assert(image==0x00400000&&dll==0x780A0000);
 assert(!gm_reserve(0x00410000,0x10000,"overlap"));
 assert(!gm_reserve(0x7F000000,0x10000,"thunk"));
 assert(!gm_reserve(0x20000000,150u*1024u*1024u,"budget"));
 assert(gm_va(gm_ptr(dll+0x100,4))==dll+0x100);
 assert(gp_store_u32(image+3,0x12345678));uint32_t v=0;
 assert(gp_read_u32(image+3,&v)&&v==0x12345678);
 assert(gm_protect(dll,0x1000,GM_PROT_R));
 assert(gm_ptr_checked(dll,4,0)&&!gm_ptr_checked(dll,4,1));
 assert(gm_decommit(dll+0x1000,0x1000));
 assert(!gm_ptr_checked(dll+0x1000,4,0));
 assert(gm_commit(dll+0x1000,0x1000,GM_PROT_RW));
 assert(*(uint8_t*)gm_ptr_checked(dll+0x1000,1,0)==0);
 uint32_t a=gm_heap_alloc(17,1),b=gm_heap_alloc(2*1024*1024,1);
 assert(a&&b&&gm_heap_size(a)==17&&gm_heap_size(b)==2*1024*1024);
 memset(gm_ptr(a,17),0x55,17);
 a=gm_heap_realloc(a,100,1);assert(a&&((uint8_t*)gm_ptr(a,100))[16]==0x55&&((uint8_t*)gm_ptr(a,100))[17]==0);
 gm_heap_free(b);assert(!gm_ptr_checked(b,1,0));
 gm_heap_free(a);assert(!gm_heap_ok(a));
 uint32_t s=gm_scratch_copy("abc",4);assert(s&&strcmp(gp_string(s,4),"abc")==0);
 assert(gm_release(dll));assert(!gm_ptr_checked(dll,1,0));
 gm_shutdown();assert(!gm_ready());
 assert(gm_init(0,0));assert(gm_scratch_copy("new",4));gm_shutdown();
 puts("SEGMENTED_RUNTIME_PASS");return 0;
}
