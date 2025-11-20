#include "../include/shell.h"
#include <ctype.h>
#include <limits.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define READY_MARKER "__SHELL_READY__"

static int process_command_line(const char *input, int interactive);
static char* expand_variables(const char *input);
static void append_str(char **buffer, size_t *length, size_t *capacity, const char *value);
static void append_char(char **buffer, size_t *length, size_t *capacity, char value);
static int last_exit_status = 0;

// Helper function for formatted prompt
char* format_prompt() {
    static char prompt[PATH_MAX + 50];
    char cwd[PATH_MAX];
    char hostname[256];
    char username[256];
    
    // Get current working directory
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        strcpy(cwd, "?");
    }
    
    // Get username
    if (getlogin_r(username, sizeof(username)) != 0) {
        strcpy(username, "user");
    }
    
    // Get hostname
    if (gethostname(hostname, sizeof(hostname)) != 0) {
        strcpy(hostname, "host");
    }
    
    // Truncate long directory paths, show only last 2 components
    char *short_cwd = cwd;
    char *last_slash = strrchr(cwd, '/');
    if (last_slash != NULL) {
        char *second_last_slash = strrchr(cwd, '/');
        if (second_last_slash != last_slash && second_last_slash != NULL) {
            short_cwd = second_last_slash + 1;
        } else {
            short_cwd = last_slash + 1;
        }
    }
    
    snprintf(prompt, sizeof(prompt), "\033[1;32m%s@%s\033[0m:\033[1;34m%s\033[0m$ ", 
             username, hostname, short_cwd);
    return prompt;
}

int main(int argc, char *argv[]) {
    init_jobs();
    setup_signal_handlers();
    using_history();

    int interactive = isatty(STDIN_FILENO);

    if (argc > 1 && strcmp(argv[1], "-c") == 0) {
        if (argc < 3) {
            fprintf(stderr, "shell: missing command for -c\n");
            cleanup_jobs();
            return 1;
        }

        size_t total = 0;
        for (int i = 2; i < argc; i++) {
            total += strlen(argv[i]) + 1;
        }

        char *command = malloc(total + 1);
        if (!command) {
            perror("malloc");
            cleanup_jobs();
            return 1;
        }

        command[0] = '\0';
        for (int i = 2; i < argc; i++) {
            strcat(command, argv[i]);
            if (i < argc - 1) {
                strcat(command, " ");
            }
        }

        process_command_line(command, 0);
        free(command);
        cleanup_jobs();
        return 0;
    }

    if (!interactive) {
        char buffer[4096];

        printf("%s\n", READY_MARKER);
        fflush(stdout);

        while (fgets(buffer, sizeof(buffer), stdin)) {
            size_t len = strlen(buffer);
            while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
                buffer[--len] = '\0';
            }

            if (len == 0) {
                printf("%s\n", READY_MARKER);
                fflush(stdout);
                continue;
            }

        int keep_running = process_command_line(buffer, 0);

        printf("__STATUS__:%d\n", last_exit_status);
        fflush(stdout);
        printf("%s\n", READY_MARKER);
        fflush(stdout);
        if (!keep_running) {
            break;
        }
        }

        cleanup_jobs();
        return 0;
    }

    while (1) {
        char *line = readline(format_prompt());
        if (!line) {
            printf("\n");
            break;
        }

        if (strlen(line) == 0) {
            free(line);
            continue;
        }

        int keep_running = process_command_line(line, 1);
        free(line);

        if (!keep_running) {
            break;
        }
    }

    cleanup_jobs();
    return 0;
}

