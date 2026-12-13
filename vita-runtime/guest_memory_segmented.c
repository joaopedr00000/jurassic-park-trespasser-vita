/* Segmented ARM-compatible variant of upstream src/host64/guest_memory.c.
 * Heap and PE loader below derived from that source and PCRecomp MIT guest_mem.c.
 * See upstream license and notices. Guest execution and allocation lifetime must
 * remain serialized (as in Linux spine). Page rights are software metadata.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "guest_memory.h"
#include "host_os.h"
#include "pe_format.h"
#define MAX_REGIONS 4096
#ifndef JPT_GUEST_BUDGET
#ifdef JPT_VITA_NATIVE
#define JPT_GUEST_BUDGET (192u*1024u*1024u)
#else
#define JPT_GUEST_BUDGET (144u*1024u*1024u)
#endif
#endif
typedef struct { uint64_t lo,hi; const char* tag; uint8_t *data,*pages; } region_t;
static region_t s_rgn[MAX_REGIONS];
static int s_ready,s_nrgn;
static size_t s_bytes;
static hos_rwlock_t s_lock=HOS_RWLOCK_INIT;
static volatile int32_t s_bad_va;
static void heap_reset(void);
static void scratch_reset(void);
int gm_ready(void){return s_ready;}
/* No linear base exists. Lifted ADDR must use jpt_arm_addr. */
uint8_t* gm_base(void){return NULL;}
unsigned gm_bad_va_count(void){return (unsigned)s_bad_va;}
static int find_region(uint64_t va){
    int lo=0,hi=s_nrgn;
    while(lo<hi){int mid=lo+(hi-lo)/2; if(va<s_rgn[mid].lo)hi=mid;else if(va>=s_rgn[mid].hi)lo=mid+1;else return mid;}
    return -1;
}
static void remove_locked(int i){
    s_bytes-=(size_t)(s_rgn[i].hi-s_rgn[i].lo);
    free(s_rgn[i].data);free(s_rgn[i].pages);
    memmove(s_rgn+i,s_rgn+i+1,(size_t)(s_nrgn-i-1)*sizeof s_rgn[0]);s_nrgn--;
}
int gm_init(uint64_t preferred,int require){
    if(preferred&&require)return 0;
    if(!s_ready){s_ready=1;s_nrgn=0;s_bytes=0;heap_reset();}
    return 1;
}
void gm_shutdown(void){
    hos_wrlock(&s_lock);
    while(s_nrgn)remove_locked(s_nrgn-1);
    s_ready=0;heap_reset();scratch_reset();hos_unlock_wr(&s_lock);
}
static uint32_t reserve_locked(uint32_t va,uint32_t size,const char* tag){
    if(!s_ready||!size||s_nrgn==MAX_REGIONS)return 0;
    uint64_t lo,hi,n=((uint64_t)size+GM_GRANULARITY-1)&~(uint64_t)(GM_GRANULARITY-1);
    if(va){lo=va&~(uint64_t)(GM_GRANULARITY-1);hi=((uint64_t)va+size+GM_GRANULARITY-1)&~(uint64_t)(GM_GRANULARITY-1);}
    else {
        lo=GM_ANY_LO;
        for(int i=0;i<s_nrgn&&lo<GM_ANY_HI;i++){if(s_rgn[i].hi<=lo)continue;if(s_rgn[i].lo>=lo+n)break;lo=s_rgn[i].hi;}
        hi=lo+n;if(hi>GM_ANY_HI)return 0;
    }
    if(lo<GM_NULL_GUARD_END||hi>GM_SPAN||(lo<GM_THUNK_HI&&hi>GM_THUNK_LO)||hi-lo>JPT_GUEST_BUDGET-s_bytes)return 0;
    int i=0;while(i<s_nrgn&&s_rgn[i].lo<lo)i++;
    if((i&&s_rgn[i-1].hi>lo)||(i<s_nrgn&&s_rgn[i].lo<hi))return 0;
    size_t len=(size_t)(hi-lo);uint8_t* data=calloc(1,len);uint8_t* pages=calloc(1,len/GM_PAGE);
    if(!data||!pages){free(data);free(pages);return 0;}
    memmove(s_rgn+i+1,s_rgn+i,(size_t)(s_nrgn-i)*sizeof s_rgn[0]);
    s_rgn[i]=(region_t){lo,hi,tag?tag:"",data,pages};s_nrgn++;s_bytes+=len;return (uint32_t)lo;
}
uint32_t gm_reserve(uint32_t va,uint32_t size,const char* tag){
    hos_wrlock(&s_lock);uint32_t r=reserve_locked(va,size,tag);hos_unlock_wr(&s_lock);return r;
}
static int pages_locked(uint32_t va,uint32_t size,int prot,int mode){
    int i=find_region(va);
    if(i<0||!size||(va%GM_PAGE)||(size%GM_PAGE)||(uint64_t)va+size>s_rgn[i].hi||prot<0||prot>GM_PROT_RW)return 0;
    region_t *r=&s_rgn[i];size_t off=(size_t)(va-r->lo),first=off/GM_PAGE,count=size/GM_PAGE;
    if(mode==2)for(size_t j=0;j<count;j++)if(!r->pages[first+j])return 0;
    if(mode==0)memset(r->data+off,0,size);
    if(mode==1)for(size_t j=0;j<count;j++)if(!r->pages[first+j])memset(r->data+off+j*GM_PAGE,0,GM_PAGE);
    memset(r->pages+first,prot,count);return 1;
}
static int page_op(uint32_t va,uint32_t size,int prot,int mode){hos_wrlock(&s_lock);int ok=pages_locked(va,size,prot,mode);hos_unlock_wr(&s_lock);return ok;}
int gm_commit(uint32_t va,uint32_t size,int prot){return page_op(va,size,prot,1);}
int gm_decommit(uint32_t va,uint32_t size){return page_op(va,size,GM_PROT_NONE,0);}
int gm_protect(uint32_t va,uint32_t size,int prot){return page_op(va,size,prot,2);}
int gm_release(uint32_t va){hos_wrlock(&s_lock);int i=find_region(va),ok=i>=0&&s_rgn[i].lo==va;if(ok)remove_locked(i);hos_unlock_wr(&s_lock);return ok;}
uint32_t gm_alloc_pages(uint32_t va,uint32_t size,const char*tag){
    uint32_t r=gm_reserve(va,size,tag);if(!r)return 0;
    uint64_t end=(uint64_t)(va?va:r)+size;
    if(!gm_commit(r,(uint32_t)((end-r+GM_PAGE-1)&~(uint64_t)(GM_PAGE-1)),GM_PROT_RW)){gm_release(r);return 0;}return r;
}
int gm_region(uint32_t va,uint32_t*lo,uint32_t*size,const char**tag){
    hos_rdlock(&s_lock);int i=find_region(va);if(i>=0){if(lo)*lo=(uint32_t)s_rgn[i].lo;if(size)*size=(uint32_t)(s_rgn[i].hi-s_rgn[i].lo);if(tag)*tag=s_rgn[i].tag;}hos_unlock_rd(&s_lock);return i>=0;
}
int gm_region_count(void){return s_nrgn;}
uint32_t jpt_vita_guest_budget(void){return JPT_GUEST_BUDGET;}
uint32_t jpt_vita_guest_free(void){hos_rdlock(&s_lock);uint32_t n=(uint32_t)(JPT_GUEST_BUDGET-s_bytes);hos_unlock_rd(&s_lock);return n;}
static void* raw(uint32_t va,uint32_t len){
    int i=find_region(va);if(i<0||!len||(uint64_t)va+len>s_rgn[i].hi)return NULL;
    return s_rgn[i].data+(size_t)(va-s_rgn[i].lo);
}
void* gm_ptr(uint32_t va,uint32_t len){return gm_ptr_checked(va,len,0);}
void* gm_ptr_checked(uint32_t va,uint32_t len,int writable){
    if(!len)len=1;
    hos_rdlock(&s_lock);int i=find_region(va);void*p=NULL;
    if(i>=0&&(uint64_t)va+len<=s_rgn[i].hi){
        region_t*r=&s_rgn[i];size_t off=(size_t)(va-r->lo),first=off/GM_PAGE,last=(off+len-1)/GM_PAGE;int ok=1;
        for(size_t j=first;j<=last;j++)if(r->pages[j]<(writable?GM_PROT_RW:GM_PROT_R)){ok=0;break;}
        if(ok)p=r->data+off;
    }
    hos_unlock_rd(&s_lock);return p;
}
static uint32_t reverse(const void*p,size_t len){
    if(!p)return 0;uintptr_t a=(uintptr_t)p;uint32_t v=0;
    hos_rdlock(&s_lock);for(int i=0;i<s_nrgn;i++){uintptr_t b=(uintptr_t)s_rgn[i].data;size_t n=(size_t)(s_rgn[i].hi-s_rgn[i].lo);if(a>=b&&a-b<n&&len<=n-(a-b)){v=(uint32_t)(s_rgn[i].lo+(a-b));break;}}hos_unlock_rd(&s_lock);return v;
}
int gm_contains(const void*p,size_t len){return reverse(p,len)!=0;}
uint32_t gm_va(const void*p){uint32_t va=reverse(p,1);if(p&&!va)hos_atomic_inc(&s_bad_va);return va;}
void* jpt_arm_addr(uint32_t va,uint32_t size){
    void*p=gm_ptr_checked(va,size,0);
    if(!p){fprintf(stderr,"VITA_GUEST_ADDRESS_FAULT %08x size=%u\n",(unsigned)va,(unsigned)size);abort();}
    return p;
}
/* ---- heap ---- */

