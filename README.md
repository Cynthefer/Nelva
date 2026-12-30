# Nelva

![Nelva Logo](nelva.jpg)

![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)
![Version: 0.0.2](https://img.shields.io/badge/version-0.0.2-informational.svg)
![Platform: Linux](https://img.shields.io/badge/platform-Linux-lightgrey.svg)
![Rust](https://img.shields.io/badge/rust-stable-orange.svg)
![Backend: SQLite](https://img.shields.io/badge/backend-SQLite-003B57.svg)
![Build: cargo-make](https://img.shields.io/badge/build-cargo--make-green.svg)
![Semgrep](https://img.shields.io/badge/security-Semgrep-blueviolet.svg)
![CI](https://github.com/Cynthefer/Nelva/actions/workflows/ci.yml/badge.svg)

A system-wide bandwidth monitoring service written in Rust, backed by SQLite.

- Author: Ntando Khanyile
- Repository: [github.com/Cynthefer/Nelva](https://github.com/Cynthefer/Nelva)
- License: MIT
- Version: 0.0.2 (target) — current release 0.0.1
- Last Updated: December 29, 2026

Nelva runs as a background service, samples host-wide network interface counters,
and records daily bandwidth usage in a SQLite database. It tracks data across all
accounts on the machine and reports peak bandwidth (with the time it occurred),
total data used, total downloads, and total uploads for today, the past 7 days,
the current week, the current month, and the current year — with a per-date
breakdown and date/range queries.

## Features

- Runs as a background service managed by systemd
- Records bandwidth across all accounts and interfaces (host-wide counters)
- Stores one row per day in SQLite (WAL mode)
- Tracks peak download/upload bandwidth (bytes/sec) and when each peak occurred
- Tracks total data used, total downloaded, and total uploaded per day
- Reports today, last 7 days, this week, this month, and this year
- Per-date breakdown of the most recent 30 days
- Query a single date (--date) or a range (--from/--to, --since)
- --json and --csv output modes for scripting and dashboards
- --total-only for compact output, --top N for the highest-usage days
- --iface filter for a single interface, with per-interface storage
- nelva status, nelva export, nelva prune, nelva version, nelva completions
- Read-only report command for members of the nelva group
- Zero unsafe code; automated build, test, audit, and install via cargo-make

## How it works

On each poll interval (5 seconds by default), Nelva reads the cumulative byte
counters from /sys/class/net/*/statistics/rx_bytes and tx_bytes for every
non-loopback interface. These counters are maintained by the Linux kernel and
include traffic from every user and every process on the host.

For each sample, Nelva computes the byte delta since the previous sample,
divides by the elapsed time to get the instantaneous rate, and upserts the
result into today's row in SQLite:

- rx_bytes and tx_bytes are summed
- peak_rx_bps and peak_tx_bps take the maximum observed value
- peak_rx_at and peak_tx_at record when the peak occurred
- Counter resets (negative deltas) are ignored

Reports are derived from the daily rows using SQL SUM and MAX aggregations.

## Requirements

- Linux (uses /sys/class/net and systemd)
- Rust toolchain (stable, 1.89+) to build from source
- cargo-make for the automated tasks (optional, but recommended)
- Root privileges to install and run the service

## Project layout

    nelva/
    ├── Cargo.toml
    ├── build.rs
    ├── Makefile.toml
    ├── LICENSE
    ├── README.md
    ├── SECURITY.md
    ├── TODO.md
    ├── RELEASE.md
    ├── nelva.jpg
    ├── nelva.service
    ├── deny.toml
    ├── rust-toolchain.toml
    ├── .semgrep.yml
    ├── .semgrepignore
    ├── .gitignore
    ├── man/
    │   └── nelva.1
    ├── docs/
    │   └── releases/
    │       └── v0.0.1.md
    ├── .github/
    │   └── workflows/
    │       └── ci.yml
    └── src/
        ├── main.rs
        ├── config.rs
        ├── db.rs
        ├── monitor.rs
        ├── service.rs
        └── stats.rs

## Build

With Cargo:

    cargo build --release

With cargo-make (install once with cargo install cargo-make):

    cargo make release

Other cargo-make tasks:

    cargo make fmt-check    check formatting
    cargo make clippy       lint with warnings as errors
    cargo make test         run tests
    cargo make audit        audit dependencies for vulnerabilities
    cargo make deny         check licenses, bans, and advisories
    cargo make semgrep      run project + hosted Semgrep rules
    cargo make ci           run fmt-check, clippy, test, deny, and semgrep
    cargo make dist         create a release tarball in dist/

## Install

Clone the repository:

    git clone https://github.com/Cynthefer/Nelva.git
    cd Nelva

Run as root:

    sudo cargo make install

This task performs the following steps in order:

1. Builds the release binary
2. Creates the nelva system group if it does not exist
3. Creates /var/lib/nelva owned by root:nelva with mode 0750
4. Installs /usr/local/bin/nelva
5. Installs /usr/local/share/man/man1/nelva.1
6. Installs /etc/systemd/system/nelva.service
7. Runs systemctl daemon-reload

After installation, enable and start the service:

    sudo systemctl enable --now nelva

## Storage

Nelva stores all data in a SQLite database at:

    /var/lib/nelva/nelva.db

The directory can be overridden with the NELVA_DATA_DIR environment variable.
Configuration is stored alongside it in /var/lib/nelva/config.json.

File permissions after install:

| Path                              | Owner      | Mode |
|-----------------------------------|------------|------|
| /var/lib/nelva                    | root:nelva | 0750 |
| /var/lib/nelva/nelva.db           | root:nelva | 0640 |
| /var/lib/nelva/nelva.db-wal       | root:nelva | 0640 |
| /var/lib/nelva/nelva.db-shm       | root:nelva | 0640 |
| /var/lib/nelva/config.json        | root:nelva | 0640 |

Only root (the service) writes to the database. Members of the nelva group can
read reports with nelva report. Everyone else has no access.

## Database schema

    CREATE TABLE IF NOT EXISTS daily_usage (
        date        TEXT PRIMARY KEY NOT NULL,
        rx_bytes    INTEGER NOT NULL DEFAULT 0,
        tx_bytes    INTEGER NOT NULL DEFAULT 0,
        peak_rx_bps INTEGER NOT NULL DEFAULT 0,
        peak_tx_bps INTEGER NOT NULL DEFAULT 0,
        peak_rx_at  TEXT,
        peak_tx_at  TEXT
    );

    CREATE TABLE IF NOT EXISTS interface_usage (
        date        TEXT NOT NULL,
        iface       TEXT NOT NULL,
        rx_bytes    INTEGER NOT NULL DEFAULT 0,
        tx_bytes    INTEGER NOT NULL DEFAULT 0,
        peak_rx_bps INTEGER NOT NULL DEFAULT 0,
        peak_tx_bps INTEGER NOT NULL DEFAULT 0,
        peak_rx_at  TEXT,
        peak_tx_at  TEXT,
        PRIMARY KEY (date, iface)
    );

One row per calendar day (local time) in daily_usage, plus one row per day per
interface in interface_usage. Columns map directly to the report:

| Report column | Source                                      |
|---------------|---------------------------------------------|
| Peak BW       | MAX(peak_rx_bps, peak_tx_bps) + timestamp   |
| Total Used    | SUM(rx_bytes) + SUM(tx_bytes)               |
| Download      | SUM(rx_bytes)                               |
| Upload        | SUM(tx_bytes)                               |

Existing v0.0.1 databases are migrated automatically on the first service start.

## Configuration

The config file /var/lib/nelva/config.json is created with defaults on first run:

    {
      "poll_interval_secs": 5,
      "retain_days": 400
    }

- poll_interval_secs: seconds between counter samples (valid range 1..=3600)
- retain_days: days of daily buckets to retain (valid range 1..=3650)

To change a setting, edit the file and restart the service:

    sudo systemctl restart nelva

## Usage

    nelva run                                         run monitor (systemd)
    nelva report                                      default report
    nelva report --date 2026-12-29                    single date
    nelva report --from 2026-12-20 --to 2026-12-29    date range
    nelva report --since 2026-12-25                   from date to today
    nelva report --date 2026-12-29 --json             JSON output
    nelva report --date 2026-12-29 --csv              CSV output
    nelva report --total-only                         no breakdown
    nelva report --top 10                             top 10 days by usage
    nelva report --iface eth0                         single interface
    nelva status                                      service / DB summary
    nelva export --from 2026-12-01 --to 2026-12-29 --out history.csv
    nelva prune --days 30                             root only
    nelva path                                        data + config paths
    nelva version                                     version + git + build date
    nelva completions bash                            shell completions

To let a non-root user read reports, add them to the nelva group:

    sudo usermod -aG nelva <username>

They must log out and back in for the group change to take effect.

## Example report

    Nelva data usage report
    Host: fedora  |  User: root  |  Time: 2026-12-29 22:11:41 SAST
    Date: 2026-12-28
    ==============================================================================
    Period                          Peak BW         Used     Download       Upload
    ------------------------------------------------------------------------------
    2026-12-28               12.68 MB/s at 19:14   7.95 GB      6.74 GB      1.21 GB
    ==============================================================================

## Uninstall

Run as root:

    sudo cargo make uninstall

This removes the binary, the man page, the systemd unit, and optionally the data
directory.

## Security

Nelva runs as root and writes a root-owned database. See [SECURITY.md](SECURITY.md)
for the full threat model, privilege model, hardening checklist, and what Nelva
does and does not protect against.

Key points:

- No Linux capabilities (CapabilityBoundingSet is empty)
- ProtectSystem=strict, NoNewPrivileges, PrivateTmp enabled in the unit
- Database 0640 root:nelva, symlinked paths refused, SQLite integrity checked
- Parameterized SQL everywhere; no unsafe blocks; Semgrep enforced in CI
- nelva report opens the database read-only
- Members of the nelva group can read all usage data for the host

## Limitations

- Linux only. Uses /sys/class/net, systemd, and Unix file permissions.
- Host-wide only. Counters cannot tell you which user or process used data.
- Peak bandwidth is the maximum average rate over a poll window, not an
  instantaneous peak. Timestamps mark the end of that poll window.
- Passive measurement. Nelva reads counters; it does not probe the link.
- Local time. Changing the clock or timezone can create or merge rows.
  Use --utc to display in UTC.

## Automation

The project uses cargo-make instead of CMake. Install it with:

    cargo install cargo-make

Then run tasks with cargo make <task>. See Makefile.toml for the full list.

## Contributing

1. Fork [github.com/Cynthefer/Nelva](https://github.com/Cynthefer/Nelva)
2. Create a feature branch
3. Run cargo make ci before committing
4. Open a pull request

Please do not open public issues for security vulnerabilities. See [SECURITY.md](SECURITY.md)
for the private reporting process.

## License

MIT License. See [LICENSE](LICENSE) for details.

Copyright (c) 2025–2026 Ntando Khanyile