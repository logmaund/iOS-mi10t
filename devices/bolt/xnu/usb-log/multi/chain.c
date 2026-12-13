typedef int (*Calculate)(int);
extern int bolt_stage(int, Calculate);
static int (*volatile stage)(int, Calculate) = bolt_stage;

#ifdef TRANSITIVE_ONLY
int main(void) { return stage(11, (Calculate)0); }
#else
extern int bolt_calculate(int);
static Calculate volatile calculate = bolt_calculate;
int main(void) {
    int part = stage(5, calculate);
    if (part < 0) return 120; // The two references must share a function address.
    return calculate(23) + part;
}
#endif