#define HDR 16u
#define MAGIC 0x48454150u
#define SMALL_MAX 0x8000u
#define CARVE 0x100000u
#define NCLASS 64
#define LARGE 0xFFu

static uint32_t s_free[NCLASS];
static uint32_t s_carve, s_carve_end;

static void heap_reset(void) {
    memset(s_free, 0, sizeof s_free);
    s_carve = s_carve_end = 0;
}

static uint32_t class_size(int c) {
    int k;
    uint32_t p;
    if (c < 7) return 32u + 16u * (uint32_t)c;
    k = c - 7;
    p = 128u << (k / 4);
    return p + p / 4u * (uint32_t)(k % 4 + 1);
}

static int class_of(uint32_t total) {
    for (int c = 0; c < NCLASS; c++)
        if (class_size(c) >= total) return c;
    return -1;
}

static uint32_t* hdr(uint32_t block) { return (uint32_t*)(raw(block, HDR)); }

static uint32_t small_alloc_locked(int c) {
    uint32_t va = s_free[c], sz = class_size(c);
    if (va) {
        s_free[c] = *(uint32_t*)(raw(va + HDR, 4));
        return va;
    }
    if (!s_carve || s_carve + sz > s_carve_end) {
        uint32_t r = reserve_locked(0, CARVE, "heap");
        if (!r) return 0;
        if (!pages_locked(r, CARVE, GM_PROT_RW, 1)) { remove_locked(find_region(r)); return 0; }
        s_carve = r;
        s_carve_end = r + CARVE;
    }
    va = s_carve;
    s_carve += sz;
    return va;
}

