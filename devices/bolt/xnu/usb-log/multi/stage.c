// Keep a classic non-lazy pointer import, including when optimizing the caller.
typedef int (*Calculate)(int);
extern int bolt_calculate(int);
static Calculate volatile calculate = bolt_calculate;
int bolt_stage(int value, Calculate expected) {
    if (expected && expected != calculate) return -1;
    return calculate(value) + STAGE_BONUS;
}
