// Guest controls independent of the provider. A round trip alone would miss
// a matching encoder and decoder bug such as reversed integer byte order.
static void check_dictionary(void) {
    static const uint8_t example[]={
        1,1,2,'s','O','K',
        1,2,8,'n',1,2,3,4,5,6,7,0x80,
        1,3,1,'b',1,
        1,4,3,'d',0,0xff,0
    };
    static const uint8_t duplicate[]={1,3,1,'b',0,1,3,1,'b',1};
    static const uint8_t bad_bool[]={1,3,1,'b',2};
    static const uint8_t bad_number[]={1,2,1,'i',0};
    static const uint8_t data[]={0,0xff,0};
    const uint64_t n=0x8007060504030201ull;
    Dict d;
    reset_dict(&d);
    if(!put_text(&d,"s","OK") || !put_number(&d,"n",n) || !put_bool(&d,"b",1) ||
       !put_data(&d,"d",data,sizeof(data)) || d.count!=4 || d.len!=sizeof(example) ||
       !equal_bytes(d.bytes,example,sizeof(example)) || put_text(&d,"n","duplicate")) finish(120);
    uint64_t value;
    Slice blob;
    if(!parse_dict(&d,example,sizeof(example),4) || !is_bool(&d,"b",1) ||
       !get_number(&d,"n",&value) || value!=n || !is_text(&d,"s","OK") ||
       !get_field(&d,"d",DATA,&blob) || blob.len!=3 || !equal_bytes(blob.data,data,3)) finish(121);
    if(parse_dict(&d,duplicate,sizeof(duplicate),2) || parse_dict(&d,bad_bool,sizeof(bad_bool),1) ||
       parse_dict(&d,bad_number,sizeof(bad_number),1) || parse_dict(&d,example,sizeof(example),3) ||
       parse_dict(&d,example,sizeof(example)-1,4)) finish(122);
    uint8_t full[CAPACITY-4];
    for(unsigned i=0;i<sizeof(full);i++) full[i]=i;
    reset_dict(&d);
    if(!put_data(&d,"d",full,sizeof(full)) || d.len!=CAPACITY || put_bool(&d,"x",0)) finish(123);
}