uint32_t gm_heap_alloc(uint32_t n, int zero) {
    uint32_t total, va;
    int c;
    uint32_t* h;
    if (!s_ready || n > 0xFFFFFFFFu - GM_GRANULARITY - HDR) return 0;
    total = n + HDR;
    c = total <= SMALL_MAX ? class_of(total) : -1;
    hos_wrlock(&s_lock);
    if (c >= 0) {
        va = small_alloc_locked(c);
    } else {
        va = reserve_locked(0, total, "heap-large");
        if (va && !pages_locked(va, (total + GM_PAGE - 1) & ~(GM_PAGE - 1), GM_PROT_RW, 1)) { remove_locked(find_region(va)); va = 0; }
    }
    hos_unlock_wr(&s_lock);
    if (!va) return 0;
    h = hdr(va);
    h[0] = n;
    h[1] = MAGIC;
    h[2] = c >= 0 ? (uint32_t)c : LARGE;
    h[3] = 0;
    if (zero) memset(h + 4, 0, n);
    return va + HDR;
}

int gm_heap_ok(uint32_t va) {
    const uint32_t* h;
    if (va < GM_NULL_GUARD_END + HDR || !gm_ptr_checked(va - HDR, HDR, 0)) return 0;
    h = hdr(va - HDR);
    return h[1] == MAGIC && (h[2] < NCLASS || h[2] == LARGE);
}

