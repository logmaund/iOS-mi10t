// Common ABI for the local library and its alternate build.
typedef int (*Function)(int);
typedef const int *Data;
typedef struct { Function fn; Data bias; } Provider;
Provider bolt_provider(void);
