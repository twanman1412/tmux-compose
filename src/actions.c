#include "actions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "proc.h"
#include "tmux.h"

/*
 * Scripts run by /bin/sh inside new tmux windows. Positional parameters:
 *   $1 = sh-quoted compose prefix (from @tc_compose), $2 = service, $3 = command (shell only).
 * Using parameters instead of string building keeps user input and names out of the quoting.
 */
static const char shell_script[] =
        "eval \"$1 exec \\\"\\$2\\\" sh -c \\\"\\$3\\\"\"; s=$?; "
        "if [ \"$s\" -ne 0 ]; then printf '\\n[%s: exit %d] press enter to close' \"$2\" \"$s\"; read -r _; fi";

static const char container_shell[] =
        "if command -v bash >/dev/null 2>&1; then exec bash; else exec sh; fi";

static const char exec_script[] =
        "printf 'exec in %s> ' \"$2\"; IFS= read -r c || exit 0; [ -n \"$c\" ] || exit 0; "
        "eval \"$1 exec \\\"\\$2\\\" sh -c \\\"\\$c\\\"\"; s=$?; "
        "printf '\\n[exit %d] press enter to close' \"$s\"; read -r _";

/* Runs `<compose> <verb> <service>` with the compose prefix kept as a shell string. */
static const char verb_script[] = "eval \"$1 \\\"\\$2\\\" \\\"\\$3\\\"\"";

typedef struct {
    const char *session;
    char *compose;
    char *workdir;
    char *service;
} ActionContext;

static int open_window(const ActionContext *ctx, const char *suffix, const char *role,
        const char *script, const char *arg3) {
    StrVec argv;
    char window_name[256];
    int rc;

    snprintf(window_name, sizeof(window_name), "%s-%s", ctx->service, suffix);

    strvec_init(&argv);
    rc = strvec_push_many(&argv, (const char *const[]){"sh", "-c", script, "tmux-compose", ctx->compose, ctx->service}, 6U);
    if (rc == 0 && arg3 != NULL) {
        rc = strvec_push(&argv, arg3);
    }
    if (rc == 0) {
        rc = tmux_new_service_window(ctx->session, ctx->workdir, window_name, ctx->service, role, &argv);
    }
    strvec_free(&argv);

    if (rc != 0) {
        tmux_message("tmux-compose: failed to open a window for %s", ctx->service);
    }
    return rc;
}

static int run_verb(const ActionContext *ctx, const char *verb, const char *doing, bool respawn_logs) {
    int status;

    tmux_message("tmux-compose: %s %s...", doing, ctx->service);
    status = proc_run_quiet((char *[]){
            "sh",
            "-c",
            (char *)verb_script,
            "tmux-compose",
            ctx->compose,
            (char *)verb,
            ctx->service,
            NULL,
    });
    if (status != 0) {
        tmux_message("tmux-compose: '%s %s' failed (exit %d)", verb, ctx->service, status);
        return -1;
    }

    if (respawn_logs) {
        tmux_respawn_logs(ctx->session, ctx->service, false);
    }
    tmux_message("tmux-compose: %s %s: done", verb, ctx->service);
    return 0;
}

int action_run(int argc, char *argv[]) {
    ActionContext ctx = {0};
    char *session_target;
    const char *action;
    const char *window_id;
    int rc = -1;

    if (argc != 3) {
        fprintf(stderr, "usage: tmux-compose --action <name> <session> <window-id>\n");
        return 1;
    }
    action = argv[0];
    ctx.session = argv[1];
    window_id = argv[2];

    session_target = malloc(strlen(ctx.session) + 3U);
    if (session_target == NULL) {
        return 1;
    }
    sprintf(session_target, "=%s:", ctx.session);

    ctx.compose = tmux_get_option(session_target, false, "@tc_compose");
    ctx.workdir = tmux_get_option(session_target, false, "@tc_dir");
    ctx.service = tmux_get_option(window_id, true, "@tc_service");
    free(session_target);

    if (ctx.compose == NULL || ctx.workdir == NULL) {
        tmux_message("tmux-compose: '%s' is not a tmux-compose session", ctx.session);
        goto out;
    }
    if (ctx.service == NULL) {
        tmux_message("tmux-compose: this window does not belong to a service");
        goto out;
    }
    if (chdir(ctx.workdir) != 0) {
        tmux_message("tmux-compose: cannot enter %s", ctx.workdir);
        goto out;
    }

    if (strcmp(action, "shell") == 0) {
        rc = open_window(&ctx, "sh", TC_ROLE_SHELL, shell_script, container_shell);
    } else if (strcmp(action, "exec") == 0) {
        rc = open_window(&ctx, "exec", TC_ROLE_EXEC, exec_script, NULL);
    } else if (strcmp(action, "restart") == 0) {
        rc = run_verb(&ctx, "restart", "restarting", true);
    } else if (strcmp(action, "start") == 0) {
        rc = run_verb(&ctx, "start", "starting", true);
    } else if (strcmp(action, "stop") == 0) {
        rc = run_verb(&ctx, "stop", "stopping", false);
    } else if (strcmp(action, "logs") == 0) {
        rc = tmux_respawn_logs(ctx.session, ctx.service, true);
        if (rc != 0) {
            tmux_message("tmux-compose: no logs window for %s", ctx.service);
        }
    } else {
        tmux_message("tmux-compose: unknown action '%s'", action);
    }

out:
    free(ctx.compose);
    free(ctx.workdir);
    free(ctx.service);
    /* Errors were shown in tmux; a non-zero exit would make run-shell show them again. */
    (void)rc;
    return 0;
}