uint32_t gm_heap_size(uint32_t va) { return gm_heap_ok(va) ? hdr(va - HDR)[0] : 0; }

void gm_heap_free(uint32_t va) {
    uint32_t* h;
    if (!va || !gm_heap_ok(va)) return;
    h = hdr(va - HDR);
    h[1] = 0;
    hos_wrlock(&s_lock);
    if (h[2] == LARGE) {
        int i = find_region(va - HDR);
        if (i >= 0) {
            remove_locked(i);
        }
    } else {
        *(uint32_t*)(raw(va, 4)) = s_free[h[2]];
        s_free[h[2]] = va - HDR;
    }
    hos_unlock_wr(&s_lock);
}

static uint32_t capacity(const uint32_t* h) {
    return h[2] == LARGE ? ((h[0] + HDR + GM_GRANULARITY - 1) & ~(GM_GRANULARITY - 1)) - HDR : class_size((int)h[2]) - HDR;
}

uint32_t gm_heap_realloc(uint32_t va, uint32_t n, int zero) {
    uint32_t *h, old, nva;
    if (!va) return gm_heap_alloc(n, zero);
    if (!gm_heap_ok(va)) return 0;
    h = hdr(va - HDR);
    old = h[0];
    if (n <= capacity(h)) {
        if (zero && n > old) memset(raw(va + old, n - old), 0, n - old);
        h[0] = n;
        return va;
    }
    nva = gm_heap_alloc(n, zero);
    if (!nva) return 0;
    memcpy(raw(nva, old < n ? old : n), raw(va, old < n ? old : n), old < n ? old : n);
    gm_heap_free(va);
    return nva;
}

/* ---- scratch ---- */

#define SCRATCH 0x40000u
static HOS_THREAD_LOCAL uint32_t t_scr_lo, t_scr_top;
static void scratch_reset(void){t_scr_lo=t_scr_top=0;}

uint32_t gm_scratch_mark(void) { return t_scr_top; }

uint32_t gm_scratch(uint32_t n) {
    uint32_t va;
    if (!t_scr_lo) {
        t_scr_lo = gm_heap_alloc(SCRATCH, 1);
        if (!t_scr_lo) return 0;
        t_scr_top = t_scr_lo;
    }
    va = (t_scr_top + 15u) & ~15u;
    if ((uint64_t)va + n > (uint64_t)t_scr_lo + SCRATCH) return 0;
    t_scr_top = va + n;
    memset(raw(va, n), 0, n);
    return va;
}

uint32_t gm_scratch_copy(const void* src, uint32_t n) {
    uint32_t va = gm_scratch(n);
    if (va) memcpy(raw(va, n), src, n);
    return va;
}

void gm_scratch_release(uint32_t mark) {
    if (t_scr_lo) t_scr_top = mark ? mark : t_scr_lo;
}

