# Nelva TODO

- Current Version: 0.0.1
- Target Release: 0.0.2
- Status: Active development for v0.0.2

---

## 1. Security — Semgrep Findings

Semgrep has flagged issues in the repository. Fix or triage all findings before releasing v0.0.2.

- [ ] Run Semgrep locally and capture the full report:
      semgrep scan --config auto .
- [ ] Run Semgrep with Rust-specific rules:
      semgrep scan --config p/rust .
- [ ] Run Semgrep for secrets:
      semgrep scan --config p/secrets .
- [ ] Run cargo audit and cargo deny check (already wired into cargo make ci):
      cargo make audit
      cargo make deny
- [ ] Triage each finding and record the outcome:
  - [ ] Fixed in code
  - [ ] False positive — add an inline semgrepignore comment with a reason
  - [ ] Accepted risk — document in SECURITY.md
- [ ] Commit the Semgrep configuration (.semgrep.yml or semgrep.yml) so CI uses the same ruleset.
- [ ] Add a Semgrep job to CI (see section 6 below).

### Common findings to expect and how to handle them

- rust.lang.security.unsafe-usage on libc::geteuid — safe and required to check root; add a comment explaining why.
- rust.lang.security.command-injection in Makefile.toml scripts — these run as root; keep NELVA_GROUP and NELVA_DATA_DIR values fixed in [env] and never accept them from a user argument.
- generic.secrets.security.detected-private-key — check nelva.jpg, LICENSE, SECURITY.md for accidental embedded secrets.
- SQL rules on rusqlite — Nelva already uses params![] and ?1 bindings everywhere; confirm and mark as false positive if flagged.
- Path traversal — NELVA_DATA_DIR env var and config.json path handling; verify no user input is joined into paths without validation.

---

## 2. New Feature — Query Specific Date or Range

Allow users to check stats for a single date or an arbitrary date range.

### CLI design

Extend nelva report with optional flags:

    nelva report                          current default view
    nelva report --date YYYY-MM-DD        single date
    nelva report --from YYYY-MM-DD --to YYYY-MM-DD
    nelva report --from YYYY-MM-DD        from date to today
    nelva report --to YYYY-MM-DD          earliest recorded date to date

### Tasks

- [ ] Add --date, --from, --to to the Report subcommand in src/main.rs using clap.
- [ ] Validate all dates strictly (format YYYY-MM-DD, reject future dates unless required).
- [ ] Ensure --from is not greater than --to; print a clear error if so.
- [ ] Add Db::sum_range usage for the custom range (already exists, no new SQL needed).
- [ ] Add Db::list_days_range(from, to) to list rows in a range for the breakdown table.
- [ ] Handle empty results gracefully: "No data recorded for this range."
- [ ] Ensure the default report (no flags) is unchanged.

### Example

    $ nelva report --date 2026-12-25
    Nelva report for 2026-12-25 (generated 2026-12-27 14:22:05 SAST)
    Peak BW: 12.40 MB/s at 2026-12-25 19:14:02
    Total Used: 1.82 GB
    Downloaded: 1.31 GB
    Uploaded:   0.51 GB

---

## 3. New Feature — Show Date and Time in CLI Output

Every nelva command should print a timestamp header so users know when the report was generated.

### Tasks

- [ ] Add a timestamp header to nelva report:

      Nelva data usage report
      Generated: 2026-12-27 14:22:05 SAST

- [ ] Use chrono::Local::now() formatted with %Y-%m-%d %H:%M:%S %Z.
- [ ] Add a --utc flag to print times in UTC instead of local time.
- [ ] Include the hostname and euid in the header for multi-user visibility:

      Host: fedora  |  User: root  |  Time: 2026-12-27 14:22:05 SAST

- [ ] Print the same timestamp on nelva path and nelva run startup log.

---

## 4. New Feature — Display Peak Bandwidth Date and Time

Currently peak_rx_bps and peak_tx_bps are stored per day with no timestamp. Add the timestamp of the peak so users know when it happened.

### Database schema change

    ALTER TABLE daily_usage
        ADD COLUMN peak_rx_at TEXT;
    ALTER TABLE daily_usage
        ADD COLUMN peak_tx_at TEXT;

### Tasks

- [ ] Migrate daily_usage schema to include peak_rx_at and peak_tx_at (nullable, ISO-8601 local time).
- [ ] Migrate existing databases cleanly (the migrate() function should check PRAGMA table_info and ALTER TABLE if missing).
- [ ] Update Db::add_sample to accept the peak timestamp and use CASE WHEN excluded.peak_rx_bps > peak_rx_bps THEN excluded.peak_rx_at ELSE peak_rx_at END so the timestamp only updates when a new peak is set.
- [ ] Update DayRow to carry peak_rx_at: Option<String> and peak_tx_at: Option<String>.
- [ ] Update sum_range to select the timestamp of whichever row holds the maximum peak.
- [ ] Add a peak_bps_at() helper on DayRow that returns the timestamp of the larger peak.
- [ ] Display the timestamp in the report beside Peak BW:

      Peak BW: 20.48 KB/s at 2026-12-27 14:15:32

- [ ] Update SECURITY.md "Known Limitations" to reflect that peaks are now timestamped (still averaged over a poll window).

---

## 5. Recommended Additional Features

These are not required for v0.0.2 but are recommended for a strong release.

### High value, low effort

- [ ] --json output mode for nelva report — machine-readable, useful for dashboards and scripts:

      nelva report --json

