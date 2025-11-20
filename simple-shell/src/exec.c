#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include "../include/shell.h"

// Function to handle input/output redirection
void handle_redirection(char **argv) {
    int in_fd = -1, out_fd = -1;
    int i=0;

    while(argv[i]) {
        // Output redirection: >
        if (strcmp(argv[i], ">") == 0 && argv[i + 1]) {
            out_fd = open(argv[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0) {
                perror("open");
                _exit(1);
            }
            free(argv[i]);
            free(argv[i + 1]);
            argv[i] = NULL;
            i++;
        }
        // Append redirection: >>
        else if (strcmp(argv[i], ">>") == 0 && argv[i + 1]) {
            out_fd = open(argv[i + 1], O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (out_fd < 0) {
                perror("open");
                _exit(1);
            }
            free(argv[i]);
            free(argv[i + 1]);
            argv[i] = NULL;
            i++;
        }
        // Input redirection: <
        else if (strcmp(argv[i], "<") == 0 && argv[i + 1]) {
            in_fd = open(argv[i + 1], O_RDONLY);
            if (in_fd < 0) {
                perror("open");
                _exit(1);
            }
            free(argv[i]);
            free(argv[i + 1]);
            argv[i] = NULL;
            i++;
        }
        i++;
    }

    // Redirect STDIN
    if (in_fd != -1) {
        dup2(in_fd, STDIN_FILENO);
        close(in_fd);
    }

    // Redirect STDOUT
    if (out_fd != -1) {
        dup2(out_fd, STDOUT_FILENO);
        close(out_fd);
    }
}

int execute_command(char **argv) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return -1;
    }

    if (pid == 0) {
        // Child process: handle redirection, then execute
        setpgid(0, 0);
        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGQUIT, SIG_DFL);
        signal(SIGTERM, SIG_DFL);
        handle_redirection(argv);
        execvp(argv[0], argv);
        perror("execvp");
        _exit(1);
    } else {
        // Parent process: wait for the child to finish
        int status;
        setpgid(pid, pid);
        set_foreground_pid(pid);
        if (waitpid(pid, &status, 0) < 0) {
            perror("waitpid");
            set_foreground_pid(-1);
            return 1;
        }
        set_foreground_pid(-1);
        if (WIFEXITED(status)) {
            return WEXITSTATUS(status);
        }
        if (WIFSIGNALED(status)) {
            return 128 + WTERMSIG(status);
        }
        return 1;
    }

}

int execute_pipeline(char ***commands, int num_commands) {
    int i;
    int in_fd = 0;
    int fd[2];
    pid_t pid;
    pid_t pgid = -1;
    
    for (i = 0; i < num_commands; i++) {
        // Create pipe for all but last command
        if (i < num_commands - 1) {
            if (pipe(fd) < 0) {
                perror("pipe");
                return -1;
            }
        }
        
        pid = fork();
        if (pid < 0) {
            perror("fork");
            return -1;
        }
 if (pid == 0) {
            if (pgid == -1) {
                setpgid(0, 0);
            } else {
                setpgid(0, pgid);
            }
            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            signal(SIGTERM, SIG_DFL);
            // Child process
            if (i > 0) {
                // Not first command - read from previous pipe
                dup2(in_fd, STDIN_FILENO);
                close(in_fd);
            }
            
            if (i < num_commands - 1) {
                // Not last command - write to next pipe
                close(fd[0]);
                dup2(fd[1], STDOUT_FILENO);
                close(fd[1]);
            }
            
            // Execute the command
            handle_redirection(commands[i]);
            execvp(commands[i][0], commands[i]);
            perror("execvp");
            _exit(1);
        }
        else {
            // Parent process
            if (i > 0) {
                close(in_fd);
            }
            if (i < num_commands - 1) {
                close(fd[1]);
                in_fd = fd[0];
            }
            if (pgid == -1) {
                pgid = pid;
                setpgid(pid, pid);
                set_foreground_pid(pgid);
            } else {
                setpgid(pid, pgid);
            }
        }
    }
     int status;
    for (i = 0; i < num_commands; i++) {
        if (wait(&status) < 0) {
            perror("wait");
            status = 1;
        }
    }
    set_foreground_pid(-1);

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return 1;
}

// Add this function to exec.c
int setup_redirection(char **argv) {
    int in_fd = -1, out_fd = -1;
    int i = 0;

    while (argv[i]) {
        // Output redirection: >
        if (strcmp(argv[i], ">") == 0 && argv[i + 1]) {
            out_fd = open(argv[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0) {
                perror("open");
                return -1;
            }
            dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
            argv[i] = NULL;
            i++;
        }
        // Append redirection: >>
        else if (strcmp(argv[i], ">>") == 0 && argv[i + 1]) {
            out_fd = open(argv[i + 1], O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (out_fd < 0) {
                perror("open");
                return -1;
            }
            dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
            argv[i] = NULL;
            i++;
        }
        // Input redirection: <
        else if (strcmp(argv[i], "<") == 0 && argv[i + 1]) {
            in_fd = open(argv[i + 1], O_RDONLY);
            if (in_fd < 0) {
                perror("open");
                return -1;
            }
            dup2(in_fd, STDIN_FILENO);
            close(in_fd);
            argv[i] = NULL;
            i++;
        }
        i++;
    }
    return 0;
}