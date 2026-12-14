// Two project threads communicate via monotonic phase numbers.
extern int test_mode(void);
extern int participate(unsigned role);
extern int exercise_threads(ClassRecord *cls);
static int worker_result;
static long main_id,worker_id;
static unsigned phase[2],done;

#include "xnu_wait.h"
