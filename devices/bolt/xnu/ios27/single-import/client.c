// A regular non-lazy pointer import. The compiler cannot inline the provider.
#ifdef UNRELATED
extern int alternate_value(int);
static int (*volatile operation)(int) = alternate_value;
#else
extern int sample_value(int);
static int (*volatile operation)(int) = sample_value;
#endif

int main(void) {
    int first = operation(11);
    return first + operation(3);
}
