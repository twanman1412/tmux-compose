#include "docker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ComposeFlagInfo {
    enum ComposeFlag flag;
    const char *long_name;
    const char *short_name;
    bool takes_value;
};

static const struct ComposeFlagInfo compose_flags[] = {
        {COMPOSE_FLAG_ALL_RESOURCES, "--all-resources", NULL, false},
        {COMPOSE_FLAG_ANSI, "--ansi", NULL, true},
        {COMPOSE_FLAG_COMPATIBILITY, "--compatibility", NULL, false},
        {COMPOSE_FLAG_DRY_RUN, "--dry-run", NULL, false},
        {COMPOSE_FLAG_ENV_FILE, "--env-file", NULL, true},
        {COMPOSE_FLAG_FILE, "--file", "-f", true},
        {COMPOSE_FLAG_PARALLEL, "--parallel", NULL, true},
        {COMPOSE_FLAG_PROFILE, "--profile", NULL, true},
        {COMPOSE_FLAG_PROGRESS, "--progress", NULL, true},
        {COMPOSE_FLAG_PROJECT_DIRECTORY, "--project-directory", NULL, true},
        {COMPOSE_FLAG_PROJECT_NAME, "--project-name", "-p", true},
        {COMPOSE_FLAG_HELP, "--help", "-h", false},
};

#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

enum ComposeFlag compose_flag_from_string(const char *flag_str) {
    for (size_t i = 0; i < COUNT_OF(compose_flags); i++) {
        const struct ComposeFlagInfo *info = &compose_flags[i];
        if (strcmp(flag_str, info->long_name) == 0 ||
                (info->short_name != NULL && strcmp(flag_str, info->short_name) == 0)) {
            return info->flag;
        }
    }
    return COMPOSE_FLAG_UNKNOWN;
}

const char *compose_flag_to_string(enum ComposeFlag flag) {
    for (size_t i = 0; i < COUNT_OF(compose_flags); i++) {
        if (compose_flags[i].flag == flag) {
            return compose_flags[i].long_name;
        }
    }
    return NULL;
}

bool compose_flag_takes_value(enum ComposeFlag flag) {
    for (size_t i = 0; i < COUNT_OF(compose_flags); i++) {
        if (compose_flags[i].flag == flag) {
            return compose_flags[i].takes_value;
        }
    }
    return false;
}

static const char *const compose_commands[] = {
        [COMPOSE_CMD_ATTACH] = "attach",
        [COMPOSE_CMD_BRIDGE] = "bridge",
        [COMPOSE_CMD_BUILD] = "build",
        [COMPOSE_CMD_COMMIT] = "commit",
        [COMPOSE_CMD_CONFIG] = "config",
        [COMPOSE_CMD_CONVERT] = "convert",
        [COMPOSE_CMD_CP] = "cp",
        [COMPOSE_CMD_CREATE] = "create",
        [COMPOSE_CMD_DOWN] = "down",
        [COMPOSE_CMD_EVENTS] = "events",
        [COMPOSE_CMD_EXEC] = "exec",
        [COMPOSE_CMD_EXPORT] = "export",
        [COMPOSE_CMD_IMAGES] = "images",
        [COMPOSE_CMD_KILL] = "kill",
        [COMPOSE_CMD_LOGS] = "logs",
        [COMPOSE_CMD_LS] = "ls",
        [COMPOSE_CMD_PAUSE] = "pause",
        [COMPOSE_CMD_PORT] = "port",
        [COMPOSE_CMD_PS] = "ps",
        [COMPOSE_CMD_PUBLISH] = "publish",
        [COMPOSE_CMD_PULL] = "pull",
        [COMPOSE_CMD_PUSH] = "push",
        [COMPOSE_CMD_RESTART] = "restart",
        [COMPOSE_CMD_RM] = "rm",
        [COMPOSE_CMD_RUN] = "run",
        [COMPOSE_CMD_SCALE] = "scale",
        [COMPOSE_CMD_START] = "start",
        [COMPOSE_CMD_STATS] = "stats",
        [COMPOSE_CMD_STOP] = "stop",
        [COMPOSE_CMD_TOP] = "top",
        [COMPOSE_CMD_UNPAUSE] = "unpause",
        [COMPOSE_CMD_UP] = "up",
        [COMPOSE_CMD_VERSION] = "version",
        [COMPOSE_CMD_VOLUMES] = "volumes",
        [COMPOSE_CMD_WAIT] = "wait",
        [COMPOSE_CMD_WATCH] = "watch",
};

enum ComposeCommand compose_command_from_string(const char *command_str) {
    for (size_t i = 0; i < COUNT_OF(compose_commands); i++) {
        if (strcmp(command_str, compose_commands[i]) == 0) {
            return (enum ComposeCommand)i;
        }
    }
    return COMPOSE_CMD_UNKNOWN;
}

const char *compose_command_to_string(enum ComposeCommand command) {
    if (command < 0 || (size_t)command >= COUNT_OF(compose_commands)) {
        return NULL;
    }
    return compose_commands[command];
}

