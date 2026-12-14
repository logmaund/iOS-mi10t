// Private pipes in the guest. The parent assigns these descriptors before exec.
enum { INPUT=20, OUTPUT=21, PROBE=1, TEMPORARY=75, INVALID=64 };
typedef struct { uint32_t operation, sequence, argument, attempt, failures; } Request;
typedef struct { uint32_t pid, sequence, result; } Reply;
_Static_assert(sizeof(Request)==20 && sizeof(Reply)==12,"fixed message size");
