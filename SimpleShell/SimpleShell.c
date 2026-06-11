#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <time.h>
#include <signal.h>
#include <errno.h>

#define maxhistory 1000
#define mexsegment 128   // max segments in a pipeline

struct HistoryEntry {
    char *command;
    pid_t pid;               // pid of first child in pipeline (or single command)
    struct timeval start;
    double duration;
};

static struct HistoryEntry history[maxhistory];
static int history_count = 0;

void sigint_handler(int signo) {
    (void)signo;
    printf("\n");
    exit(0); // triggers atexit handler
}

void print_history_commands(void) {
    for (int i = 0; i < history_count; ++i) {
        printf("%d: %s\n", i + 1, history[i].command);
    }
}

void print_history_details(void) {
    if (history_count == 0) return;
    printf("\nCommand Exec Info:\n");
    printf("%-8s %-20s %-10s\n", "PID", "Start-time", "Duration");
    for (int i = 0; i < history_count; ++i) {

        time_t sec = history[i].start.tv_sec;
        struct tm *tm_info = localtime(&sec);
        
        char timebuf[20];
        if (tm_info)
            strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tm_info);
        else
            strncpy(timebuf, "unknown", sizeof(timebuf));
        printf("%-8d %-20s %-10.6f\n",
               (int)history[i].pid,
               timebuf,
               history[i].duration);
    }
}

// Split a mutable string 'line' into tokens separated by whitespace.

// Caller must free the returned array (but not the token strings themselves).
char **split_whitespace(char *line) {
    int bufsize = 64;
    int position = 0;
    char **tokens = malloc(bufsize * sizeof(char*));
    if (!tokens) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    char *tok = strtok(line, " \t\r\n");
    while (tok != NULL) {
        tokens[position++] = tok;
        if (position >= bufsize) {
            bufsize *= 2;
            char **tmp = realloc(tokens, bufsize * sizeof(char*));
            if (!tmp) {
                perror("realloc");
                free(tokens);
                exit(EXIT_FAILURE);
            }
            tokens = tmp;
        }
        tok = strtok(NULL, " \t\r\n");
    }
    tokens[position] = NULL;
    return tokens;
}

// Execute single command (no pipeline). Waits for the child and returns its pid.
pid_t execute_command(char **args) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }
    if (pid == 0) {
        execvp(args[0], args);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
    }
    return pid;
}


