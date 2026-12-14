// The dispatcher posts one numbered job to each worker before waiting.
enum { per_worker=32, increments=8, waves=2, page=16384, stack_size=5*page };
typedef struct {
    long owner;
    unsigned magic,jobs,sum,tag;
} Record;
#ifdef __cplusplus
extern "C" {
#endif
Record *current_record(void);
void record_destroyed(Record *record);
#ifdef __cplusplus
}
#endif
