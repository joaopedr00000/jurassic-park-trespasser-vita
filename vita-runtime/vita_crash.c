/* Vita uses system crash dumps; keep lightweight stage records for debugging. */
#include "linux_crash.h"
#include "linux_log.h"
#include <stdio.h>
#include <unistd.h>
static volatile unsigned present_stage,audio_stage,import_va;
void lx_crash_install(void){}
void lx_crash_set_build(const char*v,const char*c,int d){lx_log("vita","build %s %s dirty=%d",v,c,d);}
void lx_crash_present_stage(lx_present_stage_t s){__atomic_store_n(&present_stage,s,__ATOMIC_RELAXED);}
void lx_crash_audio_stage(lx_audio_stage_t s){__atomic_store_n(&audio_stage,s,__ATOMIC_RELAXED);}
void lx_crash_import(uint32_t v){__atomic_store_n(&import_va,v,__ATOMIC_RELAXED);}
void lx_crash_thread_started(uint32_t i,uint32_t e){lx_log("vita","guest thread %u entry %08x",i,e);}
void lx_crash_thread_ended(void){}
int lx_crash_report(int fd,int sig,void*f,void*pc){char b[256];int n=snprintf(b,sizeof b,"VITA signal=%d fault=%p pc=%p present=%u audio=%u import=%08x\n",sig,f,pc,present_stage,audio_stage,import_va);return n>0?(int)write(fd,b,(size_t)n):0;}
