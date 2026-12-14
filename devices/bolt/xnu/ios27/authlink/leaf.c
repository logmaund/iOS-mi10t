#include "api.h"

const int bolt_bias = BOLT_BIAS;
int bolt_value(int x) { return x * 3 + BOLT_BIAS; }
Provider bolt_provider(void) { return (Provider){bolt_value,&bolt_bias}; }
