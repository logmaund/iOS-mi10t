// Only the paired ARM64 main executable. The existing four-page in-memory
// span is unchanged. __LINKEDIT is a separate, file-bounded metadata range.
// No reads or writes through base beyond that span.
typedef struct {
    char name[16], segment[16];
    uint64_t address, bytes;
    uint32_t offset, align, reloc, relocs, flags, reserved[3];
} ConstSection;
_Static_assert(sizeof(ConstSection)==80,"section_64");

static int section_bounds(const Segment *s,const char *name) {
    if(s->c.size<sizeof *s || s->sections>(s->c.size-sizeof *s)/sizeof(ConstSection) ||
       s->c.size!=sizeof *s+s->sections*sizeof(ConstSection)) return 0;
    const ConstSection *v=(const ConstSection *)(s+1);
    uint64_t last=0;
    for(unsigned i=0;i<s->sections;i++) {
        const ConstSection *a=v+i;
        const byte *seg=(const byte *)a->segment;
        if(!match(seg,seg+16,name) || a->address<s->address ||
           a->align>14 || (a->address&((1u<<a->align)-1)) || a->reloc || a->relocs) return 0;
        uint64_t offset=a->address-s->address;
        if(offset<last || offset>s->extent || a->bytes>s->extent-offset) return 0;
        if((a->flags&255)==1) {
            if(a->offset || s->offset!=3*PAGE) return 0; // __DATA zero fill
        } else if(a->offset!=s->offset+offset || offset>s->bytes || a->bytes>s->bytes-offset)
            return 0;
        last=offset+a->bytes;
    }
    return 1;
}

static int segment_at(const Segment *s,unsigned i,long file_size) {
    const char *name=i==0?"__PAGEZERO":i==1?"__TEXT":i==2?"__DATA_CONST":
                     i==3?"__DATA":"__LINKEDIT";
    unsigned prot=i==0?0:i==1?5:i==4?1:3;
    uint64_t off=i<2?0:i*PAGE, extent=i==0?0x100000000ULL:i==1?2*PAGE:PAGE;
    const byte *n=(const byte *)s->name;
    if(i>4 || file_size<=4*PAGE || file_size-4*PAGE>PAGE ||
       !match(n,n+16,name) || s->address!=(i?0x100000000ULL+off:0) ||
       s->extent!=extent || s->offset!=off || s->maxprot!=prot || s->prot!=prot ||
       s->flags!=(i==2?0x10u:0u) || // SG_READ_ONLY
       s->bytes!=(i==0?0:i==4?(uint64_t)file_size-off:extent) ||
       ((i==0 || i==4) ? s->sections!=0 : !s->sections)) return 0;
    return section_bounds(s,name);
}

// XNU bsd/sys/proc_info.h, PROC_PIDREGIONINFO, for this process alone.
typedef struct {
    uint32_t protection, maximum;
    byte rest[72];
    uint64_t address, size;
} LocalRegion;
_Static_assert(sizeof(LocalRegion)==96,"proc_regioninfo");
static int layout_error;
static int region(long pid,const byte *base,unsigned page,unsigned prot) {
    static LocalRegion r; // single-threaded loader, inspect one page at a time
    uint64_t address=(uint64_t)base+page*PAGE;
    layout_error=140+page;
    if(syscall6(SYS_proc_info,2,pid,7,address,(long)&r,sizeof r)!=sizeof r ||
       address<r.address || r.size<PAGE || address-r.address>r.size-PAGE) return 0;
    layout_error=145+page;
    return r.protection==prot;
}

static const char *app_file;
static int constant_layout(byte *base,const Segment *zero,const Segment *text,
                           const Segment *constant,const Segment *data,const Segment *link) {
    layout_error=130;
    if(!app_file || ((uintptr_t)base&(PAGE-1)) || (uintptr_t)base>UINTPTR_MAX-5*PAGE) return 0;
    layout_error=131;
    long fd=syscall6(SYS_open,(long)app_file,0,0,0,0,0);
    if(fd<0) return 0;
    layout_error=132;
    long length=syscall6(SYS_SEEK,fd,0,2,0,0,0);
    if(syscall6(SYS_close,fd,0,0,0,0,0)) return 0;
    layout_error=133;
    if(!segment_at(zero,0,length) || !segment_at(text,1,length) ||
       !segment_at(constant,2,length) || !segment_at(data,3,length) ||
       !segment_at(link,4,length)) return 0;
    // There is no admitted fixup writer for this layout. Never request write
    // access. Seal the kernel's mapping before checking any fixup format.
    layout_error=134;
    long pid=syscall6(SYS_getpid,0,0,0,0,0,0);
    if(pid<=0 || syscall6(SYS_PROTECT,(long)(base+2*PAGE),PAGE,1,0,0,0)) return 0;
    if(!region(pid,base,0,5) || !region(pid,base,1,5) || !region(pid,base,2,1) ||
       !region(pid,base,3,3) || !region(pid,base,4,1)) return 0;
    layout_error=135;
    static const char status[]="LAYOUT XNU __TEXT r-x __DATA_CONST r-- __DATA rw- __LINKEDIT r--\n";
    // The minimal guest launchd opens its own console. fd 1 is not guaranteed.
    long console=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(console<0) return 0;
    long sent=syscall6(SYS_write,console,(long)status,sizeof status-1,0,0,0);
    if(syscall6(SYS_close,console,0,0,0,0,0) || sent!=sizeof status-1) return 0;
    layout_error=0;
    return 1;
}
