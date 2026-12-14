// Four successive phase numbers per object. The last release in the final
// round comes from the worker's thread-local destructor.
enum { rounds=128, promote_first=0, release_first=1, unordered=2, early=3 };
static inline unsigned count_rounds(int mode) { return mode==early ? 1 : rounds; }
static inline int pause_in_dealloc(int mode) { return mode==release_first || mode==early; }
