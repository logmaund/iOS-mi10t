// One imported function pointer in writable data, no libc or shared cache.
extern int bolt_calculate(int);
int (*volatile bolt_import)(int) = bolt_calculate;
int main(void) { return bolt_import(23); }