static int process_command_line(const char *input, int interactive) {
    if (!input) {
        return 1;
    }

    char *line = strdup(input);
    if (!line) {
        perror("strdup");
        return 1;
    }

    char *trim = line;
    while (*trim && isspace((unsigned char)*trim)) {
        trim++;
    }

    if (*trim == '\0') {
        free(line);
        return 1;
    }

    add_history(trim);

    if (strcmp(trim, "exit") == 0) {
        free(line);
        return 0;
    }

    if (strcmp(trim, "history") == 0) {
        HIST_ENTRY **hist_list = history_list();
        if (hist_list) {
            for (int i = 0; hist_list[i]; i++) {
                printf("%d: %s\n", i + 1, hist_list[i]->line);
            }
        }
        last_exit_status = 0;
        free(line);
        return 1;
    }

    char *expanded = expand_variables(trim);
    const char *command_text = expanded ? expanded : trim;

    char **tokens = tokenize(command_text);
    if (!tokens) {
        last_exit_status = 1;
        free(expanded);
        free(line);
        return 1;
    }

    int keep_running = 1;
    int command_status = 0;

    int has_pipeline = 0;
    for (int i = 0; tokens[i]; i++) {
        if (strcmp(tokens[i], "|") == 0) {
            has_pipeline = 1;
            break;
        }
    }

    if (has_pipeline) {
        char ***commands = malloc(MAX_JOBS * sizeof(char **));
        if (!commands) {
            perror("malloc");
            free_tokens(tokens);
            free(line);
            return keep_running;
        }

        int num_commands = split_pipeline(tokens, commands);

        if (num_commands > 1) {
            command_status = execute_pipeline(commands, num_commands);
            free_pipeline_commands(commands, num_commands);
        } else {
            fprintf(stderr, "Invalid pipeline\n");
            command_status = 1;
        }
        free(commands);
    } else {
        int background = 0;
        int i = 0;
        while (tokens[i]) i++;

        if (i > 0 && strcmp(tokens[i - 1], "&") == 0) {
            background = 1;
            free(tokens[i - 1]);
            tokens[i - 1] = NULL;
        }

        if (is_builtin(tokens)) {
            int has_redirection = 0;
            for (int j = 0; tokens[j]; j++) {
                if (strcmp(tokens[j], ">") == 0 || strcmp(tokens[j], ">>") == 0 || 
                    strcmp(tokens[j], "<") == 0) {
                    has_redirection = 1;
                    break;
                }
            }

            if (has_redirection && strcmp(tokens[0], "echo") == 0) {
                command_status = execute_command(tokens);
            } else {
                int saved_stdout = dup(STDOUT_FILENO);
                int saved_stdin = dup(STDIN_FILENO);

                handle_redirection(tokens);

                int status = run_builtin(tokens);
                command_status = status < 0 ? 0 : status;

                fflush(stdout);
                dup2(saved_stdout, STDOUT_FILENO);
                dup2(saved_stdin, STDIN_FILENO);
                close(saved_stdout);
                close(saved_stdin);

                if (status < 0) {
                    keep_running = 0;
                }
            }
        } else {
            if (background) {
                pid_t pid = fork();
                if (pid < 0) {
                    perror("fork");
                    command_status = 1;
                } else if (pid == 0) {
                    setpgid(0, 0);
                    handle_redirection(tokens);
                    execvp(tokens[0], tokens);
                    perror("execvp");
                    _exit(1);
                } else {
                    add_job(pid, trim);
                    command_status = 0;
                }
            } else {
                command_status = execute_command(tokens);
            }
        }
    }

    free_tokens(tokens);
    free(expanded);
    free(line);
    last_exit_status = command_status;
    return keep_running;
}

static void append_str(char **buffer, size_t *length, size_t *capacity, const char *value) {
    if (!value) {
        return;
    }
    size_t add_len = strlen(value);
    size_t needed = *length + add_len + 1;
    if (needed > *capacity) {
        while (*capacity < needed) {
            *capacity *= 2;
        }
        char *tmp = realloc(*buffer, *capacity);
        if (!tmp) {
            return;
        }
        *buffer = tmp;
    }
    memcpy(*buffer + *length, value, add_len);
    *length += add_len;
    (*buffer)[*length] = '\0';
}

static void append_char(char **buffer, size_t *length, size_t *capacity, char value) {
    size_t needed = *length + 2;
    if (needed > *capacity) {
        while (*capacity < needed) {
            *capacity *= 2;
        }
        char *tmp = realloc(*buffer, *capacity);
        if (!tmp) {
            return;
        }
        *buffer = tmp;
    }
    (*buffer)[(*length)++] = value;
    (*buffer)[*length] = '\0';
}

static char* expand_variables(const char *input) {
    if (!input) {
        return NULL;
    }

    size_t capacity = strlen(input) * 2 + 32;
    if (capacity < 64) {
        capacity = 64;
    }
    char *output = malloc(capacity);
    if (!output) {
        return NULL;
    }
    size_t length = 0;
    output[0] = '\0';

    for (size_t i = 0; input[i] != '\0';) {
        if (input[i] == '~' && (i == 0 || isspace((unsigned char)input[i - 1]))) {
            const char *home = getenv("HOME");
            if (home) {
                append_str(&output, &length, &capacity, home);
                i++;
                continue;
            }
        }

        if (input[i] == '$') {
            size_t start = i + 1;
            size_t end = start;
            int has_braces = 0;

            if (input[start] == '{') {
                has_braces = 1;
                start++;
                end = start;
                while (input[end] != '\0' && input[end] != '}') {
                    end++;
                }
                if (input[end] == '}') {
                    size_t name_len = end - start;
                    if (name_len > 0) {
                        char name[256];
                        if (name_len >= sizeof(name)) {
                            name_len = sizeof(name) - 1;
                        }
                        memcpy(name, input + start, name_len);
                        name[name_len] = '\0';
                        const char *value = getenv(name);
                        if (value) {
                            append_str(&output, &length, &capacity, value);
                        }
                    }
                    i = end + 1;
                    continue;
                } else {
                    // unmatched brace, treat as literal
                    append_char(&output, &length, &capacity, input[i]);
                    i++;
                    continue;
                }
            } else {
                while (input[end] != '\0' &&
                       (isalnum((unsigned char)input[end]) || input[end] == '_')) {
                    end++;
                }
                if (end > start) {
                    size_t name_len = end - start;
                    char name[256];
                    if (name_len >= sizeof(name)) {
                        name_len = sizeof(name) - 1;
                    }
                    memcpy(name, input + start, name_len);
                    name[name_len] = '\0';
                    const char *value = getenv(name);
                    if (value) {
                        append_str(&output, &length, &capacity, value);
                    }
                    i = end;
                    continue;
                }
            }
        }

        append_char(&output, &length, &capacity, input[i]);
        i++;
    }

    return output;
}