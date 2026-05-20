#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <errno.h>

#define MAX_LINE 1024
#define MAX_ARGS 100
#define MAX_FILE 256

static char *strip_quotes(char *token) {
    size_t len;

    if (token == NULL) {
        return NULL;
    }

    len = strlen(token);
    if (len >= 2 && (token[0] == '\'' || token[0] == '"') && token[len - 1] == token[0]) {
        token[len - 1] = '\0';
        return token + 1;
    }

    return token;
}

static void reset_command(char **args, char **pipe_args, int *in_redir, int *out_redir,
                          int *is_bg, int *is_pipe, char *in_file, char *out_file) {
    memset(args, 0, sizeof(char *) * MAX_ARGS);
    memset(pipe_args, 0, sizeof(char *) * MAX_ARGS);
    *in_redir = 0;
    *out_redir = 0;
    *is_bg = 0;
    *is_pipe = 0;
    in_file[0] = '\0';
    out_file[0] = '\0';
}

static int parse(char *line, char **args, int *in_redir, char *in_file,
                 int *out_redir, char *out_file, int *is_bg,
                 int *is_pipe, char **pipe_args) {
    int i = 0;
    int j = 0;
    int piping = 0;
    char *token = strtok(line, " \t\n");

    while (token != NULL) {
        if (strcmp(token, "<") == 0) {
            token = strtok(NULL, " \t\n");
            if (token == NULL) {
                fprintf(stderr, "syntax error: missing input file after '<'\n");
                return -1;
            }
            *in_redir = 1;
            snprintf(in_file, MAX_FILE, "%s", strip_quotes(token));
        } else if (strcmp(token, ">") == 0) {
            token = strtok(NULL, " \t\n");
            if (token == NULL) {
                fprintf(stderr, "syntax error: missing output file after '>'\n");
                return -1;
            }
            *out_redir = 1;
            snprintf(out_file, MAX_FILE, "%s", strip_quotes(token));
        } else if (strcmp(token, "&") == 0) {
            *is_bg = 1;
        } else if (strcmp(token, "|") == 0) {
            if (i == 0) {
                fprintf(stderr, "syntax error: missing command before pipe\n");
                return -1;
            }
            piping = 1;
            *is_pipe = 1;
        } else {
            if (!piping) {
                if (i >= MAX_ARGS - 1) {
                    fprintf(stderr, "error: too many arguments\n");
                    return -1;
                }
                args[i++] = strip_quotes(token);
            } else {
                if (j >= MAX_ARGS - 1) {
                    fprintf(stderr, "error: too many pipe arguments\n");
                    return -1;
                }
                pipe_args[j++] = strip_quotes(token);
            }
        }
        token = strtok(NULL, " \t\n");
    }

    args[i] = NULL;
    pipe_args[j] = NULL;

    if (*is_pipe && pipe_args[0] == NULL) {
        fprintf(stderr, "syntax error: missing command after pipe\n");
        return -1;
    }

    return 0;
}

static void apply_input_redirection(const char *in_file) {
    int fd = open(in_file, O_RDONLY);
    if (fd < 0) {
        perror("open input file");
        exit(EXIT_FAILURE);
    }
    if (dup2(fd, STDIN_FILENO) < 0) {
        perror("dup2 input");
        close(fd);
        exit(EXIT_FAILURE);
    }
    close(fd);
}

static void apply_output_redirection(const char *out_file) {
    int fd = open(out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("open output file");
        exit(EXIT_FAILURE);
    }
    if (dup2(fd, STDOUT_FILENO) < 0) {
        perror("dup2 output");
        close(fd);
        exit(EXIT_FAILURE);
    }
    close(fd);
}

static void run_command(char **args, int in_redir, char *in_file,
                        int out_redir, char *out_file, int is_bg) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        if (in_redir) {
            apply_input_redirection(in_file);
        }
        if (out_redir) {
            apply_output_redirection(out_file);
        }
        execvp(args[0], args);
        perror("execvp");
        exit(EXIT_FAILURE);
    }

    if (!is_bg) {
        waitpid(pid, NULL, 0);
    } else {
        printf("[background pid %d]\n", pid);
    }
}

static void run_pipe(char **args1, char **args2, int in_redir, char *in_file,
                     int out_redir, char *out_file, int is_bg) {
    int pipefd[2];
    pid_t pid1;
    pid_t pid2;

    if (pipe(pipefd) < 0) {
        perror("pipe");
        return;
    }

    pid1 = fork();
    if (pid1 < 0) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (pid1 == 0) {
        if (in_redir) {
            apply_input_redirection(in_file);
        }
        if (dup2(pipefd[1], STDOUT_FILENO) < 0) {
            perror("dup2 pipe write");
            exit(EXIT_FAILURE);
        }
        close(pipefd[0]);
        close(pipefd[1]);
        execvp(args1[0], args1);
        perror("execvp first command");
        exit(EXIT_FAILURE);
    }

    pid2 = fork();
    if (pid2 < 0) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        waitpid(pid1, NULL, 0);
        return;
    }

    if (pid2 == 0) {
        if (out_redir) {
            apply_output_redirection(out_file);
        }
        if (dup2(pipefd[0], STDIN_FILENO) < 0) {
            perror("dup2 pipe read");
            exit(EXIT_FAILURE);
        }
        close(pipefd[1]);
        close(pipefd[0]);
        execvp(args2[0], args2);
        perror("execvp second command");
        exit(EXIT_FAILURE);
    }

    close(pipefd[0]);
    close(pipefd[1]);

    if (!is_bg) {
        waitpid(pid1, NULL, 0);
        waitpid(pid2, NULL, 0);
    } else {
        printf("[background pids %d %d]\n", pid1, pid2);
    }
}

int main(void) {
    char line[MAX_LINE];
    char *args[MAX_ARGS];
    char *pipe_args[MAX_ARGS];
    int in_redir;
    int out_redir;
    int is_bg;
    int is_pipe;
    char in_file[MAX_FILE];
    char out_file[MAX_FILE];

    while (1) {
        while (waitpid(-1, NULL, WNOHANG) > 0) {
        }

        printf("mini-shell> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }

        reset_command(args, pipe_args, &in_redir, &out_redir, &is_bg, &is_pipe, in_file, out_file);

        if (parse(line, args, &in_redir, in_file, &out_redir, out_file, &is_bg, &is_pipe, pipe_args) != 0) {
            continue;
        }

        if (args[0] == NULL) {
            continue;
        }

        if (strcmp(args[0], "exit") == 0) {
            break;
        }

        if (strcmp(args[0], "cd") == 0) {
            const char *target = args[1] ? args[1] : getenv("HOME");
            if (target == NULL) {
                target = "/";
            }
            if (chdir(target) != 0) {
                perror("cd");
            }
            continue;
        }

        if (is_pipe) {
            run_pipe(args, pipe_args, in_redir, in_file, out_redir, out_file, is_bg);
        } else {
            run_command(args, in_redir, in_file, out_redir, out_file, is_bg);
        }
    }

    return 0;
}
