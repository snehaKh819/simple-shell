#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string.h>
#include "../include/shell.h"

Job jobs[MAX_JOBS];

void init_jobs() {
    for (int i = 0; i < MAX_JOBS; i++) {
        jobs[i].active = 0;
        jobs[i].pid = -1;
        jobs[i].command[0] = '\0';
    }
}

void add_job(pid_t pid, const char* command) {
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            jobs[i].pid = pid;
            jobs[i].active = 1;
            strncpy(jobs[i].command, command, sizeof(jobs[i].command) - 1);
            jobs[i].command[sizeof(jobs[i].command) - 1] = '\0';
            printf("[%d] %d %s\n", i + 1, pid, command);
            return;
        }
    }
}

void list_jobs() {
    cleanup_jobs();
    int job_count = 0;
    
    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active) {
            const char *status = jobs[i].suspended ? "Stopped" : "Running";
            printf("[%d] %s %d %s\n", i + 1, status, jobs[i].pid, jobs[i].command);
            job_count++;
        }
    }
    
    if (job_count == 0) {
        printf("No background jobs running.\n");
    }
}

void cleanup_jobs() {
    int status;
    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active) {
            pid_t result = waitpid(jobs[i].pid, &status, WNOHANG);
            if (result > 0) {
                printf("[%d] Done %s\n", i + 1, jobs[i].command);
                jobs[i].active = 0;
            } else if (result < 0) {
                // Process doesn't exist anymore
                jobs[i].active = 0;
            }
        }
    }
}

void remove_job(pid_t pid) {
    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].active && jobs[i].pid == pid) {
            jobs[i].active = 0;
            return;
        }
    }
}