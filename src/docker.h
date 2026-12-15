#ifndef SRC_DOCKER_H_
#define SRC_DOCKER_H_

#include <stdbool.h>

#include "proc.h"

enum ComposeFlag {
    COMPOSE_FLAG_UNKNOWN = -1,
    COMPOSE_FLAG_ALL_RESOURCES,
    COMPOSE_FLAG_ANSI,
    COMPOSE_FLAG_COMPATIBILITY,
    COMPOSE_FLAG_DRY_RUN,
    COMPOSE_FLAG_ENV_FILE,
    COMPOSE_FLAG_FILE,
    COMPOSE_FLAG_PARALLEL,
    COMPOSE_FLAG_PROFILE,
    COMPOSE_FLAG_PROGRESS,
    COMPOSE_FLAG_PROJECT_DIRECTORY,
    COMPOSE_FLAG_PROJECT_NAME,
    COMPOSE_FLAG_HELP,
};

/* Accepts long ("--file") and short ("-f") spellings, without any "=value". */
enum ComposeFlag compose_flag_from_string(const char *flag_str);
const char *compose_flag_to_string(enum ComposeFlag flag);
bool compose_flag_takes_value(enum ComposeFlag flag);

enum ComposeCommand {
    COMPOSE_CMD_UNKNOWN = -1,
    COMPOSE_CMD_ATTACH,
    COMPOSE_CMD_BRIDGE,
    COMPOSE_CMD_BUILD,
    COMPOSE_CMD_COMMIT,
    COMPOSE_CMD_CONFIG,
    COMPOSE_CMD_CONVERT,
    COMPOSE_CMD_CP,
    COMPOSE_CMD_CREATE,
    COMPOSE_CMD_DOWN,
    COMPOSE_CMD_EVENTS,
    COMPOSE_CMD_EXEC,
    COMPOSE_CMD_EXPORT,
    COMPOSE_CMD_IMAGES,
    COMPOSE_CMD_KILL,
    COMPOSE_CMD_LOGS,
    COMPOSE_CMD_LS,
    COMPOSE_CMD_PAUSE,
    COMPOSE_CMD_PORT,
    COMPOSE_CMD_PS,
    COMPOSE_CMD_PUBLISH,
    COMPOSE_CMD_PULL,
    COMPOSE_CMD_PUSH,
    COMPOSE_CMD_RESTART,
    COMPOSE_CMD_RM,
    COMPOSE_CMD_RUN,
    COMPOSE_CMD_SCALE,
    COMPOSE_CMD_START,
    COMPOSE_CMD_STATS,
    COMPOSE_CMD_STOP,
    COMPOSE_CMD_TOP,
    COMPOSE_CMD_UNPAUSE,
    COMPOSE_CMD_UP,
    COMPOSE_CMD_VERSION,
    COMPOSE_CMD_VOLUMES,
    COMPOSE_CMD_WAIT,
    COMPOSE_CMD_WATCH,
};

enum ComposeCommand compose_command_from_string(const char *command_str);
const char *compose_command_to_string(enum ComposeCommand command);

/* The command line split into compose's global flags and the subcommand. */
typedef struct {
    StrVec globals;   /* global flags (and their values) exactly as given */
    bool has_command; /* false when only global flags (or nothing) were given */
    enum ComposeCommand command;
    StrVec command_args; /* the subcommand word and everything after it */
    bool help;           /* -h/--help given as a global flag */
} ComposeArgs;

int compose_args_parse(int argc, char *argv[], ComposeArgs *out);
void compose_args_destroy(ComposeArgs *args);

/* Fill base with the compose executable: "docker compose" or "docker-compose". */
int compose_detect(StrVec *base);

/* Run `<compose> config --services` (all services) or `ps --services --status running`. */
int compose_list_services(const StrVec *compose, bool running_only, StrVec *services);

/* The compose project name, as compose resolves it. Returns a malloc'd string or NULL. */
char *compose_project_name(const StrVec *compose);

#endif  // SRC_DOCKER_H_