uint32_t gm_scan_qwords(uint32_t va, uint32_t len, uint64_t lo, uint64_t hi, uint32_t* hits, uint32_t max) {
    uint32_t found = 0;
    uint64_t at = ((uint64_t)va + 7) & ~7ull, end = (uint64_t)va + len;
    if (!s_ready || end > GM_SPAN) return 0;
    while (at + 8 <= end) {
        uint64_t page_end = (at & ~(uint64_t)(GM_PAGE - 1)) + GM_PAGE;
        if (!gm_ptr_checked((uint32_t)at, 8, 0)) {
            at = page_end;
            continue;
        }
        for (; at + 8 <= end && at + 8 <= page_end; at += 8) {
            uint64_t v;
            memcpy(&v, raw((uint32_t)at, 8), 8);
            if (v >= lo && v < hi) {
                if (found < max && hits) hits[found] = (uint32_t)at;
                found++;
            }
        }
    }
    return found;
}

/* ---- PE32 images ---- */

static void set_err(char* err, size_t n, const char* msg) {
    if (err && n) {
        strncpy(err, msg, n - 1);
        err[n - 1] = 0;
    }
}

static uint32_t apply_relocs(uint32_t base, uint32_t rva, uint32_t size, int32_t delta) {
    uint32_t off = 0, n = 0;
    if (!rva || !size || !delta) return 0;
    while (off + sizeof(pe_base_reloc) <= size) {
        const pe_base_reloc* blk = (const pe_base_reloc*)gm_ptr(base + rva + off, sizeof(pe_base_reloc));
        uint32_t i, count;
        const uint16_t* ent;
        if (!blk || blk->SizeOfBlock < sizeof *blk || off + blk->SizeOfBlock > size) break;
        count = (blk->SizeOfBlock - (uint32_t)sizeof *blk) / 2;
        ent = (const uint16_t*)(blk + 1);
        for (i = 0; i < count; i++) {
            if ((ent[i] >> 12) == PE_REL_HIGHLOW) {
                void* p = gm_ptr(base + blk->VirtualAddress + (ent[i] & 0x0FFFu), 4);
                if (p) {
                    uint32_t value;
                    memcpy(&value, p, sizeof value);
                    value += (uint32_t)delta;
                    memcpy(p, &value, sizeof value);
                    n++;
                }
            }
        }
        off += blk->SizeOfBlock;
    }
    return n;
}

