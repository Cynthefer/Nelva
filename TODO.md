# Nelva v0.0.3 TODO

- Target Release: 0.0.3
- Status: Active development

---

## 1. Interface Exclusion Defaults

- [x] Exclude virtual/loopback interfaces by default (`lo`, `docker*`, `veth*`, `vnet*`, `tap*`, `br-*`) to avoid double-counting on VM and container hosts.
- [x] Add `exclude_interfaces` list to `config.json`.
- [x] Add `--iface-all` flag to opt back in to summing all interfaces.
- [x] Apply exclusion in `monitor::snapshot()` and in the service loop.
- [x] Update `SECURITY.md` and `README.md` to note the exclusion defaults and double-counting behavior.

## 2. Schema Versioning

- [x] Add `schema_version (version INTEGER PRIMARY KEY, applied_at TEXT NOT NULL)` table in `migrate()`.
- [x] Record each migration step with its version number and timestamp.
- [x] Guard each migration step by checking the current `schema_version` before running it.
- [x] Write a migration test that starts from an older schema without `peak_rx_at` / `peak_tx_at` and verifies it upgrades cleanly.

## 3. `nelva doctor`

- [x] Add `Doctor` subcommand.
- [x] Check `/var/lib/nelva` exists with mode `0750 root:nelva`.
- [x] Check `nelva.db`, `nelva.db-wal`, `nelva.db-shm` are `0640 root:nelva`.
- [x] Check `nelva.service` is enabled and active (via `systemctl is-active` / `is-enabled`, non-fatal if systemd unavailable).
- [x] Check database is writable by the service user.
- [x] Check last sample timestamp is newer than `poll_interval_secs * 5`.
- [x] Check for pending schema migrations.
- [x] Print PASS/FAIL per check with a summary line.
- [x] Exit non-zero if any check fails.

## 4. Rate-Limited Warnings

- [x] Add a small helper in `service.rs` that deduplicates repeated `warn!` messages by key and logs at most once per minute.
- [x] Apply it to `snapshot failed` and `db write failed` messages.
- [x] Log the suppressed count when the window expires.

## 5. Operational Commands

- [x] `nelva backup --out PATH`: run `VACUUM INTO` to produce a consistent copy while the service is running.
- [x] `nelva restore --from PATH`: stop the service, replace the DB, restart. Requires root. Verify the source file integrity before replacing.
- [x] `nelva vacuum`: run `VACUUM` when free pages exceed a threshold; print reclaimed size.
- [x] `nelva whoami`: print current user, whether in the `nelva` group, whether report is possible, and whether DB write is possible.
- [x] `nelva list-interfaces`: print recorded interfaces with last-seen timestamps.

## 6. Reporting Polish

- [x] Time shortcuts on `report`: `--today`, `--yesterday`, `--week`, `--last-week`, `--month`, `--last-month`, `--year`.
- [x] Reject conflicting shortcuts (e.g. `--today` with `--from`).
- [x] Terminal bar chart next to each breakdown row, scaled to the max in the displayed range.
- [x] `nelva report --spark`: 30-day inline sparkline.
- [x] `nelva report --prometheus`: Prometheus textfile exporter format.
- [x] `nelva report --compare yesterday|last-week`: show delta vs the comparison period.
- [x] Percentages and averages: avg/day for range, share of total for each day.
- [x] Optional data plan tracking: `plan_gb` and `plan_reset_day` in config; show remaining in report.
- [x] `--quiet` and `--verbose` flags on `report`.
- [x] Colour output on TTYs, respecting `NO_COLOR`.
- [x] `--pager` option to pipe through `less -R` when stdout is a TTY.

## 7. Configuration

- [x] Ship `config.example.json` with all fields and comments-as-`_comment` keys.
- [x] Write a commented template on first run (`.jsonc` or documented `_comment` fields).
- [x] Document each field in README and `man/nelva.1`.
- [x] Validate `plan_gb` and `plan_reset_day` bounds if present.

## 8. Testing and Quality

- [x] Integration tests using a temp `NELVA_DATA_DIR`: write samples, assert report output, assert JSON schema.
- [x] Fuzz target for `parse_date`.
- [x] Property test for `sum_range(a, c) == sum_range(a, b) + sum_range(b+1, c)`.
- [x] `criterion` benchmarks for `sum_range_iface`, `build_report`, `add_sample`.
- [x] `cargo-llvm-cov` coverage in CI with a badge in README.
- [x] `cargo clippy --all-targets -- -D warnings` passes with zero warnings.
- [x] `cargo fmt --all -- --check` passes.

## 9. Documentation

- [x] `CONTRIBUTING.md`.
- [x] `CODE_OF_CONDUCT.md`.
- [x] `.github/ISSUE_TEMPLATE/bug.md` and `feature.md`.
- [x] `.github/PULL_REQUEST_TEMPLATE.md`.
- [x] FAQ in README: "Why is my total higher than my ISP says?".
- [x] Update `README.md` for new flags, subcommands, exclusion defaults, and plan tracking.
- [x] Update `man/nelva.1` with every new flag and subcommand.
- [x] Update `SECURITY.md` if any new commands change the privilege model (`backup`, `restore`, `vacuum`).
- [x] Optional `docs/` mdbook site covering quick start, configuration, threat model, FAQ.

## 10. Release Checklist

- [x] `Cargo.toml` version bumped to `0.0.3`.
- [x] `docs/releases/v0.0.3.md` written.
- [x] `CHANGELOG.md` has a `[0.0.3]` section with today's date.
- [x] `cargo make ci` passes locally.
- [x] `cargo make audit` and `cargo make deny` pass.
- [x] `cargo make dist` produces `dist/nelva-0.0.3.tar.gz` and `.sha256`.
- [x] Tag created: `git tag -a v0.0.3 -m "Nelva v0.0.3"`.
- [x] Tag pushed: `git push origin v0.0.3`.
- [x] GitHub release published by `release.yml`.
- [x] `Cargo.toml` bumped to `0.0.4` after tagging.