#ifndef SHARED_H
#define SHARED_H

#include <stdbool.h>
#include <sys/types.h>

#define SHM_NAME "/simple_scheduler_shm_v1"
#define SEM_NAME "/simple_scheduler_sem_v1"

#define MAX_JOBS 128
#define NAME_LEN 256

typedef struct {
    pid_t pid;
    char name[NAME_LEN];
    int alive;          // 1 = in system (queued or running), 0 = finished
    int submit_tick;    // tick when submitted
    int start_tick;     // tick when first started (-1 if not started)
    int run_slices;     // how many slices it actually ran
    int finish_tick;    // tick when completed (0 if not yet)
} job_slot_t;

typedef struct {
    int ncpu;
    int tslice_ms;
    int current_tick;   // increments each quantum
    int terminate;      // set by shell when user typed exit

    /* Ready queue (FIFO) holds indices into jobs[] */
    int ready_q[MAX_JOBS];
    int rq_head;
    int rq_tail;
    int rq_count;

    job_slot_t jobs[MAX_JOBS];
} shm_data_t;

#endif
