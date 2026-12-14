// Emulator-only. Select read-only APFS media by exact size and container UUID.
// No Android storage, native controller access or write partition.
#ifdef BOLT
#error The simulated volumes must never be included in a handset build
#endif
static void block_start(void) {
    static const efi_guid guid=EFI_BLOCK_IO_GUID;
    static const struct {
        char name[12];
        uint64_t bytes;
        uint8_t uuid[16];
    } allowed[]={
        {"iosroot",9472835584ULL,{0x9d,0x85,0x9b,0xca,0x7c,0xe0,0x4c,0x43,0xbb,0xd4,0x36,0x19,0x7a,0xdb,0xf9,0xf1}},
        {"ioscache",5498732544ULL,{0xee,0x45,0xfd,0xca,0x05,0xa2,0x4c,0x9c,0x99,0xc7,0xd9,0x21,0x8c,0x8e,0xcf,0xaa}},
        {"iosapp",16777216ULL,{0xfc,0xd0,0x48,0xb8,0xe6,0xae,0x42,0xc1,0xb2,0x18,0x68,0x45,0x38,0x82,0x62,0xb1}}
    };
    efi_handle *handles;
    uint64_t count;
    unsigned seen=0;
    block_enabled=0;
    block_parts_kept=0;
    block_write_requested=0;
    block_write_part=block_dsu_part=-1;
    memset(&block_shared,0,sizeof(block_shared));
    if(EFI_ERROR(BS->locate_handle_buffer(ByProtocol,&guid,NULL,&count,&handles))) return;
    for(uint64_t i=0;i<count;i++) {
        efi_block_io *bio;
        if(EFI_ERROR(BS->handle_protocol(handles[i],&guid,(void **)&bio)) || !bio || !bio->media) continue;
        const uint32_t bs=bio->media->block_size;
        print("IOSVOL media %d last %x size %d readonly %d\n",i,bio->media->last_block,(uint64_t)bs,(uint64_t)bio->media->read_only);
        if(bio->media->logical != IOSVOL_LOGICAL || !bio->media->present || !bio->media->read_only ||
           (bs!=512 && bs!=4096) || !bio->read_blocks) continue;
        for(unsigned j=0;j<sizeof(allowed)/sizeof(allowed[0]);j++) {
            if(bio->media->last_block!=allowed[j].bytes/bs-1) continue;
            if(EFI_ERROR(bio->read_blocks(bio,bio->media->media_id,0,4096,block_buffer))) continue;
            if(memcmp(block_buffer+32,"NXSB",4) || memcmp(block_buffer+72,allowed[j].uuid,16)) continue;
            if(seen&(1U<<j)) { print("IOSVOL duplicate disk\n"); return; }
            seen|=1U<<j;
            struct loader_block_part *part=&block_shared.part[block_shared.parts];
            memcpy(part->name,allowed[j].name,sizeof(allowed[j].name));
            part->block_size=bs;
            part->blocks=allowed[j].bytes/bs;
            part->unit=0xffff;
            part->lun=0xff;
            block_bios[block_shared.parts++]=bio;
            block_keep_last();
        }
    }
    if(seen!=7) { print("IOSVOL incomplete mask %x\n",(uint64_t)seen); return; }
    block_shared.magic=BLOCK_MAGIC;
    block_shared.version=BLOCK_VERSION;
    block_shared.size=sizeof(block_shared);
    block_shared.buffer_size=BLOCK_BUFFER_SIZE;
    block_shared.buffer_pa=(uint64_t)(uintptr_t)block_buffer;
    clean_dcache((uint64_t)(uintptr_t)&block_shared,(uint64_t)(uintptr_t)&block_shared+sizeof(block_shared));
    block_enabled=1;
    print("IOSVOL 3 read-only disks\n");
}
