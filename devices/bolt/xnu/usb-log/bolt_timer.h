// GIC INTIDs for the EL1 virtual timer. The vendor SDM845 tree specifies PPI 3.
static unsigned
bolt_timer_id(const void *board, unsigned size, unsigned long long dist, unsigned long long redist)
{
    const unsigned char *name = board;
    if (size == 5 && name && name[0]=='b' && name[1]=='o' && name[2]=='l' &&
        name[3]=='t' && name[4]==0 && dist==0x17a00000ULL && redist==0x17a60000ULL) {
        return 16 + 3;
    }
    return 27;
}
