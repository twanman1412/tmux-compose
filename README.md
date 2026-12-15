# tmux-compose

# tmux-compose

`tmux-compose` is a small C utility that makes `docker-compose` + `tmux` feel like one tool.
It starts your compose stack and opens each container in its own tmux pane so you can watch logs and interact with services from a single workspace.

This project is also a personal playground for trying out and refining new AI-powered tools in my Neovim setup.

## Features

- One tmux window per compose service, following that service's logs
- Key bindings to open a shell, run a command, or restart/stop/start the service of the focused window
- Re-running reuses the existing session: missing windows are added, stopped log windows are restarted
- Any other compose command is passed straight through, so `tmux-compose` can replace `docker compose`
- Lightweight single-binary implementation in C, no dependencies beyond tmux and compose

## Why tmux-compose?

When working on multi-service apps, constantly switching between terminals and container commands is noisy and slow. `tmux-compose` gives you a focused, pane-based view of your whole stack and quick controls for day-to-day container tasks.

## Requirements

- `tmux` (3.0 or newer)
- Docker with the Compose plugin (`docker compose`) or the standalone `docker-compose`
- Linux (other Unix-likes should work, but are untested)

## Build

```bash
make          # builds build/tmux-compose
make clean
```

## Usage

```bash
tmux-compose [compose global flags] [command [args...]]
```

| Command | What happens |
|---|---|
| `tmux-compose` | Opens (or reattaches to) the tmux session for the running services |
| `tmux-compose up [args]` | Runs `docker compose up --detach [args]`, then opens the session |
| `tmux-compose <anything else>` | Passed straight to `docker compose`, e.g. `tmux-compose logs -f web`, `tmux-compose down` |

Global compose flags such as `-f`, `-p`, `--profile`, `--env-file` and `--project-directory` are
used for every compose call, including the ones made from the key bindings:

```bash
tmux-compose -f deploy/compose.yaml --profile dev up
```

The session is named `tmux-compose_<project>` after the compose project name. When run inside tmux,
it switches the current client to the session instead of nesting.

## Keybinds

Press `prefix` + `A` to enter the tmux-compose key table, then:

| Key | Action on the focused window's service |
|---|---|
| `s` | Open a shell (`bash`, else `sh`) in a new window |
| `e` | Prompt for a command and run it in the container in a new window |
| `r` | Restart the container, then restart its logs window |
| `x` | Stop the container |
| `u` | Start the container, then restart its logs window |
| `l` | Jump to the logs window (restarting it) |
| `?` | Show this list |

The bindings work from log, shell and exec windows alike, and do nothing outside tmux-compose sessions.

Configuration through the environment:

- `TMUX_COMPOSE_KEY`: the key after the prefix (default `A`)
- `TMUX_COMPOSE_COMPOSE`: the compose command, e.g. `podman compose` (default: `docker compose`, falling back to `docker-compose`)

## Project Goals

- Make local multi-container development smoother
- Keep a minimal, hackable C codebase
- Validate and improve AI-assisted Neovim workflows in real development tasks

## Status

Early-stage utility; expect iterative improvements and changing defaults.

## License

MIT License. See LICENSE file for details.
