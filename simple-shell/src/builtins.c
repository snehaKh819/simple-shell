#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include "../include/shell.h"

bool is_builtin(char **argv) {
if (!argv || !argv[0]) return false;
return (
strcmp(argv[0], "cd") == 0 ||
strcmp(argv[0], "pwd") == 0 ||
strcmp(argv[0], "echo") == 0 ||
strcmp(argv[0], "jobs") == 0 ||
strcmp(argv[0], "exit") == 0
);
}

int run_builtin(char **argv) {
if (!argv || !argv[0]) return 0;

// cd
if (strcmp(argv[0], "cd") == 0) {
    char *dir = argv[1];
    if (!dir || strcmp(dir, "~") == 0) {
        dir = getenv("HOME");
        if (!dir) {
                fprintf(stderr, "cd: HOME not set\n");
                return 1;
            }
    }
    if (chdir(dir) != 0) {
        perror("cd");
        return 1;
    }
    return 0;
}

// pwd
if (strcmp(argv[0], "pwd") == 0) {
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        printf("%s\n", cwd);
    } else {
        perror("pwd");
        return 1;
    }
    return 0;
}

// In the echo section of run_builtin function:
if (strcmp(argv[0], "echo") == 0) {
    // Print all arguments except the command itself
    for (int i = 1; argv[i] && argv[i][0] != '\0'; i++) {
        if (i > 1) printf(" ");
        printf("%s", argv[i]);
    }
    printf("\n");
    return 0;
}

// jobs
if (strcmp(argv[0], "jobs") == 0) {
    list_jobs();  // this should show any running jobs
    return 0;
}

// exit
if (strcmp(argv[0], "exit") == 0) {
    return -1;  // signal the shell to exit
}

return 0;


}