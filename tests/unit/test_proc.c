#include "test.h"

#include <stdlib.h>

#include "proc.h"

static void strvec_push_keeps_a_null_terminated_copy(void) {
    StrVec v;
    char word[] = "logs";

    strvec_init(&v);
    CHECK(strvec_push(&v, word) == 0);
    word[0] = 'X';

    CHECK(v.len == 1U);
    CHECK_STR(v.items[0], "logs");
    CHECK(v.items[1] == NULL);
    strvec_free(&v);
}

static void strvec_grows_past_its_first_allocation(void) {
    StrVec v;

    strvec_init(&v);
    for (int i = 0; i < 100; i++) {
        CHECK(strvec_push(&v, "x") == 0);
    }

    CHECK(v.len == 100U);
    CHECK(v.items[100] == NULL);
    strvec_free(&v);
}

static void strvec_extend_and_contains(void) {
    StrVec a;
    StrVec b;

    strvec_init(&a);
    strvec_init(&b);
    CHECK(strvec_push_many(&a, (const char *const[]){"docker", "compose"}, 2U) == 0);
    CHECK(strvec_push_many(&b, (const char *const[]){"-f", "dev.yaml"}, 2U) == 0);
    CHECK(strvec_extend(&a, &b) == 0);

    CHECK(a.len == 4U);
    CHECK_STR(a.items[3], "dev.yaml");
    CHECK(strvec_contains(&a, "-f"));
    CHECK(!strvec_contains(&a, "-p"));
    strvec_free(&a);
    strvec_free(&b);
}

static void shell_quote_wraps_in_single_quotes(void) {
    char *plain = shell_quote("web");
    char *spaced = shell_quote("a b");
    char *empty = shell_quote("");

    CHECK_STR(plain, "'web'");
    CHECK_STR(spaced, "'a b'");
    CHECK_STR(empty, "''");
    free(plain);
    free(spaced);
    free(empty);
}

static void shell_quote_escapes_single_quotes(void) {
    char *quoted = shell_quote("it's");

    CHECK_STR(quoted, "'it'\\''s'");
    free(quoted);
}

static void shell_join_quotes_each_word(void) {
    StrVec v;
    char *joined;

    strvec_init(&v);
    CHECK(strvec_push_many(&v, (const char *const[]){"docker", "compose", "--profile", "my dev"}, 4U) == 0);
    joined = shell_join(&v);

    CHECK_STR(joined, "'docker' 'compose' '--profile' 'my dev'");
    free(joined);
    strvec_free(&v);
}

static void proc_capture_returns_stdout_and_status(void) {
    int status = -1;
    char *out = proc_capture((char *[]){"sh", "-c", "printf hello; exit 3", NULL}, false, &status);

    CHECK_STR(out, "hello");
    CHECK(status == 3);
    free(out);
}

static void proc_run_reports_a_missing_program(void) {
    CHECK(proc_run_quiet((char *[]){"tmux-compose-no-such-program", NULL}) != 0);
}

TEST_MAIN("proc",
        TEST_CASE(strvec_push_keeps_a_null_terminated_copy),
        TEST_CASE(strvec_grows_past_its_first_allocation),
        TEST_CASE(strvec_extend_and_contains),
        TEST_CASE(shell_quote_wraps_in_single_quotes),
        TEST_CASE(shell_quote_escapes_single_quotes),
        TEST_CASE(shell_join_quotes_each_word),
        TEST_CASE(proc_capture_returns_stdout_and_status),
        TEST_CASE(proc_run_reports_a_missing_program))
