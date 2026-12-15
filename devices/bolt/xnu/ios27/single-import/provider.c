// One ordinary function export. Only the library is recompiled for the swap.
#ifndef ADJUSTMENT
#error "Specify ADJUSTMENT"
#endif
#ifdef UNRELATED
int alternate_value(int input) { return input + ADJUSTMENT; }
#else
int sample_value(int input) { return 3 * input + ADJUSTMENT; }
#endif
