// Clang emits a descriptor, an initialization guard and a destructor
// registration for each of these function-local thread_local objects.
extern "C" void on_exit_record(unsigned kind,unsigned role);
struct Record {
    unsigned kind,role;
    ~Record() { on_exit_record(kind,role); }
};
static __attribute__((noinline)) Record *outer_record() {
    static thread_local Record outer={1,0};
    return &outer;
}
static __attribute__((noinline)) Record *inner_record() {
    static thread_local Record inner={2,0};
    return &inner;
}
extern "C" int touch_records(unsigned role) {
    Record *outer=outer_record(),*inner=inner_record();
    if(outer==inner || outer->kind!=1 || inner->kind!=2 ||
       outer->role || inner->role) return 0;
    outer->role=inner->role=role+1;
    // Repeat both accesses to exercise the guards without registering again.
    return outer_record()==outer && inner_record()==inner &&
           outer->role==role+1 && inner->role==role+1;
}
