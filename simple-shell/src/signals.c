#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "../include/shell.h"

static pid_t foreground_pid = -1;

void set_foreground_pid(pid_t pid) {
    foreground_pid = pid;
}

void sigint_handler(int sig) {
    (void)sig;
    if (foreground_pid > 0) {
        kill(-foreground_pid, SIGINT);
    } else {
        printf("\n");
    }
    fflush(stdout);
}

void sigtstp_handler(int sig) {
    (void)sig;
    if (foreground_pid > 0) {
        printf("\n");
        kill(-foreground_pid, SIGTSTP);
    }
    fflush(stdout);
}

void sigchld_handler(int sig) {
    (void)sig;
    int status;
    pid_t pid;
    
    // Clean up any finished child processes
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        remove_job(pid);
        if (pid == foreground_pid) {
            foreground_pid = -1;
        }
    }
}

void setup_signal_handlers() {
    struct sigaction sa_int, sa_chld, sa_tstp;
    
    // Setup SIGINT handler (Ctrl+C)
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa_int, NULL);
    
    // Setup SIGTSTP handler (Ctrl+Z)
    sa_tstp.sa_handler = sigtstp_handler;
    sigemptyset(&sa_tstp.sa_mask);
    sa_tstp.sa_flags = SA_RESTART;
    sigaction(SIGTSTP, &sa_tstp, NULL);
    
    // Setup SIGCHLD handler
    sa_chld.sa_handler = sigchld_handler;
    sigemptyset(&sa_chld.sa_mask);
    sa_chld.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa_chld, NULL);
}