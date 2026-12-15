#include "tmux.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TC_KEY_TABLE "tmux-compose"

struct ActionKey {
    const char *key;
    const char *action;
};

/* Keys in the tmux-compose key table, entered with prefix + TMUX_COMPOSE_KEY (default A). */
static const struct ActionKey action_keys[] = {
        {"s", "shell"},
        {"e", "exec"},
        {"r", "restart"},
        {"x", "stop"},
        {"u", "start"},
        {"l", "logs"},
};

static const char *const help_text =
        "tmux-compose: s shell | e exec | r restart | x stop | u start | l logs";

char *tmux_session_name_for(const char *project) {
    static const char prefix[] = "tmux-compose_";
    size_t len = strlen(project);
    char *name = malloc(sizeof(prefix) + len);

    if (name == NULL) {
        return NULL;
    }

    memcpy(name, prefix, sizeof(prefix) - 1U);
    /* tmux rewrites '.' and ':' in session names, and ':' breaks targets: keep it simple. */
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)project[i];
        name[sizeof(prefix) - 1U + i] = (isalnum(c) || c == '-' || c == '_') ? (char)c : '_';
    }
    name[sizeof(prefix) - 1U + len] = '\0';
    return name;
}

static char *session_target(const char *session_name, const char *suffix) {
    size_t len = strlen(session_name) + strlen(suffix) + 2U;
    char *target = malloc(len);
    if (target != NULL) {
        snprintf(target, len, "=%s%s", session_name, suffix);
    }
    return target;
}

bool tmux_session_exists(const char *session_name) {
    char *target = session_target(session_name, "");
    bool exists;

    if (target == NULL) {
        return false;
    }
    exists = proc_run_quiet((char *[]){"tmux", "has-session", "-t", target, NULL}) == 0;
    free(target);
    return exists;
}

void tmux_message(const char *fmt, ...) {
    char text[1024];
    char escaped[2048];
    size_t j = 0U;
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);

    /* display-message expands formats: escape '#'. */
    for (size_t i = 0; text[i] != '\0' && j + 2U < sizeof(escaped); i++) {
        if (text[i] == '#') {
            escaped[j++] = '#';
        }
        escaped[j++] = text[i];
    }
    escaped[j] = '\0';

    proc_run_quiet((char *[]){"tmux", "display-message", escaped, NULL});
}

static void chomp(char *s) {
    size_t len = strlen(s);
    while (len > 0U && (s[len - 1U] == '\n' || s[len - 1U] == '\r')) {
        s[--len] = '\0';
    }
}

char *tmux_get_option(const char *target, bool window, const char *option) {
    int status;
    char *value = proc_capture(
            (char *[]){"tmux", "show-options", window ? "-wqv" : "-qv", "-t", (char *)target, (char *)option, NULL},
            true, &status);

    if (value == NULL || status != 0) {
        free(value);
        return NULL;
    }
    chomp(value);
    if (value[0] == '\0') {
        free(value);
        return NULL;
    }
    return value;
}

/* Tag a window with its service and role. Logs windows stay open when their command exits. */
static int tag_window(const char *window_id, const char *service, const char *role) {
    StrVec argv;
    int rc;

    strvec_init(&argv);
    rc = strvec_push_many(&argv, (const char *const[]){"tmux", "set-option", "-w", "-t", window_id, "@tc_service", service, ";", "set-option", "-w", "-t", window_id, "@tc_role", role}, 14U);
    if (rc == 0 && strcmp(role, TC_ROLE_LOGS) == 0) {
        rc = strvec_push_many(&argv, (const char *const[]){";", "set-option", "-w", "-t", window_id, "remain-on-exit", "on"}, 7U);
    }
    if (rc == 0) {
        rc = proc_run(argv.items) == 0 ? 0 : -1;
    }
    strvec_free(&argv);
    return rc;
}

