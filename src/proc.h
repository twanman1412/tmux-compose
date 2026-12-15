#ifndef SRC_PROC_H_
#define SRC_PROC_H_

#include <stdbool.h>
#include <stddef.h>

/* A growable, always NULL-terminated array of owned strings, usable as argv. */
typedef struct {
    char **items;
    size_t len;
    size_t cap;
} StrVec;

void strvec_init(StrVec *v);
void strvec_free(StrVec *v);
int strvec_push(StrVec *v, const char *s);
int strvec_push_many(StrVec *v, const char *const *items, size_t count);
int strvec_extend(StrVec *v, const StrVec *other);
bool strvec_contains(const StrVec *v, const char *s);

/* Run argv and wait. Returns the exit status (128+signal if killed), or -1 if it could not run. */
int proc_run(char *const argv[]);

/* Like proc_run, but with stdout and stderr discarded. */
int proc_run_quiet(char *const argv[]);

/* Run argv and return its stdout as a malloc'd string (NULL on failure).
 * stderr is discarded when quiet_stderr is set. *status receives the exit status. */
char *proc_capture(char *const argv[], bool quiet_stderr, int *status);

/* Quote s for POSIX sh using single quotes. Returns a malloc'd string. */
char *shell_quote(const char *s);

/* Join argv into one sh-quoted command line. Returns a malloc'd string. */
char *shell_join(const StrVec *v);

#endif  // SRC_PROC_H_