int gm_pe_map_memory(const uint8_t* file, size_t len, int mode, uint32_t at, gm_image_t* img, char* err,
                     size_t errlen) {
    const pe_dos_header* dos = (const pe_dos_header*)file;
    const pe_nt_headers32* nt;
    const pe_opt_header32* opt;
    const pe_section_header* sec;
    uint32_t span, base = 0, want;
    int i, has_relocs;

    memset(img, 0, sizeof *img);
    if (!s_ready) return set_err(err, errlen, "guest memory not initialised"), -1;
    if (len < sizeof *dos || dos->e_magic != 0x5A4D) return set_err(err, errlen, "not an MZ file"), -2;
    if (dos->e_lfanew < 0 || (size_t)dos->e_lfanew + sizeof(pe_nt_headers32) > len)
        return set_err(err, errlen, "bad e_lfanew"), -2;
    nt = (const pe_nt_headers32*)(file + dos->e_lfanew);
    opt = &nt->OptionalHeader;
    if (nt->Signature != 0x00004550u || opt->Magic != 0x10B || nt->FileHeader.Machine != 0x14C)
        return set_err(err, errlen, "not a PE32 i386 image"), -2;
    if (nt->FileHeader.NumberOfSections > GM_MAX_SECTIONS) return set_err(err, errlen, "too many sections"), -2;
    sec = (const pe_section_header*)((const uint8_t*)opt + nt->FileHeader.SizeOfOptionalHeader);
    if ((const uint8_t*)(sec + nt->FileHeader.NumberOfSections) > file + len)
        return set_err(err, errlen, "section table past the end of the file"), -2;

    span = (opt->SizeOfImage + GM_PAGE - 1) & ~(GM_PAGE - 1);
    has_relocs = opt->DataDirectory[PE_DIR_BASERELOC].Size != 0 && !(nt->FileHeader.Characteristics & 1);
    want = mode == GM_PE_AT ? at : opt->ImageBase;
    if (want != opt->ImageBase && !has_relocs) return set_err(err, errlen, "image has no relocations"), -3;
    base = gm_reserve(want, span, "image");
    if (!base && mode == GM_PE_ANYWHERE && has_relocs) base = gm_reserve(0, span, "image");
    if (!base) return set_err(err, errlen, "address range in use"), -3;
    if (!gm_commit(base, span, GM_PROT_RW)) {
        gm_release(base);
        return set_err(err, errlen, "commit failed"), -4;
    }
    if (opt->SizeOfHeaders > len || opt->SizeOfHeaders > span) {
        gm_release(base);
        return set_err(err, errlen, "bad SizeOfHeaders"), -2;
    }
    memcpy(gm_ptr(base, opt->SizeOfHeaders), file, opt->SizeOfHeaders);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        uint32_t vsize = sec[i].VirtualSize ? sec[i].VirtualSize : sec[i].SizeOfRawData;
        uint32_t copy = sec[i].SizeOfRawData < vsize ? sec[i].SizeOfRawData : vsize;
        gm_section_t* s = &img->sections[i];
        if ((uint64_t)sec[i].VirtualAddress + vsize > span) {
            gm_release(base);
            return set_err(err, errlen, "section outside SizeOfImage"), -2;
        }
        if (copy && (uint64_t)sec[i].PointerToRawData + copy <= len)
            memcpy(gm_ptr(base + sec[i].VirtualAddress, copy), file + sec[i].PointerToRawData, copy);
        memcpy(s->name, sec[i].Name, 8);
        s->name[8] = 0;
        s->va = base + sec[i].VirtualAddress;
        s->vsize = vsize;
        s->raw_size = sec[i].SizeOfRawData;
        s->characteristics = sec[i].Characteristics;
    }
    img->nsections = nt->FileHeader.NumberOfSections;
    img->base = base;
    img->image_base = opt->ImageBase;
    img->span = span;
    img->entry = opt->AddressOfEntryPoint ? base + opt->AddressOfEntryPoint : 0;
    img->import_rva = opt->DataDirectory[PE_DIR_IMPORT].VirtualAddress;
    img->import_size = opt->DataDirectory[PE_DIR_IMPORT].Size;
    img->export_rva = opt->DataDirectory[0].VirtualAddress;
    img->export_size = opt->DataDirectory[0].Size;
    img->resource_rva = opt->DataDirectory[PE_DIR_RESOURCE].VirtualAddress;
    img->resource_size = opt->DataDirectory[PE_DIR_RESOURCE].Size;
    img->reloc_rva = opt->DataDirectory[PE_DIR_BASERELOC].VirtualAddress;
    img->reloc_size = opt->DataDirectory[PE_DIR_BASERELOC].Size;
    img->stamp = nt->FileHeader.TimeDateStamp;
    img->machine = nt->FileHeader.Machine;
    img->characteristics = nt->FileHeader.Characteristics;
    if (base != opt->ImageBase)
        img->relocated_dwords = apply_relocs(base, img->reloc_rva, img->reloc_size, (int32_t)(base - opt->ImageBase));
    return 0;
}

int gm_pe_map(const char* path, int mode, uint32_t at, gm_image_t* img, char* err, size_t errlen) {
    FILE* f = fopen(path, "rb");
    long size;
    uint8_t* buf;
    int r;
    if (!f) return set_err(err, errlen, "cannot open file"), -5;
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return set_err(err, errlen, "bad file size"), -5;
    }
    buf = (uint8_t*)malloc((size_t)size);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        free(buf);
        fclose(f);
        return set_err(err, errlen, "read failed"), -5;
    }
    fclose(f);
    r = gm_pe_map_memory(buf, (size_t)size, mode, at, img, err, errlen);
    free(buf);
    return r;
}

