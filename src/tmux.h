#ifndef SRC_TMUX_H_
#define SRC_TMUX_H_

#include <stdbool.h>

#include "proc.h"

/* Window roles, stored in the @tc_role window option. */
#define TC_ROLE_LOGS "logs"
#define TC_ROLE_SHELL "shell"
#define TC_ROLE_EXEC "exec"

typedef struct {
    char *session_name;  /* e.g. "tmux-compose_myproject" */
    char *workdir;       /* directory compose runs from */
    char *compose_shell; /* sh-quoted compose command prefix (executable + global flags) */
    const StrVec *compose;
    char *self_path; /* absolute path of this binary, used by key bindings */
} TmuxSession;

/* Build a session name from a compose project name ("tmux-compose_<project>"). */
char *tmux_session_name_for(const char *project);

bool tmux_session_exists(const char *session_name);

/* Create the session (or reuse an existing one), add a logs window for each
 * service that lacks one, respawn dead logs windows, and install key bindings. */
int tmux_open_session(const TmuxSession *session, const StrVec *services);

/* Respawn the logs window for a service. Returns -1 if there is none. */
int tmux_respawn_logs(const char *session_name, const char *service, bool select);

/* Open a new window in the session running argv; tags it with the service and role. */
int tmux_new_service_window(const char *session_name, const char *workdir, const char *window_name,
        const char *service, const char *role, const StrVec *argv);

/* Show a message on the tmux status line. */
void tmux_message(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Read a session option (target "=session:") or window option (target "@id"). */
char *tmux_get_option(const char *target, bool window, const char *option);

/* Attach to (or switch to, when already inside tmux) the session. Only returns on failure. */
int tmux_attach(const char *session_name);

#endif  // SRC_TMUX_H_
