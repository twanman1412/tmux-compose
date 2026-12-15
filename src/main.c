#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "actions.h"
#include "docker.h"
#include "proc.h"
#include "tmux.h"

static void print_usage(const char *prog_name) {
    fprintf(stderr,
            "Usage: %s [compose global flags] [command [args...]]\n"
            "\n"
            "  %s                 open (or reattach to) the tmux session for running services\n"
            "  %s up [args]       start the stack detached, then open the tmux session\n"
            "  %s <command> ...   any other command is passed straight to docker compose\n"
            "\n"
            "Examples:\n"
            "  %s -f path/to/compose.yaml up\n"
            "  %s logs -f web\n"
            "  %s down\n"
            "\n"
            "Inside the session press prefix + A, then:\n"
            "  s shell   e exec   r restart   x stop   u start   l logs   ? help\n"
            "\n"
            "Environment:\n"
            "  TMUX_COMPOSE_KEY      key after the prefix for the action table (default A)\n"
            "  TMUX_COMPOSE_COMPOSE  compose command to use (default: docker compose, else docker-compose)\n",
            prog_name, prog_name, prog_name, prog_name, prog_name, prog_name, prog_name);
}

static char *self_path(const char *argv0) {
    char buf[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1U);

    if (len > 0) {
        buf[len] = '\0';
        return strdup(buf);
    }
    if (strchr(argv0, '/') != NULL && realpath(argv0, buf) != NULL) {
        return strdup(buf);
    }
    return strdup(argv0);
}

static char *basename_of(const char *path) {
    const char *slash = strrchr(path, '/');
    return strdup(slash != NULL && slash[1] != '\0' ? slash + 1 : path);
}

/* Replace this process with `<compose> <globals> <command args>`. */
static int pass_through(const StrVec *compose, const StrVec *command_args) {
    StrVec argv;

    strvec_init(&argv);
    if (strvec_extend(&argv, compose) != 0 || strvec_extend(&argv, command_args) != 0) {
        strvec_free(&argv);
        return 1;
    }
    fflush(NULL);
    execvp(argv.items[0], argv.items);
    fprintf(stderr, "Failed to run '%s': %s\n", argv.items[0], strerror(errno));
    strvec_free(&argv);
    return 1;
}

/* Run `up` detached, adding -d unless the caller already asked for it. */
static int compose_up(const StrVec *compose, const StrVec *command_args) {
    StrVec argv;
    int status;

    strvec_init(&argv);
    if (strvec_extend(&argv, compose) != 0 || strvec_extend(&argv, command_args) != 0 ||
            (!strvec_contains(command_args, "-d") && !strvec_contains(command_args, "--detach") &&
                    strvec_push(&argv, "--detach") != 0)) {
        strvec_free(&argv);
        return -1;
    }

    status = proc_run(argv.items);
    strvec_free(&argv);
    if (status != 0) {
        fprintf(stderr, "compose up failed (exit %d)\n", status);
        return -1;
    }
    return 0;
}

static int open_session(const StrVec *compose, const char *argv0, bool require_running) {
    TmuxSession session = {0};
    StrVec services;
    char cwd[PATH_MAX];
    char *project = NULL;
    int rc = 1;

    strvec_init(&services);

    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd");
        return 1;
    }

    if (compose_list_services(compose, false, &services) != 0) {
        fprintf(stderr, "Could not read the services from the compose configuration.\n");
        goto out;
    }

    if (require_running) {
        StrVec running;
        strvec_init(&running);
        if (compose_list_services(compose, true, &running) != 0 || running.len == 0U) {
            fprintf(stderr, "No running services. Start them with 'tmux-compose up'.\n");
            strvec_free(&running);
            goto out;
        }
        strvec_free(&running);
    }

    project = compose_project_name(compose);
    if (project == NULL) {
        project = basename_of(cwd);
    }

    session.session_name = project != NULL ? tmux_session_name_for(project) : NULL;
    session.workdir = strdup(cwd);
    session.compose_shell = shell_join(compose);
    session.compose = compose;
    session.self_path = self_path(argv0);
    if (session.session_name == NULL || session.workdir == NULL ||
            session.compose_shell == NULL || session.self_path == NULL) {
        fprintf(stderr, "Out of memory\n");
        goto out;
    }

    if (tmux_open_session(&session, &services) != 0) {
        goto out;
    }

    tmux_attach(session.session_name);
    fprintf(stderr, "Failed to attach to tmux session '%s'.\n", session.session_name);

out:
    free(project);
    free(session.session_name);
    free(session.workdir);
    free(session.compose_shell);
    free(session.self_path);
    strvec_free(&services);
    return rc;
}

int main(int argc, char *argv[]) {
    ComposeArgs args;
    StrVec compose;
    int rc;

    if (argc >= 2 && strcmp(argv[1], "--action") == 0) {
        return action_run(argc - 2, argv + 2);
    }

    if (compose_args_parse(argc, argv, &args) != 0) {
        compose_args_destroy(&args);
        return 1;
    }
    if (args.help) {
        print_usage(argv[0]);
        compose_args_destroy(&args);
        return 0;
    }

    /* compose = executable + the user's global flags; every call below reuses it. */
    if (compose_detect(&compose) != 0 || strvec_extend(&compose, &args.globals) != 0) {
        strvec_free(&compose);
        compose_args_destroy(&args);
        return 1;
    }

    if (!args.has_command) {
        rc = open_session(&compose, argv[0], true);
    } else if (args.command == COMPOSE_CMD_UP) {
        rc = compose_up(&compose, &args.command_args) == 0 ? open_session(&compose, argv[0], false) : 1;
    } else {
        rc = pass_through(&compose, &args.command_args);
    }

    strvec_free(&compose);
    compose_args_destroy(&args);
    return rc;
}
