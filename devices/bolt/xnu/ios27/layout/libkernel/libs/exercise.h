// Included in the callback fixture only for the source-built library suite.
extern int arena_start(void);
extern int arena_empty(void);
extern int arena_last_value(const void *);
static pthread_key_t stable,temporary,recycled;

static void destroy_key(void *value) {
    Thread *t=current();
    if(pthread_self()!=&t->native || pthread_getspecific(stable) || value!=t->owned ||
       *(long *)value!=t->id || !mfm_claimed_address(value)) fail(225);
    if(++t->passes==1) {
        if(pthread_setspecific(stable,value)) fail(226);
    } else if(t->passes==2) {
        mfm_free(value);
        t->owned=NULL;
    } else fail(227);
}

static int key_setup(void) {
    const char *env[]={NULL};
    _pthread_key_global_init(env);
    pthread_key_t keys[256],extra;
    for(unsigned i=0;i<256;i++)
        if(pthread_key_create(&keys[i],NULL) || keys[i]!=256+i) return 0;
    if(pthread_key_create(&extra,NULL)!=EAGAIN) return 0;
    for(unsigned i=0;i<256;i++) if(pthread_key_delete(keys[i])) return 0;
    return pthread_key_delete(keys[0])==EINVAL && pthread_setspecific(keys[0],&stable)==EINVAL &&
        !pthread_key_create(&stable,destroy_key) && stable==keys[0] &&
        !pthread_key_create(&temporary,NULL) && temporary==keys[1];
}

static int key_install(Thread *t) {
    if(pthread_self()!=&t->native || pthread_getspecific(stable) || pthread_getspecific(temporary)) return 0;
    t->owned=mfm_alloc(sizeof(long));
    if(!t->owned || mfm_alloc_size(t->owned)!=16) return 0;
    *t->owned=t->id;
    return !pthread_setspecific(stable,t->owned) && !pthread_setspecific(temporary,t);
}

static int keys_live(Thread *t) {
    return pthread_self()==&t->native && pthread_getspecific(stable)==t->owned &&
        t->owned && *t->owned==t->id && !pthread_getspecific(recycled);
}

static int drain(Thread *t) {
    if(!keys_live(t)) return 0;
    _pthread_tsd_cleanup(&t->native);
    return t->passes==2 && !t->owned && !pthread_getspecific(stable) && !t->native.max_tsd_key;
}
