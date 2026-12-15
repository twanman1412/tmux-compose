#!/usr/bin/env bash
# Behaviour tests: run the real binary against a real, private tmux server,
# with tests/fixtures/fake-compose standing in for docker compose.
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
bin=$root/${TMUX_COMPOSE_BIN:?set TMUX_COMPOSE_BIN to the binary under test}
work=$(mktemp -d)

# A private tmux server, so the tests never touch the user's sessions.
export TMUX_TMPDIR=$work
unset TMUX
export TMUX_COMPOSE_COMPOSE=$root/tests/fixtures/fake-compose
export FAKE_COMPOSE_LOG=$work/compose.log
export FAKE_SERVICES="web db"
export FAKE_RUNNING="web db"

cleanup() {
    tmux kill-server 2>/dev/null || true
    rm -rf "$work"
}
trap cleanup EXIT

failures=0

run_test() {
    local name=$1
    : > "$FAKE_COMPOSE_LOG"
    tmux kill-server 2>/dev/null || true
    if (cd "$work" && "$name") > "$work/out" 2>&1; then
        echo "ok   behaviour.$name" >&2
    else
        echo "FAIL behaviour.$name" >&2
        sed 's/^/    /' "$work/out" >&2
        sed 's/^/    compose: /' "$FAKE_COMPOSE_LOG" >&2
        failures=$((failures + 1))
    fi
}

# Retry a check for up to 5 seconds: tmux starts window commands asynchronously.
eventually() {
    for _ in $(seq 50); do
        if "$@"; then return 0; fi
        sleep 0.1
    done
    "$@"
}

windows() {
    tmux list-windows -t "=tmux-compose_demo" -F '#{window_name}:#{@tc_service}:#{@tc_role}'
}

# ----------------------------------------------------------------- tests ---

help_prints_usage() {
    # Capture first: grep -q exits on the first match, and with pipefail the
    # writer's SIGPIPE would fail the test.
    "$bin" --help > "$work/help" 2>&1
    grep -q '^Usage:' "$work/help"
}

other_commands_pass_through_with_global_flags() {
    "$bin" -f dev.yaml down --volumes
    grep -qx -- '-f dev.yaml down --volumes' "$FAKE_COMPOSE_LOG"
}

opens_a_logs_window_per_service() {
    # Attaching needs a terminal and fails here; the session is made first.
    "$bin" < /dev/null || true

    [ "$(windows)" = "$(printf 'web:web:logs\ndb:db:logs')" ]
    eventually grep -qx 'logs --follow --tail 200 web' "$FAKE_COMPOSE_LOG"
    eventually grep -qx 'logs --follow --tail 200 db' "$FAKE_COMPOSE_LOG"
}

reopening_reuses_the_session() {
    "$bin" < /dev/null || true
    export FAKE_SERVICES="web db cache" FAKE_RUNNING="web db cache"
    "$bin" < /dev/null || true

    [ "$(tmux list-sessions | wc -l | tr -d ' ')" = 1 ]
    [ "$(windows | cut -d: -f1 | tr '\n' ' ')" = "web db cache " ]
}

up_starts_the_stack_detached() {
    "$bin" up --build < /dev/null || true

    grep -qx 'up --build --detach' "$FAKE_COMPOSE_LOG"
    windows > "$work/windows"
    grep -q '^web:' "$work/windows"
}

refuses_to_open_without_running_services() {
    export FAKE_RUNNING=""
    if "$bin" < /dev/null 2> "$work/err"; then return 1; fi

    grep -q 'No running services' "$work/err"
    ! tmux has-session -t "=tmux-compose_demo" 2>/dev/null
}

run_test help_prints_usage
run_test other_commands_pass_through_with_global_flags
run_test opens_a_logs_window_per_service
run_test reopening_reuses_the_session
run_test up_starts_the_stack_detached
run_test refuses_to_open_without_running_services

exit $((failures > 0))