/* Create the session (create_session) or a window in it, running argv. Returns the window id. */
static char *create_window(const char *session_name, bool create_session, bool detached,
        const char *workdir, const char *window_name, const StrVec *command) {
    StrVec argv;
    char *target = NULL;
    char *window_id = NULL;
    int status;
    int rc;

    strvec_init(&argv);
    if (create_session) {
        rc = strvec_push_many(&argv, (const char *const[]){"tmux", "new-session", "-d", "-P", "-F", "#{window_id}", "-s", session_name}, 8U);
    } else {
        target = session_target(session_name, ":");
        rc = target == NULL ? -1 : strvec_push_many(&argv, (const char *const[]){"tmux", "new-window", "-P", "-F", "#{window_id}", "-t", target}, 7U);
        if (rc == 0 && detached) {
            rc = strvec_push(&argv, "-d");
        }
    }

    if (rc == 0) {
        rc = strvec_push_many(&argv, (const char *const[]){"-n", window_name, "-c", workdir, "--"}, 5U);
    }
    if (rc == 0) {
        rc = strvec_extend(&argv, command);
    }

    if (rc == 0) {
        window_id = proc_capture(argv.items, false, &status);
        if (window_id != NULL && status != 0) {
            free(window_id);
            window_id = NULL;
        }
        if (window_id != NULL) {
            chomp(window_id);
        }
    }

    free(target);
    strvec_free(&argv);
    return window_id;
}

int tmux_new_service_window(const char *session_name, const char *workdir, const char *window_name,
        const char *service, const char *role, const StrVec *argv) {
    char *window_id = create_window(session_name, false, false, workdir, window_name, argv);
    int rc;

    if (window_id == NULL) {
        return -1;
    }
    rc = tag_window(window_id, service, role);
    free(window_id);
    return rc;
}

static int logs_command(const StrVec *compose, const char *service, StrVec *out) {
    strvec_init(out);
    if (strvec_extend(out, compose) != 0 ||
            strvec_push_many(out, (const char *const[]){"logs", "--follow", "--tail", "200", service}, 5U) != 0) {
        strvec_free(out);
        return -1;
    }
    return 0;
}

/* Find the logs window of a service. Returns a malloc'd window id, or NULL.
 * When dead is non-NULL it receives whether the window's command has exited. */
static char *find_logs_window(const char *session_name, const char *service, bool *dead) {
    char *target = session_target(session_name, "");
    char *output;
    char *save = NULL;
    char *found = NULL;
    int status;

    if (target == NULL) {
        return NULL;
    }
    output = proc_capture((char *[]){
                                  "tmux",
                                  "list-windows",
                                  "-t",
                                  target,
                                  "-F",
                                  "#{window_id}\t#{@tc_role}\t#{pane_dead}\t#{@tc_service}",
                                  NULL,
                          },
            true, &status);
    free(target);
    if (output == NULL || status != 0) {
        free(output);
        return NULL;
    }

    for (char *line = strtok_r(output, "\n", &save); line != NULL && found == NULL;
            line = strtok_r(NULL, "\n", &save)) {
        char *fields[4] = {NULL, NULL, NULL, NULL};
        char *cursor = line;

        for (size_t i = 0; i < 4U; i++) {
            fields[i] = cursor;
            cursor = i < 3U ? strchr(cursor, '\t') : NULL;
            if (i < 3U) {
                if (cursor == NULL) {
                    break;
                }
                *cursor++ = '\0';
            }
        }

        if (fields[3] != NULL && strcmp(fields[1], TC_ROLE_LOGS) == 0 && strcmp(fields[3], service) == 0) {
            found = strdup(fields[0]);
            if (dead != NULL) {
                *dead = strcmp(fields[2], "1") == 0;
            }
        }
    }

    free(output);
    return found;
}

int tmux_respawn_logs(const char *session_name, const char *service, bool select) {
    char *window_id = find_logs_window(session_name, service, NULL);
    int rc;

    if (window_id == NULL) {
        return -1;
    }
    rc = proc_run_quiet((char *[]){"tmux", "respawn-window", "-k", "-t", window_id, NULL}) == 0 ? 0 : -1;
    if (rc == 0 && select) {
        proc_run_quiet((char *[]){"tmux", "select-window", "-t", window_id, NULL});
    }
    free(window_id);
    return rc;
}

