#include "proc.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

void strvec_init(StrVec *v) {
    v->items = NULL;
    v->len = 0U;
    v->cap = 0U;
}

void strvec_free(StrVec *v) {
    if (v == NULL) {
        return;
    }
    for (size_t i = 0; i < v->len; i++) {
        free(v->items[i]);
    }
    free(v->items);
    strvec_init(v);
}

int strvec_push(StrVec *v, const char *s) {
    char *copy;

    /* Keep one slot spare for the NULL terminator. */
    if (v->len + 2U > v->cap) {
        size_t new_cap = v->cap == 0U ? 8U : v->cap * 2U;
        char **grown = realloc(v->items, new_cap * sizeof(char *));
        if (grown == NULL) {
            return -1;
        }
        v->items = grown;
        v->cap = new_cap;
    }

    copy = strdup(s);
    if (copy == NULL) {
        return -1;
    }

    v->items[v->len++] = copy;
    v->items[v->len] = NULL;
    return 0;
}

int strvec_push_many(StrVec *v, const char *const *items, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (strvec_push(v, items[i]) != 0) {
            return -1;
        }
    }
    return 0;
}

int strvec_extend(StrVec *v, const StrVec *other) {
    return strvec_push_many(v, (const char *const *)other->items, other->len);
}

bool strvec_contains(const StrVec *v, const char *s) {
    for (size_t i = 0; i < v->len; i++) {
        if (strcmp(v->items[i], s) == 0) {
            return true;
        }
    }
    return false;
}

static int wait_child(pid_t pid) {
    int status;

    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return -1;
        }
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return -1;
}

/* In the child: point fd at /dev/null. */
static void redirect_null(int fd) {
    int null_fd = open("/dev/null", O_WRONLY);
    if (null_fd >= 0) {
        dup2(null_fd, fd);
        close(null_fd);
    }
}

static int run(char *const argv[], bool quiet) {
    pid_t pid;

    if (argv == NULL || argv[0] == NULL) {
        return -1;
    }

    fflush(NULL);
    pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }

    if (pid == 0) {
        if (quiet) {
            redirect_null(STDOUT_FILENO);
            redirect_null(STDERR_FILENO);
        }
        execvp(argv[0], argv);
        if (!quiet) {
            fprintf(stderr, "Failed to run '%s': %s\n", argv[0], strerror(errno));
        }
        _exit(127);
    }

    return wait_child(pid);
}

int proc_run(char *const argv[]) {
    return run(argv, false);
}

int proc_run_quiet(char *const argv[]) {
    return run(argv, true);
}

char *proc_capture(char *const argv[], bool quiet_stderr, int *status) {
    int fds[2];
    pid_t pid;
    char *buf = NULL;
    size_t len = 0U;
    size_t cap = 0U;

    if (status != NULL) {
        *status = -1;
    }
    if (argv == NULL || argv[0] == NULL || pipe(fds) != 0) {
        return NULL;
    }

    fflush(NULL);
    pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return NULL;
    }

    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        if (quiet_stderr) {
            redirect_null(STDERR_FILENO);
        }
        execvp(argv[0], argv);
        _exit(127);
    }

    close(fds[1]);
    for (;;) {
        ssize_t n;

        if (len + 1024U + 1U > cap) {
            size_t new_cap = cap == 0U ? 4096U : cap * 2U;
            char *grown = realloc(buf, new_cap);
            if (grown == NULL) {
                free(buf);
                buf = NULL;
                break;
            }
            buf = grown;
            cap = new_cap;
        }

        n = read(fds[0], buf + len, cap - len - 1U);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            break;
        }
        len += (size_t)n;
    }
    close(fds[0]);

    {
        int rc = wait_child(pid);
        if (status != NULL) {
            *status = rc;
        }
    }

    if (buf != NULL) {
        buf[len] = '\0';
    }
    return buf;
}

char *shell_quote(const char *s) {
    size_t extra = 0U;
    size_t len = strlen(s);
    char *out;
    char *p;

    for (size_t i = 0; i < len; i++) {
        if (s[i] == '\'') {
            extra += 3U; /* ' becomes '\'' */
        }
    }

    out = malloc(len + extra + 3U);
    if (out == NULL) {
        return NULL;
    }

    p = out;
    *p++ = '\'';
    for (size_t i = 0; i < len; i++) {
        if (s[i] == '\'') {
            memcpy(p, "'\\''", 4U);
            p += 4;
        } else {
            *p++ = s[i];
        }
    }
    *p++ = '\'';
    *p = '\0';
    return out;
}

char *shell_join(const StrVec *v) {
    char *out = strdup("");

    for (size_t i = 0; out != NULL && i < v->len; i++) {
        char *quoted = shell_quote(v->items[i]);
        char *joined;

        if (quoted == NULL) {
            free(out);
            return NULL;
        }

        joined = malloc(strlen(out) + strlen(quoted) + 2U);
        if (joined != NULL) {
            sprintf(joined, "%s%s%s", out, i == 0 ? "" : " ", quoted);
        }
        free(quoted);
        free(out);
        out = joined;
    }

    return out;
}
