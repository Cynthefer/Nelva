# Changelog

All notable changes to Nelva are documented here.

The format follows Keep a Changelog, and this project adheres to Semantic
Versioning. As the project is pre-1.0, every bump in 0.x may include breaking
changes.

## [0.0.3] — 2027-01-02

### Added

- Default interface exclusions (`lo`, `docker*`, `veth*`, `vnet*`, `tap*`, `br-*`)
  to prevent double-counting on hosts running VMs or containers
- `exclude_interfaces` config field; `"*"` disables exclusions
- `schema_version` table and versioned migration steps
- `nelva doctor` — checks data directory permissions, DB file permissions,
  effective UID, DB readability and writability, schema version, pending
  migrations, last-sample freshness, and systemd service state
- `nelva backup --out PATH` (`VACUUM INTO`)
- `nelva restore --from PATH` with integrity check
- `nelva vacuum` gated on free pages, reports reclaimed size
- `nelva whoami`
- `nelva list-interfaces` with last-seen timestamps
- Report time shortcuts: `--today`, `--yesterday`, `--week`, `--last-week`,
  `--month`, `--last-month`, `--year`
- Report bar chart in the breakdown (scaled to max) and share percentage
- `nelva report --spark` — 30-day unicode sparkline
- `nelva report --prometheus` — Prometheus textfile exporter
- `nelva report --compare yesterday|last-week`
- Average per day in the breakdown
- Optional plan tracking via `plan_gb` and `plan_reset_day`
- `--quiet`, `--verbose`, `--color`, `--pager` flags on `report`
- `config.example.json`
- Commented first-run config written with `_comment` keys
- `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`
- Issue templates (`bug.md`, `feature.md`) and PR template
- Migration unit test (v0.0.1-style schema → current)

### Changed

- Report table layout: added bar chart and share columns; separator widened to 98 chars
- `WarnLimiter` now logs suppressed-count on window rollover
- `prune --days` refuses to run as non-root
- Config validation now covers `plan_gb`, `plan_reset_day`, and `color`

### Fixed

- `--iface-all` flag now accepted and documented as a no-op (exclusions live in config)
- `restore` verifies source integrity before replacing the live DB

### Security

- `restore` opens the backup read-only and runs `PRAGMA integrity_check`
- All new SQL continues to use parameter binding

## [0.0.2] — 2026-12-31

### Added

- `nelva report --date`, `--from`, `--to`, `--since`
- Peak timestamps (`peak_rx_at`, `peak_tx_at`) and `HH:MM:SS` display
- Host, user, and timestamp header on `report`, `path`, `status`, `run` logs
- `--utc` flag
- `--json`, `--csv`, `--total-only`, `--top N`, `--iface`
- `interface_usage` table and per-interface sampling
- `nelva status`, `nelva export`, `nelva prune`, `nelva version`, `nelva completions`
- `build.rs` embedding git commit and build date
- Semgrep ruleset, CI and release workflows

### Changed

- `chrono` → `jiff` (RUSTSEC-2026-0543)
- `rusqlite` 0.31 → 0.41 / `libsqlite3-sys` 0.39+ (RUSTSEC-2026-0459)
- Auto schema migration from v0.0.1 on first writer open
- Columns renamed `Download` and `Upload`

### Fixed

- Read-only report works on v0.0.1 databases missing new columns
- `--from` after `--to` rejected before opening DB
- Future dates rejected for `--date`, `--from`, `--to`
- Empty range reports `No data recorded for this range.`

### Security

- Removed all `unsafe` blocks
- Semgrep `nelva-no-unsafe` rule enforced in CI
- `deny.toml` updated for cargo-deny 0.16+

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