- [ ] --csv output mode for the per-date breakdown — easy import into spreadsheets.
- [ ] nelva status subcommand — prints service uptime, last sample time, interface list, and DB file size.
- [ ] nelva export --from A --to B --out file.csv — export history.
- [ ] nelva prune --days N subcommand — manual prune outside the hourly task.
- [ ] --total-only / --no-breakdown flag for a compact single-table view on small terminals.

### Medium value

- [ ] Interface filter: --iface eth0 to report only one interface, and store per-interface rows in a new table interface_usage(date, iface, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, peak_rx_at, peak_tx_at).
- [ ] Add a --top N option to per-date breakdown to show the N highest-usage days.
- [ ] Add a --since alias for --from.
- [ ] Add shell completions (nelva completions bash|zsh|fish) using clap_complete.
- [ ] Add a nelva version subcommand that prints version, git commit, and build date.
- [ ] Default config file generation with inline JSON comments as a .jsonc-style template (document in README how to edit).

### Lower value / later

- [ ] Per-UID attribution via nftables counters or eBPF (documented in SECURITY.md as a non-goal for 0.0.x).
- [ ] Alert thresholds: warn when daily usage exceeds a configured limit.
- [ ] Web UI / metrics endpoint (prometheus exporter).
- [ ] Cross-platform support (macOS getifaddrs, Windows GetIfTable2).

---

## 6. Automation & CI

- [ ] Add a GitHub Actions workflow .github/workflows/ci.yml that runs:
  - [ ] cargo make ci (fmt-check, clippy, test, deny)
  - [ ] cargo make audit
  - [ ] semgrep scan --config auto --error
  - [ ] cargo make release
- [ ] Add a .semgrep.yml ruleset at the repository root with project-specific rules.
- [ ] Add a cargo make semgrep task to Makefile.toml that shells out to semgrep.
- [ ] Cache ~/.cargo and target/ in CI to speed up builds.
- [ ] Add a release workflow .github/workflows/release.yml that:
  - [ ] Tags v*
  - [ ] Runs cargo make dist
  - [ ] Attaches dist/nelva-0.0.2.tar.gz and its .sha256 to the GitHub release
  - [ ] Uses docs/releases/v0.0.2.md as release notes

---

## 7. Documentation

- [ ] Archive RELEASE.md as docs/releases/v0.0.1.md (for the already-released v0.0.1).
- [ ] Create RELEASE.md for v0.0.2.
- [ ] Add CHANGELOG.md with an [Unreleased] section and a [0.0.1] section for the initial release.
- [ ] Update README.md:
  - [ ] Update version badge to 0.0.2
  - [ ] Add Semgrep badge
  - [ ] Add example output for --date / --from / --to
  - [ ] Add example output showing peak timestamp
  - [ ] Add "Generated" timestamp note
- [ ] Update SECURITY.md:
  - [ ] Mention Semgrep in the automation section
  - [ ] Note peak timestamps in "Known Limitations"
- [ ] Update man/nelva.1:
  - [ ] Update header version from 0.0.1 to 0.0.2
  - [ ] Document --date, --from, --to, --json, --csv, --utc
  - [ ] Update report output description to mention peak timestamp
- [ ] Ensure README.md and SECURITY.md render well on GitHub (verify the badges and table alignment).

---

## 8. Testing

- [ ] Unit test Db::add_sample upsert behaviour (bytes sum, peaks max, timestamp only updates on higher peak).
- [ ] Unit test Db::sum_range for single day, full week, full month, full year, empty range.
- [ ] Unit test Db::list_days_range bounds (inclusive on both ends).
- [ ] Unit test migration from v0.0.1 schema (no peak_*_at columns) to the new schema.
- [ ] Integration test: start nelva run with NELVA_DATA_DIR=/tmp/nelva-test, wait one poll interval, run nelva report, verify output.
- [ ] Test CLI flags --date, --from, --to with malformed values (should exit with a clear error).
- [ ] Test --json output parses with jq (or serde_json in a unit test).

---

## 9. Code Quality

- [ ] Remove all unwrap() / expect() from non-test code paths.
- [ ] Add #![deny(warnings)] at the crate root in main.rs or equivalent.
- [ ] Add doc comments (///) to every pub function in config, db, monitor, service, stats.
- [ ] Ensure cargo clippy --all-targets -- -D warnings passes with zero warnings.
- [ ] Ensure cargo fmt --all -- --check passes.

---

## 10. Release Checklist — v0.0.2

- [ ] All Semgrep findings resolved or explicitly accepted in SECURITY.md.
- [ ] cargo make ci passes locally.
- [ ] cargo make audit and cargo make deny pass.
- [ ] Cargo.toml version bumped from 0.0.1 to 0.0.2.
- [ ] cargo make dist produces a clean dist/nelva-0.0.2.tar.gz.
- [ ] sha256sum dist/nelva-0.0.2.tar.gz > dist/nelva-0.0.2.tar.gz.sha256 generated.
- [ ] RELEASE.md archived to docs/releases/v0.0.2.md.
- [ ] CHANGELOG.md has a [0.0.2] section with today's date.
- [ ] Tag created: git tag -a v0.0.2 -m "Nelva v0.0.2".
- [ ] Tag pushed: git push origin v0.0.2.
- [ ] GitHub release published with notes, tarball, and checksum.
- [ ] Cargo.toml bumped to 0.0.3 after tagging so work can continue on v0.0.3.
