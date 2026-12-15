#include "test.h"

#include <stdlib.h>

#include "tmux.h"

static void session_name_is_prefixed_with_the_tool(void) {
    char *name = tmux_session_name_for("shop");

    CHECK_STR(name, "tmux-compose_shop");
    free(name);
}

static void session_name_replaces_characters_tmux_would_mangle(void) {
    char *name = tmux_session_name_for("my.app:v2 x");

    CHECK_STR(name, "tmux-compose_my_app_v2_x");
    free(name);
}

static void session_name_keeps_dashes_and_underscores(void) {
    char *name = tmux_session_name_for("a-b_c");

    CHECK_STR(name, "tmux-compose_a-b_c");
    free(name);
}

TEST_MAIN("tmux",
        TEST_CASE(session_name_is_prefixed_with_the_tool),
        TEST_CASE(session_name_replaces_characters_tmux_would_mangle),
        TEST_CASE(session_name_keeps_dashes_and_underscores))
