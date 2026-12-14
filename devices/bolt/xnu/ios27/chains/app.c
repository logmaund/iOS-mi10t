typedef int (*Calculate)(int);
extern int bolt_calculate(int);
extern int bolt_stage(int,Calculate);
static int local(int x) { return x+1; }
static int (*volatile stage)(int,Calculate) = bolt_stage;
static Calculate volatile imported = bolt_calculate;
static Calculate volatile adjust = local;

int main(void) {
    int part=stage(5,imported);
    if(part<0 || adjust(3)!=4) return 121;
    return adjust(imported(10)+part);
}
