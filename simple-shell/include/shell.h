#ifndef SHELL_H
#define SHELL_H
#include <stdbool.h>
#include <sys/types.h>
#define MAX_JOBS 100

typedef struct {
    pid_t pid;
    int active;
    int suspended;
    char command[256];
} Job;

extern Job jobs[MAX_JOBS];

// job management functions

void init_jobs();
void add_job(pid_t pid, const char* command);
void list_jobs();
void cleanup_jobs();
void remove_job(pid_t pid);

// Tokenizer functions
char **tokenize(const char *line);
void free_tokens(char **tokens);
int split_pipeline(char **tokens, char ***commands);
void free_pipeline_commands(char ***commands, int count);

// Builtin command functions
bool is_builtin(char **argv);
int run_builtin(char **argv);

// Command execution function
int execute_command(char **argv);
int execute_pipeline(char ***commands, int num_commands);
void handle_redirection(char **argv);

// Signal handling functions
void setup_signal_handlers();
void set_foreground_pid(pid_t pid);

#endif // SHELL_H

