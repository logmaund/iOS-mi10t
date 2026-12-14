// The only TLS object in this program is a C++ history and its guard.
// A dynamically allocated page joins the live list on the first lookup.
typedef struct Storage {
    Record record;
    unsigned char guard;
    long owner;
    struct Storage *next;
    void (*destroy)(void *);
    void *argument;
    unsigned retired;
} Storage;
_Static_assert(sizeof(Record)==24 && offsetof(Storage,guard)==24,"TLS layout");
_Static_assert(sizeof(Storage)<=page,"TLS page");
static Storage *active;
static unsigned registry,allocations,destructions,freed;

static Storage *find_storage(long id) {
    for(Storage *s=active;s;s=s->next) if(s->owner==id) return s;
    return 0;
}
void *_tlv_bootstrap(const uint64_t *descriptor) {
    long id=thread_id();
    uint64_t offset=descriptor[2];
    if(offset!=0 && offset!=sizeof(Record)) fail(124);
    lock(&registry);
    Storage *s=find_storage(id);
    if(!s) {
        s=(Storage *)allocate(page);
        const unsigned char *initial=(const unsigned char *)(descriptor+(offset ? 3 : 6));
        for(unsigned i=0;i<sizeof(Record);i++) ((unsigned char *)&s->record)[i]=initial[i];
        if(s->guard || s->destroy) fail(125);
        s->owner=id;
        s->next=active;
        active=s;
        allocations++;
    }
    unlock(&registry);
    return (unsigned char *)s+offset;
}
void _tlv_atexit(void (*fn)(void *),void *argument,void *image) {
    lock(&registry);
    Storage *s=find_storage(thread_id());
    if(!s || s->destroy || !fn || argument!=&s->record || !image) fail(126);
    s->destroy=fn;
    s->argument=argument;
    unlock(&registry);
}
void record_destroyed(Record *r) {
    lock(&registry);
    Storage *s=find_storage(thread_id());
    if(!s || r!=&s->record || s->retired || r->owner!=s->owner ||
       r->jobs!=per_worker || r->sum!=r->tag*per_worker*(per_worker+1)/2) fail(127);
    s->retired=1;
    destructions++;
    unlock(&registry);
}
static void finish_storage(void) {
    lock(&registry);
    Storage *s=find_storage(thread_id());
    if(!s || !s->destroy || !s->guard) fail(128);
    unlock(&registry);
    s->destroy(s->argument);
    lock(&registry);
    Storage **link=&active;
    while(*link && *link!=s) link=&(*link)->next;
    if(!*link || !s->retired) fail(129);
    *link=s->next;
    if(syscall6(73,(long)s,page,0,0,0,0)) fail(130);
    freed++;
    unlock(&registry);
}