pid_t execute_pipeline(char ***cmds, int n) {
    if (n <= 0) return -1;

    int *pipefds = NULL;
    if (n > 1) {
        pipefds = malloc(sizeof(int) * 2 * (n - 1));
        if (!pipefds) {
            perror("malloc pipefds");
            return -1;
        }
        for (int i = 0; i < n - 1; ++i) {
            if (pipe(pipefds + i*2) == -1) {
                perror("pipe");
                free(pipefds);
                return -1;
            }
        }
    }

    pid_t *pids = malloc(sizeof(pid_t) * n);
    if (!pids) {
        perror("malloc pids");
        if (pipefds) free(pipefds);
        return -1;
    }

    pid_t first_pid = -1;

    for (int i = 0; i < n; ++i) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            // cleanup: parent should close fds
            for (int k = 0; k < 2*(n-1); ++k) if (pipefds) close(pipefds[k]);
            free(pipefds);
            free(pids);
            return -1;
        }

        if (pid == 0) {
            // CHILD
            // if not first, connect read end of previous pipe to stdin
            if (i > 0) {
                if (dup2(pipefds[(i-1)*2], STDIN_FILENO) == -1) {
                    perror("dup2 stdin");
                    _exit(EXIT_FAILURE);
                }
            }
            // if not last, connect stdout to write end of current pipe
            if (i < n - 1) {
                if (dup2(pipefds[i*2 + 1], STDOUT_FILENO) == -1) {
                    perror("dup2 stdout");
                    _exit(EXIT_FAILURE);
                }
            }
            // Close all pipe fds in child
            if (pipefds) {
                for (int k = 0; k < 2*(n-1); ++k) close(pipefds[k]);
            }
            // Exec the command
            execvp(cmds[i][0], cmds[i]);
            perror("execvp");
            _exit(EXIT_FAILURE);
        } else {
            // PARENT
            pids[i] = pid;
            if (first_pid == -1) first_pid = pid;
        }
    }

    // parent closes all pipe fds
    if (pipefds) {
        for (int k = 0; k < 2*(n-1); ++k) close(pipefds[k]);
        free(pipefds);
    }

    // wait for all children (use waitpid to avoid reaping unrelated children)
    for (int i = 0; i < n; ++i) {
        int st;
        if (waitpid(pids[i], &st, 0) < 0) {
            perror("waitpid");
        }
    }
    free(pids);
    return first_pid;
}
int main(void) {
    signal(SIGINT, sigint_handler);
    atexit(print_history_details);

    char line[4096];

    while (1) {
        printf("SimpleShell> ");
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) break;

        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '\0') continue;

        if (strcmp(line, "exit") == 0) break;
        if (strcmp(line, "history") == 0) {
            print_history_commands();
            continue;
        }

        // Keep original line for history
        char *line_copy_for_history = strdup(line);
        if (!line_copy_for_history) {
            perror("strdup");
            continue;
        }

        // Split into pipeline segments by '|'
        char *line_dup = strdup(line);
        if (!line_dup) {
            perror("strdup");
            free(line_copy_for_history);
            continue;
        }

        char *segments[mexsegment];
        int num_cmds = 0;
        char *seg = strtok(line_dup, "|");
        while (seg != NULL && num_cmds < mexsegment) {
            // trim leading
            while (*seg == ' ' || *seg == '\t') seg++;
            // trim trailing
            char *end = seg + strlen(seg) - 1;
            while (end > seg && (*end == ' ' || *end == '\t')) { *end = '\0'; end--; }
            segments[num_cmds++] = strdup(seg); // store a copy for safe tokenization
            seg = strtok(NULL, "|");
        }
        free(line_dup);

        if (num_cmds == 0) {
            free(line_copy_for_history);
            continue;
        }

        // Build argv arrays for each segment
        char **cmd_args[mexsegment];
        for (int i = 0; i < num_cmds; ++i) {
            cmd_args[i] = split_whitespace(segments[i]);
            if (cmd_args[i] == NULL) cmd_args[i] = malloc(sizeof(char*)); // safeguard
        }

        struct timeval tstart, tend;
        gettimeofday(&tstart, NULL);

        pid_t recorded_pid = -1;
        if (num_cmds == 1) {
            recorded_pid = execute_command(cmd_args[0]);
        } else {
            // prepare array of char** pointers for execute_pipeline
            char **cmds = malloc(sizeof(char*) * num_cmds);
            if (!cmds) {
                perror("malloc cmds");
            } else {
                for (int i = 0; i < num_cmds; ++i) cmds[i] = cmd_args[i];
                recorded_pid = execute_pipeline(cmds, num_cmds);
                free(cmds);
            }
        }

        gettimeofday(&tend, NULL);
        double duration = (tend.tv_sec - tstart.tv_sec) + (tend.tv_usec - tstart.tv_usec) / 1e6;

        // record history
        if (history_count < maxhistory) {
            history[history_count].command = line_copy_for_history; // take ownership
            history[history_count].pid = recorded_pid;
            history[history_count].start = tstart;
            history[history_count].duration = duration;
            history_count++;
        } else {
            free(line_copy_for_history);
        }

        // free allocations for segments and argv arrays
        for (int i = 0; i < num_cmds; ++i) {
            free(segments[i]);          // strdup'ed segment
            free(cmd_args[i]);          // tokens array allocated by split_whitespace
        }
    }

    return 0;
}

