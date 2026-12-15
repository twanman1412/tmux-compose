// A minimal test runner: each test is a function, CHECK records a failure
// and carries on, and TEST_MAIN runs the listed tests and sets the exit code.

#ifndef TESTS_UNIT_TEST_H_
#define TESTS_UNIT_TEST_H_

#include <stdio.h>
#include <string.h>

static int test_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "    %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, \
                    #cond);                                                      \
            test_failures++;                                                     \
        }                                                                        \
    } while (0)

#define CHECK_STR(actual, expected)                                                         \
    do {                                                                                    \
        const char *actual_ = (actual);                                                     \
        const char *expected_ = (expected);                                                 \
        if (actual_ == NULL || strcmp(actual_, expected_) != 0) {                           \
            fprintf(stderr, "    %s:%d: expected \"%s\", got \"%s\"\n", __FILE__, __LINE__, \
                    expected_, actual_ == NULL ? "(null)" : actual_);                       \
            test_failures++;                                                                \
        }                                                                                   \
    } while (0)

typedef struct {
    const char *name;
    void (*run)(void);
} TestCase;

#define TEST_CASE(fn) {#fn, fn}

static int test_run_all(const char *suite, const TestCase *tests, size_t count) {
    for (size_t i = 0; i < count; i++) {
        int before = test_failures;

        tests[i].run();
        fprintf(stderr, "%s %s.%s\n", test_failures == before ? "ok  " : "FAIL", suite, tests[i].name);
    }

    return test_failures == 0 ? 0 : 1;
}

#define TEST_MAIN(suite, ...)                                                \
    int main(void) {                                                         \
        static const TestCase tests[] = {__VA_ARGS__};                       \
        return test_run_all(suite, tests, sizeof(tests) / sizeof(tests[0])); \
    }

#endif  // TESTS_UNIT_TEST_H_
