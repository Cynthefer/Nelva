# Contributing to Nelva

## Development environment

- Rust 1.89 or later (see `rust-toolchain.toml`)
- `cargo-make` for the automation tasks
- Linux (Nelva is Linux-only)

## Local checks before a PR

    cargo fmt --all
    cargo clippy --all-targets -- -D warnings
    cargo test --all

Or with `cargo-make`:

    cargo make ci

`cargo make ci` runs `fmt-check`, `clippy`, `test`, `deny`, and `semgrep`. Every
PR must pass it locally before opening.

## Commit messages

- Present tense, imperative mood ("Add --iface-all flag", not "Added")
- One logical change per commit
- Reference the issue or TODO item when relevant

## Pull requests

- Describe what changed and why
- List any manual testing steps
- Confirm `cargo make ci` passed

## Adding a subcommand

1. Add a variant to `Commands` in `src/main.rs` with a doc comment
2. Handle the variant in `main`
3. Implement the logic in `stats.rs` or `db.rs`
4. Update `man/nelva.1` and `README.md`
5. Add a line to `CHANGELOG.md` under `[Unreleased]`

## Adding a config field

1. Add the field to `Config` in `src/config.rs` with `#[serde(default)]`
2. Validate it in `Config::validate`
3. Add it to `config_template` and `config.example.json`
4. Document it in README and `man/nelva.1`

## Security

Do not open public issues for security vulnerabilities. See `SECURITY.md`.