static int set_session_options(const TmuxSession *session) {
    char *target = session_target(session->session_name, ":");
    int rc;

    if (target == NULL) {
        return -1;
    }
    rc = proc_run((char *[]){
                 "tmux",
                 "set-option",
                 "-t",
                 target,
                 "@tc_compose",
                 session->compose_shell,
                 ";",
                 "set-option",
                 "-t",
                 target,
                 "@tc_dir",
                 session->workdir,
                 ";",
                 "set-option",
                 "-t",
                 target,
                 "@tc_self",
                 session->self_path,
                 NULL,
         }) == 0
                 ? 0
                 : -1;
    free(target);
    return rc;
}

/* Key bindings are global to the tmux server; they only act in tmux-compose sessions. */
static int install_bindings(void) {
    const char *key = getenv("TMUX_COMPOSE_KEY");
    StrVec argv;
    int rc;

    if (key == NULL || key[0] == '\0') {
        key = "A";
    }

    strvec_init(&argv);
    rc = strvec_push_many(&argv, (const char *const[]){"tmux", "bind-key", "-T", "prefix", key, "if-shell", "-F", "#{@tc_self}", "switch-client -T tmux-compose", "display-message 'tmux-compose: not a tmux-compose session'", ";", "bind-key", "-T", TC_KEY_TABLE, "?", "display-message", help_text}, 17U);

    for (size_t i = 0; rc == 0 && i < sizeof(action_keys) / sizeof(action_keys[0]); i++) {
        char command[256];
        snprintf(command, sizeof(command),
                "#{q:@tc_self} --action %s #{q:session_name} #{q:window_id}", action_keys[i].action);
        rc = strvec_push_many(&argv, (const char *const[]){";", "bind-key", "-T", TC_KEY_TABLE, action_keys[i].key, "run-shell", "-b", command}, 8U);
    }

    if (rc == 0) {
        rc = proc_run(argv.items) == 0 ? 0 : -1;
    }
    strvec_free(&argv);
    return rc;
}

int tmux_open_session(const TmuxSession *session, const StrVec *services) {
    bool exists = tmux_session_exists(session->session_name);
    bool created = exists;

    if (!exists && services->len == 0U) {
        fprintf(stderr, "No services to show.\n");
        return -1;
    }

    for (size_t i = 0; i < services->len; i++) {
        const char *service = services->items[i];
        bool dead = false;
        char *window_id = exists ? find_logs_window(session->session_name, service, &dead) : NULL;
        StrVec command;

        if (window_id != NULL) {
            if (dead) {
                proc_run_quiet((char *[]){"tmux", "respawn-window", "-t", window_id, NULL});
            }
            free(window_id);
            continue;
        }

        if (logs_command(session->compose, service, &command) != 0) {
            return -1;
        }
        window_id = create_window(session->session_name, !created, true, session->workdir, service, &command);
        strvec_free(&command);
        if (window_id == NULL) {
            fprintf(stderr, "Failed to open a tmux window for service '%s'.\n", service);
            return -1;
        }
        created = true;

        if (tag_window(window_id, service, TC_ROLE_LOGS) != 0) {
            free(window_id);
            return -1;
        }
        free(window_id);
    }

    if (set_session_options(session) != 0) {
        fprintf(stderr, "Failed to store tmux-compose options on the session.\n");
        return -1;
    }
    if (install_bindings() != 0) {
        fprintf(stderr, "Failed to install tmux key bindings.\n");
        return -1;
    }
    return 0;
}

int tmux_attach(const char *session_name) {
    char *target = session_target(session_name, "");

    if (target == NULL) {
        return -1;
    }
    if (getenv("TMUX") != NULL) {
        execvp("tmux", (char *[]){"tmux", "switch-client", "-t", target, NULL});
    } else {
        execvp("tmux", (char *[]){"tmux", "attach-session", "-t", target, NULL});
    }
    perror("execvp tmux");
    free(target);
    return -1;
}
