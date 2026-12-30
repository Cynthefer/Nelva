# Changelog

All notable changes to Nelva are documented here.

The format follows Keep a Changelog, and this project adheres to Semantic
Versioning. As the project is pre-1.0, every bump in 0.0.x may include breaking
changes.

## [Unreleased]

### Added

- `nelva report --date`, `--from`, `--to`, `--since` for single-date and range queries
- Peak bandwidth timestamps (`peak_rx_at`, `peak_tx_at`)
- Host, user, and timestamp header in `report`, `path`, and `run` logs
- `--utc` flag on `report` and `path`
- `--json`, `--csv`, `--total-only`, `--top N`, `--iface` options on `report`
- `interface_usage` table and per-interface sampling
- `nelva status`, `nelva export`, `nelva prune`, `nelva version`, `nelva completions`
- `build.rs` embedding git commit and build date
- Semgrep ruleset, `cargo make semgrep`, CI and release workflows
- `docs/releases/` directory

### Changed

- `chrono` replaced by `jiff` (fixes RUSTSEC-2026-0543)
- `rusqlite` bumped to 0.41 / `libsqlite3-sys` 0.39 (fixes RUSTSEC-2026-0459)
- SQLite schema auto-migrates on first writer open (v0.0.1 → v0.0.2)
- Report table columns renamed `Download` and `Upload`
- Peak time shown as `HH:MM:SS` next to `Peak BW`

### Fixed

- `nelva report` no longer errors on a stale schema when columns are missing
- `--from` after `--to` rejected with a clear message before opening the DB
- Future dates rejected for `--date`, `--from`, `--to`
- Empty date/range results print `No data recorded for this range.`

### Security

- Removed all `unsafe` blocks; effective UID parsed from `/proc/self/status`
- Semgrep `nelva-no-unsafe` rule enforced in CI
- `deny.toml` updated for cargo-deny 0.16+ schema (`version = 2`, `yanked`)

## [0.0.1] — 2026-12-27

Initial release.

### Added

- System-wide bandwidth monitoring using `/sys/class/net`
- SQLite storage in WAL mode at `/var/lib/nelva/nelva.db`
- `daily_usage` table
- `nelva run`, `nelva report`, `nelva path`
- `report` shows today, last 7 days, this week, this month, this year, and a 30-day breakdown
- Hardened systemd unit (`CapabilityBoundingSet=`, `ProtectSystem=strict`, `NoNewPrivileges`)
- `cargo-make` automation (`Makefile.toml`)
- `nelva(1)` man page
- `SECURITY.md`, `README.md`, `LICENSE` (MIT)
- `deny.toml`, `rust-toolchain.toml`