int compose_args_parse(int argc, char *argv[], ComposeArgs *out) {
    int i = 1;

    strvec_init(&out->globals);
    strvec_init(&out->command_args);
    out->has_command = false;
    out->command = COMPOSE_CMD_UNKNOWN;
    out->help = false;

    /* Global flags come before the subcommand; the first bare word is the subcommand. */
    while (i < argc && argv[i][0] == '-' && argv[i][1] != '\0') {
        const char *arg = argv[i];
        char name[64];
        const char *eq = strchr(arg, '=');
        size_t name_len = eq != NULL ? (size_t)(eq - arg) : strlen(arg);
        enum ComposeFlag flag;

        if (strcmp(arg, "--") == 0) {
            i++;
            break;
        }

        if (name_len >= sizeof(name)) {
            name_len = sizeof(name) - 1U;
        }
        memcpy(name, arg, name_len);
        name[name_len] = '\0';

        /* "-ffile" style: a short flag with its value attached. */
        if (eq == NULL && arg[1] != '-' && arg[2] != '\0') {
            name[2] = '\0';
        }

        flag = compose_flag_from_string(name);
        if (flag == COMPOSE_FLAG_HELP) {
            out->help = true;
        }

        if (strvec_push(&out->globals, arg) != 0) {
            return -1;
        }
        i++;

        /* Separate value ("-f file", "--file file"): take the next word too. */
        if (flag != COMPOSE_FLAG_UNKNOWN && compose_flag_takes_value(flag) &&
                eq == NULL && strlen(arg) == strlen(name)) {
            if (i >= argc) {
                fprintf(stderr, "Flag '%s' needs a value\n", arg);
                return -1;
            }
            if (strvec_push(&out->globals, argv[i]) != 0) {
                return -1;
            }
            i++;
        }
    }

    if (i < argc) {
        out->has_command = true;
        out->command = compose_command_from_string(argv[i]);
        for (; i < argc; i++) {
            if (strvec_push(&out->command_args, argv[i]) != 0) {
                return -1;
            }
        }
    }

    return 0;
}

void compose_args_destroy(ComposeArgs *args) {
    strvec_free(&args->globals);
    strvec_free(&args->command_args);
}

int compose_detect(StrVec *base) {
    char *plugin[] = {"docker", "compose", "version", NULL};
    char *standalone[] = {"docker-compose", "version", NULL};
    const char *override = getenv("TMUX_COMPOSE_COMPOSE");

    strvec_init(base);

    if (override != NULL && override[0] != '\0') {
        /* Split on spaces, e.g. TMUX_COMPOSE_COMPOSE="podman compose". */
        char *copy = strdup(override);
        char *save = NULL;
        if (copy == NULL) {
            return -1;
        }
        for (char *tok = strtok_r(copy, " ", &save); tok != NULL; tok = strtok_r(NULL, " ", &save)) {
            if (strvec_push(base, tok) != 0) {
                free(copy);
                return -1;
            }
        }
        free(copy);
        return base->len > 0U ? 0 : -1;
    }

    if (proc_run_quiet(plugin) == 0) {
        return strvec_push_many(base, (const char *const[]){"docker", "compose"}, 2U);
    }
    if (proc_run_quiet(standalone) == 0) {
        return strvec_push(base, "docker-compose");
    }

    fprintf(stderr, "Neither 'docker compose' nor 'docker-compose' is available.\n");
    return -1;
}

int compose_list_services(const StrVec *compose, bool running_only, StrVec *services) {
    StrVec argv;
    char *output;
    char *save = NULL;
    int status;

    strvec_init(&argv);
    if (strvec_extend(&argv, compose) != 0 ||
            (running_only
                            ? strvec_push_many(&argv, (const char *const[]){"ps", "--services", "--status", "running"}, 4U)
                            : strvec_push_many(&argv, (const char *const[]){"config", "--services"}, 2U)) != 0) {
        strvec_free(&argv);
        return -1;
    }

    output = proc_capture(argv.items, false, &status);
    strvec_free(&argv);
    if (output == NULL || status != 0) {
        free(output);
        return -1;
    }

    for (char *line = strtok_r(output, "\r\n", &save); line != NULL; line = strtok_r(NULL, "\r\n", &save)) {
        if (line[0] != '\0' && !strvec_contains(services, line) && strvec_push(services, line) != 0) {
            free(output);
            return -1;
        }
    }

    free(output);
    return 0;
}

char *compose_project_name(const StrVec *compose) {
    static const char key[] = "\"name\":";
    StrVec argv;
    char *output;
    char *start;
    char *end;
    char *name = NULL;
    int status;

    strvec_init(&argv);
    if (strvec_extend(&argv, compose) != 0 ||
            strvec_push_many(&argv, (const char *const[]){"config", "--format", "json"}, 3U) != 0) {
        strvec_free(&argv);
        return NULL;
    }

    output = proc_capture(argv.items, true, &status);
    strvec_free(&argv);
    if (output == NULL || status != 0) {
        free(output);
        return NULL;
    }

    /* "name" is the first top-level key of compose's JSON output. */
    start = strstr(output, key);
    if (start != NULL) {
        start = strchr(start + sizeof(key) - 1U, '"');
    }
    if (start != NULL) {
        start++;
        end = strchr(start, '"');
        if (end != NULL && end > start) {
            name = strndup(start, (size_t)(end - start));
        }
    }

    free(output);
    return name;
}
