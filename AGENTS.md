# AGENTS.md

tmux-compose is a single-binary C17 CLI that wraps `docker compose` and opens
each service's logs in its own tmux window, with key bindings to act on the
focused service.

## Where things are

- `CODING_STANDARDS.md`: follow it for all code. `make format` applies the
  formatter; the blank line after guard clauses is added by hand.
- `ARCHITECTURE.md`: the module map (`explore-codebase` skill; not written yet).
- `GLOSSARY.md`: the domain terms (`glossary` skill; not written yet).
- `docs/specs/`: feature specs, indexed in `docs/specs/README.md`.
- `docs/adr/`: architecture decisions, indexed in `docs/adr/README.md`.
- `docs/reviews/`: the `review` skill's working reports. Git-ignored.
- `src/`: the program. `tests/unit/` holds C unit tests on `tests/unit/test.h`;
  `tests/behaviour/` runs the real binary against a private tmux server, with
  `tests/fixtures/fake-compose` standing in for docker compose.

## Commands

| Command          | Does                                                          |
|------------------|---------------------------------------------------------------|
| `make dev-setup` | npm deps, pinned clang-format/clang-tidy, `.env`, git hooks    |
| `make dev`       | debug build, run with `.env` loaded: `make dev ARGS="up"`      |
| `make build`     | `build/release/tmux-compose`, warnings as errors               |
| `make test`      | unit tests (ASan + UBSan) and behaviour tests; needs tmux      |
| `make lint`      | clang-format check and clang-tidy                              |
| `make format`    | format all C sources                                           |
| `make clean`     | remove `build/` and the Nx cache                               |

`make build`, `test` and `lint` run through Nx, which caches them. Set `CC`
to pick the compiler; CI builds with gcc and clang on Linux and clang on macOS.

## Branches and releases

- `develop` is the default branch. Branch each change from it as
  `<type>/<kebab-summary>` and squash-merge it back with a Conventional Commit
  message: release tooling reads it for the version and changelog. The
  `commit-msg` hook checks the format.
- Never push to `master`, and leave versions, `CHANGELOG.md` and tags alone.
  Every push to `develop` updates the `release/next` pull request into
  `master`; merging it tags `v<version>`, publishes the GitHub release with
  binaries for linux-x86_64, linux-arm64 and macos-arm64, and merges `master`
  back into `develop`.
