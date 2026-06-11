#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "shared.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/wait.h>

/*
 * SimpleScheduler - Round Robin CPU Scheduler 
 * ---------------------------------------------------
 * - Dequeues up to ncpu jobs per tick from ready_q
 * - Runs each job for one timeslice (TSLICE_ms)
 * - Sends SIGCONT to resume, SIGSTOP to preempt
 * - Updates run_slices, finish_tick, alive status
 * - Cleans up any missed jobs before exit
 */

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s NCPU TSLICE_ms\n", argv[0]);
        return 1;
    }

    /* Attach to shared memory */
    int shm_fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (shm_fd < 0) { perror("shm_open"); return 1; }
    shm_data_t *shm = mmap(NULL, sizeof(shm_data_t),
                           PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm == MAP_FAILED) { perror("mmap"); return 1; }

    /* Open semaphore */
    sem_t *sem = sem_open(SEM_NAME, 0);
    if (sem == SEM_FAILED) { perror("sem_open"); return 1; }

    while (1) {
        /* Increment global tick */
        sem_wait(sem);
        shm->current_tick++;
        int cur_tick = shm->current_tick;
        int ncpu = shm->ncpu;
        int tslice_ms = shm->tslice_ms;

        /* Dequeue up to ncpu jobs */
        int run_idxs[64];
        int run_count = 0;
        while (run_count < ncpu && shm->rq_count > 0) {
            int idx = shm->ready_q[shm->rq_head];
            shm->rq_head = (shm->rq_head + 1) % MAX_JOBS;
            shm->rq_count--;
            if (idx >= 0 && idx < MAX_JOBS &&
                shm->jobs[idx].alive && shm->jobs[idx].pid > 0) {
                run_idxs[run_count++] = idx;
            }
        }
        sem_post(sem);

        /* Resume selected jobs */
        for (int j = 0; j < run_count; ++j) {
            int idx = run_idxs[j];
            pid_t pid = shm->jobs[idx].pid;

            sem_wait(sem);
            if (shm->jobs[idx].start_tick == -1)
                shm->jobs[idx].start_tick = cur_tick;
            sem_post(sem);

            if (kill(pid, 0) == 0)
                kill(pid, SIGCONT);
        }

        /* Let jobs run for one timeslice */
        usleep((unsigned int)tslice_ms * 1000U);

        /* Stop or finalize jobs */
        for (int j = 0; j < run_count; ++j) {
            int idx = run_idxs[j];
            pid_t pid = shm->jobs[idx].pid;
            int status;
            pid_t r = waitpid(pid, &status, WNOHANG);

            if (r == 0) {
                /* Still running → preempt & requeue */
                if (kill(pid, 0) == 0)
                    kill(pid, SIGSTOP);
                sem_wait(sem);
                shm->jobs[idx].run_slices++;
                shm->ready_q[shm->rq_tail] = idx;
                shm->rq_tail = (shm->rq_tail + 1) % MAX_JOBS;
                shm->rq_count++;
                sem_post(sem);
            } else if (r > 0) {
                /* Finished naturally */
                sem_wait(sem);
                shm->jobs[idx].run_slices++;
                shm->jobs[idx].alive = 0;
                shm->jobs[idx].finish_tick = cur_tick;
                sem_post(sem);
            } else {
                /* Defensive: mark finished on unexpected state */
                sem_wait(sem);
                shm->jobs[idx].alive = 0;
                shm->jobs[idx].finish_tick = cur_tick;
                sem_post(sem);
            }
        }

        /* Cleanup pass — reap any finished jobs missed by WNOHANG */
        sem_wait(sem);
        for (int k = 0; k < MAX_JOBS; ++k) {
            if (shm->jobs[k].alive && shm->jobs[k].pid > 0) {
                int status;
                pid_t res = waitpid(shm->jobs[k].pid, &status, WNOHANG);
                if (res > 0) {
                    shm->jobs[k].alive = 0;
                    shm->jobs[k].finish_tick = shm->current_tick;
                }
            }
        }

        /* Check if scheduler should exit */
        int any_alive = 0;
        for (int k = 0; k < MAX_JOBS; ++k) {
            if (shm->jobs[k].alive) { any_alive = 1; break; }
        }
        int should_exit = (shm->terminate && !any_alive);
        sem_post(sem);

        if (should_exit) break;
    }

    sem_close(sem);
    munmap(shm, sizeof(shm_data_t));
    close(shm_fd);
    return 0;
}
