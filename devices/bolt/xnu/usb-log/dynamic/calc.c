// Two builds of the same API let us verify which file the program actually uses.
#ifndef BOLT_BIAS
#define BOLT_BIAS 2
#endif
int bolt_calculate(int input) { return 3 * input + BOLT_BIAS; }
