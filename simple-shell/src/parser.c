#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/shell.h"

// Enhanced tokenizer that handles >, >>, <, and | properly
char **tokenize(const char *line) {
    if (!line) return NULL;

    size_t size = 8;
    char **tokens = malloc(size * sizeof(char *));
    if (!tokens) return NULL;

    size_t i = 0;
    const char *p = line;
    while (*p) {
        // Skip whitespace
        while (*p == ' ' || *p == '\t' || *p == '\n') p++;

        if (*p == '\0') break;

        // Handle special symbols
        if (*p == '>') {
            if (*(p + 1) == '>') {
                tokens[i++] = strdup(">>");
                p += 2;
            } else {
                tokens[i++] = strdup(">");
                p++;
            }
        } else if (*p == '<') {
            tokens[i++] = strdup("<");
            p++;
        } else if (*p == '|') {
            tokens[i++] = strdup("|");
            p++;
        } else if (*p == '&') {
            tokens[i++] = strdup("&");
            p++;
        } else {
            // Handle regular word
            const char *start = p;
            while (*p && *p != ' ' && *p != '\t' && *p != '\n' && 
                   *p != '>' && *p != '<' && *p != '|' && *p != '&')
                p++;
            size_t len = p - start;
            char *word = malloc(len + 1);
            strncpy(word, start, len);
            word[len] = '\0';
            tokens[i++] = word;
        }

        // Resize token array if needed
        if (i >= size - 1) {
            size *= 2;
            tokens = realloc(tokens, size * sizeof(char *));
        }
    }

    tokens[i] = NULL;
    return tokens;
}

// Function to split commands by pipeline
int split_pipeline(char **tokens, char ***commands) {
    int cmd_count = 0;
    int start = 0;
    int i, j;
    
    for (i = 0; tokens[i] != NULL; i++) {
        if (strcmp(tokens[i], "|") == 0) {
            // Allocate space for command array
            commands[cmd_count] = malloc((i - start + 1) * sizeof(char *));
            
            // Copy command tokens
            for (j = start; j < i; j++) {
                commands[cmd_count][j - start] = strdup(tokens[j]);
            }
            commands[cmd_count][i - start] = NULL;
            cmd_count++;
            start = i + 1;
        }
    }
    
    // Add the last command
    if (tokens[start] != NULL) {
        i = start;
        while (tokens[i] != NULL) i++;
        
        commands[cmd_count] = malloc((i - start + 1) * sizeof(char *));
        for (j = start; j < i; j++) {
            commands[cmd_count][j - start] = strdup(tokens[j]);
        }
        commands[cmd_count][i - start] = NULL;
        cmd_count++;
    }
    
    return cmd_count;
}

void free_pipeline_commands(char ***commands, int count) {
    for (int i = 0; i < count; i++) {
        for (int j = 0; commands[i][j] != NULL; j++) {
            free(commands[i][j]);
        }
        free(commands[i]);
    }
}

void free_tokens(char **tokens) {
    if (!tokens) return;
    for (size_t i = 0; tokens[i]; i++) {
        free(tokens[i]);
    }
    free(tokens);
}