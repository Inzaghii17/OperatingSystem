#define _POSIX_C_SOURCE 200809L
#include "shared.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/wait.h>
#include <errno.h>

void die(const char *msg) { perror(msg); exit(1); }

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s NCPU TSLICE_ms\n", argv[0]);
        return 1;
    }

    int ncpu = atoi(argv[1]);
    int tslice_ms = atoi(argv[2]);
    if (ncpu <= 0 || tslice_ms <= 0) {
        fprintf(stderr, "Invalid arguments\n");
        return 1;
    }

    /* Create and map shared memory */
    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd < 0) die("shm_open");
    if (ftruncate(shm_fd, sizeof(shm_data_t)) == -1) die("ftruncate");
    shm_data_t *shm = mmap(NULL, sizeof(shm_data_t),
                           PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm == MAP_FAILED) die("mmap");
    close(shm_fd);

    /* Initialize shared area */
    shm->ncpu = ncpu;
    shm->tslice_ms = tslice_ms;
    shm->current_tick = 0;
    shm->terminate = 0;
    shm->rq_head = 0;
    shm->rq_tail = 0;
    shm->rq_count = 0;
    for (int i = 0; i < MAX_JOBS; ++i) {
        shm->ready_q[i] = -1;
        shm->jobs[i].alive = 0;
        shm->jobs[i].pid = 0;
        shm->jobs[i].start_tick = -1;
        shm->jobs[i].run_slices = 0;
        shm->jobs[i].finish_tick = 0;
        shm->jobs[i].submit_tick = 0;
        shm->jobs[i].name[0] = '\0';
    }

    /* Create semaphore */
    sem_unlink(SEM_NAME);
    sem_t *sem = sem_open(SEM_NAME, O_CREAT | O_EXCL, 0666, 1);
    if (sem == SEM_FAILED) die("sem_open");

    /* Launch scheduler */
    pid_t sched_pid = fork();
    if (sched_pid < 0) die("fork");
    if (sched_pid == 0) {
        char ncpu_s[16], ts_s[16];
        snprintf(ncpu_s, sizeof(ncpu_s), "%d", ncpu);
        snprintf(ts_s, sizeof(ts_s), "%d", tslice_ms);
        execl("./SimpleScheduler", "./SimpleScheduler", ncpu_s, ts_s, (char*)NULL);
        perror("execl scheduler");
        _exit(1);
    }

    printf("SimpleShell started (Scheduler PID=%d)\n", sched_pid);

    char line[512];
    while (1) {
        printf("SimpleShell$ ");
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            /* treat EOF as exit */
            strcpy(line, "exit\n");
        }

        line[strcspn(line, "\n")] = '\0';
        if (strlen(line) == 0) continue;

        if (strncmp(line, "submit ", 7) == 0) {
            char *prog = line + 7;
            /* Do not allow pipes or arguments in this simple shell */
            if (strchr(prog, '|')) {
                printf("Pipes not allowed\n");
                continue;
            }
            if (access(prog, X_OK) != 0) {
                printf("Cannot execute '%s': %s\n", prog, strerror(errno));
                continue;
            }

            pid_t pid = fork();
            if (pid < 0) { perror("fork job"); continue; }

            if (pid == 0) {
                /* CHILD: stop immediately then exec the job.
                   We stop before exec to ensure job's runtime begins only after scheduler SIGCONT. */
                kill(getpid(), SIGSTOP);
                execl(prog, prog, (char*)NULL);
                perror("execl job");
                _exit(1);
            }

            /* PARENT: record job in shared memory and enqueue index */
            sem_wait(sem);
            int placed_index = -1;
            for (int i = 0; i < MAX_JOBS; ++i) {
                if (!shm->jobs[i].alive) {
                    placed_index = i;
                    shm->jobs[i].alive = 1;
                    shm->jobs[i].pid = pid;
                    strncpy(shm->jobs[i].name, prog, NAME_LEN - 1);
                    shm->jobs[i].name[NAME_LEN - 1] = '\0';
                    /* set submit_tick to current tick (no +1) */
                    shm->jobs[i].submit_tick = shm->current_tick;
                    shm->jobs[i].start_tick = -1;
                    shm->jobs[i].run_slices = 0;
                    shm->jobs[i].finish_tick = 0;
                    break;
                }
            }
            if (placed_index == -1) {
                /* No slot free */
                sem_post(sem);
                kill(pid, SIGKILL);
                printf("Scheduler queue full.\n");
                continue;
            }

            /* Enqueue job index into ready queue (at tail) */
            if (shm->rq_count < MAX_JOBS) {
                shm->ready_q[shm->rq_tail] = placed_index;
                shm->rq_tail = (shm->rq_tail + 1) % MAX_JOBS;
                shm->rq_count++;
            } else {
                /* Shouldn't happen; undo placement defensively */
                shm->jobs[placed_index].alive = 0;
                shm->jobs[placed_index].pid = 0;
                sem_post(sem);
                kill(pid, SIGKILL);
                printf("Ready queue unexpectedly full.\n");
                continue;
            }
            sem_post(sem);

            printf("Job submitted: PID=%d (waiting to be scheduled)\n", pid);

        } else if (strcmp(line, "exit") == 0) {
            /* Signal scheduler to terminate after finishing outstanding jobs */
            sem_wait(sem);
            shm->terminate = 1;
            sem_post(sem);

            /* Wait for scheduler to exit */
            waitpid(sched_pid, NULL, 0);

            /* Print summary */
            printf("\nJob Summary (multiples of %d ms):\n", shm->tslice_ms);
            printf("%-25s %-8s %-12s %-8s\n", "Name", "PID", "Completion", "Wait");
            sem_wait(sem);
            for (int i = 0; i < MAX_JOBS; ++i) {
                if (shm->jobs[i].pid == 0) continue;
                int submit = shm->jobs[i].submit_tick;
                int finish = shm->jobs[i].finish_tick;
                int ran = shm->jobs[i].run_slices;
                if (finish == 0) finish = shm->current_tick;
                int comp = finish - submit + 1;
                if (comp < 1) comp = 1;
                int wait = comp - ran;
                if (wait < 0) wait = 0;
                printf("%-25s %-8d %-12d %-8d\n",
                       shm->jobs[i].name, shm->jobs[i].pid, comp, wait);
            }
            sem_post(sem);

            /* cleanup */
            sem_close(sem);
            sem_unlink(SEM_NAME);
            munmap(shm, sizeof(shm_data_t));
            shm_unlink(SHM_NAME);
            printf("Goodbye.\n");
            break;

        } else {
            printf("Unknown command. Use 'submit ./prog' or 'exit'\n");
        }
    }

    return 0;
}