const gm_section_t* gm_pe_section(const gm_image_t* img, const char* name) {
    for (int i = 0; i < img->nsections; i++)
        if (!strcmp(img->sections[i].name, name)) return &img->sections[i];
    return NULL;
}

static const char* guest_str(uint32_t va, uint32_t max) {
    for (uint32_t i=0; i<max; i++) {
        if ((uint64_t)va+i>=GM_SPAN) return NULL;
        const char* s=(const char*)gm_ptr_checked(va,i+1,0);
        if (!s) return NULL;
        if (!s[i]) return s;
    }
    return NULL;
}

int gm_pe_bind(const gm_image_t* img, gm_resolve_fn resolve, void* user, uint32_t* bound) {
    uint32_t d, nbound = 0;
    int unresolved = 0;
    if (bound) *bound = 0;
    if (!img->import_rva) return 0;
    for (d = img->base + img->import_rva;; d += (uint32_t)sizeof(pe_import_descriptor)) {
        const pe_import_descriptor* desc = (const pe_import_descriptor*)gm_ptr_checked(d, sizeof *desc, 0);
        const char* dll;
        uint32_t ilt, iat;
        if (!desc || !desc->Name) break;
        dll = guest_str(img->base + desc->Name, 260);
        if (!dll) return -1;
        ilt = img->base + (desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk);
        iat = img->base + desc->FirstThunk;
        for (;; ilt += 4, iat += 4) {
            uint32_t* in = (uint32_t*)gm_ptr_checked(ilt, 4, 0);
            uint32_t* out = (uint32_t*)gm_ptr_checked(iat, 4, 1);
            uint32_t va;
            if (!in || !out) return -1;
            if (!*in) break;
            if (*in & PE_ORDINAL_FLAG) {
                va = resolve(dll, NULL, (uint16_t)(*in & 0xFFFFu), user);
            } else {
                const char* name = guest_str(img->base + *in + 2, 512);
                va = name ? resolve(dll, name, 0, user) : 0;
            }
            *out = va;
            if (va) nbound++;
            else unresolved++;
        }
    }
    if (bound) *bound = nbound;
    return unresolved;
}

uint32_t gm_pe_export(const gm_image_t* img, const char* name, uint16_t ordinal) {
    const uint32_t* dir;
    uint32_t nfuncs, nnames, funcs, names, ords, rva = 0, i;
    if (!img->export_rva) return 0;
    dir = (const uint32_t*)gm_ptr_checked(img->base + img->export_rva, 40, 0);
    if (!dir) return 0;
    /* IMAGE_EXPORT_DIRECTORY: Base at +16, NumberOfFunctions +20, NumberOfNames +24, then the three RVAs */
    nfuncs = dir[5];
    nnames = dir[6];
    funcs = img->base + dir[7];
    names = img->base + dir[8];
    ords = img->base + dir[9];
    if (name) {
        for (i = 0; i < nnames; i++) {
            const uint32_t* np = (const uint32_t*)gm_ptr_checked(names + 4 * i, 4, 0);
            const uint16_t* op = (const uint16_t*)gm_ptr_checked(ords + 2 * i, 2, 0);
            const char* s = np ? guest_str(img->base + *np, 512) : NULL;
            if (s && op && !strcmp(s, name)) {
                const uint32_t* fp = *op < nfuncs ? (const uint32_t*)gm_ptr_checked(funcs + 4 * *op, 4, 0) : NULL;
                rva = fp ? *fp : 0;
                break;
            }
        }
    } else if (ordinal >= dir[4] && (uint32_t)(ordinal - dir[4]) < nfuncs) {
        const uint32_t* fp = (const uint32_t*)gm_ptr_checked(funcs + 4 * (uint32_t)(ordinal - dir[4]), 4, 0);
        rva = fp ? *fp : 0;
    }
    if (!rva || (rva >= img->export_rva && rva < img->export_rva + img->export_size)) return 0;
    return img->base + rva;
}
