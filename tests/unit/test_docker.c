#include "test.h"

#include <stdlib.h>

#include "docker.h"

#define ARGC(a) ((int)(sizeof(a) / sizeof((a)[0])))

static void no_arguments_means_no_command(void) {
    char *argv[] = {"tmux-compose"};
    ComposeArgs args;

    CHECK(compose_args_parse(ARGC(argv), argv, &args) == 0);
    CHECK(!args.has_command);
    CHECK(!args.help);
    CHECK(args.globals.len == 0U);
    compose_args_destroy(&args);
}

static void global_flags_are_split_from_the_command(void) {
    char *argv[] = {"tmux-compose", "-f", "dev.yaml", "--profile=web", "-pdemo", "up", "--build", "web"};
    ComposeArgs args;

    CHECK(compose_args_parse(ARGC(argv), argv, &args) == 0);
    CHECK(args.globals.len == 4U);
    CHECK_STR(args.globals.items[0], "-f");
    CHECK_STR(args.globals.items[1], "dev.yaml");
    CHECK_STR(args.globals.items[2], "--profile=web");
    CHECK_STR(args.globals.items[3], "-pdemo");
    CHECK(args.has_command);
    CHECK(args.command == COMPOSE_CMD_UP);
    CHECK(args.command_args.len == 3U);
    CHECK_STR(args.command_args.items[0], "up");
    CHECK_STR(args.command_args.items[2], "web");
    compose_args_destroy(&args);
}

static void help_flag_is_recognised(void) {
    char *argv[] = {"tmux-compose", "--help"};
    ComposeArgs args;

    CHECK(compose_args_parse(ARGC(argv), argv, &args) == 0);
    CHECK(args.help);
    CHECK(!args.has_command);
    compose_args_destroy(&args);
}

static void unknown_commands_are_kept_for_pass_through(void) {
    char *argv[] = {"tmux-compose", "frobnicate", "--now"};
    ComposeArgs args;

    CHECK(compose_args_parse(ARGC(argv), argv, &args) == 0);
    CHECK(args.has_command);
    CHECK(args.command == COMPOSE_CMD_UNKNOWN);
    CHECK(args.command_args.len == 2U);
    compose_args_destroy(&args);
}

static void a_flag_missing_its_value_fails(void) {
    char *argv[] = {"tmux-compose", "--file"};
    ComposeArgs args;

    CHECK(compose_args_parse(ARGC(argv), argv, &args) != 0);
    compose_args_destroy(&args);
}

static void flags_and_commands_round_trip(void) {
    CHECK(compose_flag_from_string("-f") == COMPOSE_FLAG_FILE);
    CHECK(compose_flag_from_string("--project-name") == COMPOSE_FLAG_PROJECT_NAME);
    CHECK(compose_flag_from_string("--nope") == COMPOSE_FLAG_UNKNOWN);
    CHECK_STR(compose_flag_to_string(COMPOSE_FLAG_ENV_FILE), "--env-file");
    CHECK(compose_flag_takes_value(COMPOSE_FLAG_PROFILE));
    CHECK(!compose_flag_takes_value(COMPOSE_FLAG_DRY_RUN));

    CHECK(compose_command_from_string("down") == COMPOSE_CMD_DOWN);
    CHECK_STR(compose_command_to_string(COMPOSE_CMD_WATCH), "watch");
    CHECK(compose_command_to_string(COMPOSE_CMD_UNKNOWN) == NULL);
}

static void compose_command_comes_from_the_environment(void) {
    StrVec compose;

    setenv("TMUX_COMPOSE_COMPOSE", "podman  compose", 1);
    CHECK(compose_detect(&compose) == 0);
    CHECK(compose.len == 2U);
    CHECK_STR(compose.items[0], "podman");
    CHECK_STR(compose.items[1], "compose");
    strvec_free(&compose);
    unsetenv("TMUX_COMPOSE_COMPOSE");
}

TEST_MAIN("docker",
        TEST_CASE(no_arguments_means_no_command),
        TEST_CASE(global_flags_are_split_from_the_command),
        TEST_CASE(help_flag_is_recognised),
        TEST_CASE(unknown_commands_are_kept_for_pass_through),
        TEST_CASE(a_flag_missing_its_value_fails),
        TEST_CASE(flags_and_commands_round_trip),
        TEST_CASE(compose_command_comes_from_the_environment))
