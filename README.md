# Nelva

![Nelva Logo](nelva.jpg)

![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)
![Version: 0.0.1](https://img.shields.io/badge/version-0.0.1-informational.svg)
![Platform: Linux](https://img.shields.io/badge/platform-Linux-lightgrey.svg)
![Rust](https://img.shields.io/badge/rust-stable-orange.svg)
![Backend: SQLite](https://img.shields.io/badge/backend-SQLite-003B57.svg)
![Build: cargo-make](https://img.shields.io/badge/build-cargo--make-green.svg)

A system-wide bandwidth monitoring service written in Rust, backed by SQLite.

- **Author:** Ntando Khanyile
- **License:** MIT
- **Version:** 0.0.1
- **Last Updated:** December 28, 2026

Nelva runs as a background service, samples host-wide network interface counters,
and records daily bandwidth usage in a SQLite database. It tracks data across all
accounts on the machine and reports peak bandwidth, total data used, total
downloads, and total uploads for today, the past 7 days, the current week, the
current month, and the current year — with a per-date breakdown.

## Features

- Runs as a background service managed by systemd
- Records bandwidth across all accounts and interfaces (host-wide counters)
- Stores one row per day in SQLite (WAL mode)
- Tracks peak download/upload bandwidth (bytes/sec)
- Tracks total data used, total downloaded, and total uploaded per day
- Reports today, last 7 days, this week, this month, and this year
- Per-date breakdown of the most recent 30 days
- Read-only report command for members of the `nelva` group
- Automated build, test, audit, and install tasks via `cargo-make`

## How it works

On each poll interval (5 seconds by default), Nelva reads the cumulative byte
counters from `/sys/class/net/*/statistics/rx_bytes` and `tx_bytes` for every
non-loopback interface. These counters are maintained by the Linux kernel and
include traffic from every user and every process on the host.

For each sample, Nelva computes the byte delta since the previous sample,
divides by the elapsed time to get the instantaneous rate, and upserts the
result into today's row in SQLite:

- `rx_bytes` and `tx_bytes` are summed
- `peak_rx_bps` and `peak_tx_bps` take the maximum observed value
- Counter resets (negative deltas) are ignored

Reports are derived from the daily rows using SQL `SUM` and `MAX` aggregations.

## Requirements

- Linux (uses `/sys/class/net` and systemd)
- Rust toolchain (stable) to build from source
- `cargo-make` for the automated tasks (optional, but recommended)
- Root privileges to install and run the service

## Project layout

```text
nelva/
├── Cargo.toml
├── Makefile.toml
├── LICENSE
├── README.md
├── SECURITY.md
├── nelva.jpg
├── nelva.service
├── deny.toml
├── rust-toolchain.toml
├── .gitignore
└── src/
    ├── main.rs
    ├── config.rs
    ├── db.rs
    ├── monitor.rs
    ├── service.rs
    └── stats.rs

## Build

With Cargo:

```bash
    cargo build --release
```

With cargo-make (install once with cargo install cargo-make):

```bash
    cargo make release
```

Other cargo-make tasks:

    cargo make fmt-check    check formatting
    cargo make clippy       lint with warnings as errors
    cargo make test         run tests
    cargo make audit        audit dependencies for vulnerabilities
    cargo make deny         check licenses, bans, and advisories
    cargo make ci           run fmt-check, clippy, test, and deny
    cargo make dist         create a release tarball in dist/

## Install

Run as root:

    sudo cargo make install

This task performs the following steps in order:

1. Builds the release binary
2. Creates the nelva system group if it does not exist
3. Creates /var/lib/nelva owned by root:nelva with mode 0750
4. Installs /usr/local/bin/nelva
5. Installs /etc/systemd/system/nelva.service
6. Runs systemctl daemon-reload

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

    CREATE TABLE daily_usage (
        date        TEXT PRIMARY KEY NOT NULL,   -- YYYY-MM-DD (local time)
        rx_bytes    INTEGER NOT NULL DEFAULT 0,
        tx_bytes    INTEGER NOT NULL DEFAULT 0,
        peak_rx_bps INTEGER NOT NULL DEFAULT 0,
        peak_tx_bps INTEGER NOT NULL DEFAULT 0
    );

One row per calendar day (local time). The columns map directly to the report:

| Report column | Source                                    |
|---------------|-------------------------------------------|
| Peak BW       | MAX(peak_rx_bps, peak_tx_bps)             |
| Total Used    | SUM(rx_bytes) + SUM(tx_bytes)             |
| Downloaded    | SUM(rx_bytes)                             |
| Uploaded      | SUM(tx_bytes)                             |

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

The nelva binary provides three subcommands:

    nelva run       run the monitor in the foreground (invoked by systemd)
    nelva report    print the usage report (read-only)
    nelva path      show the database and config paths

Common commands:

    sudo systemctl status nelva     check the service state
    sudo systemctl restart nelva    restart the service
    journalctl -u nelva -f          follow the service logs
    nelva --version                 print the version
    nelva path                      show where data is stored

To let a non-root user read reports, add them to the nelva group:

    sudo usermod -aG nelva <username>

They must log out and back in for the group change to take effect. Once added,
they can run:

    nelva report

## Example report

    Nelva data usage report
    ====================================================================================
    Period                 Peak BW     Total Used     Downloaded       Uploaded
    ------------------------------------------------------------------------------------
    Today              2.31 MB/s        412.55 MB      305.20 MB      107.35 MB
    Last 7 days        8.92 MB/s          2.71 GB        1.98 GB        0.73 GB
    This week          8.92 MB/s          2.71 GB        1.98 GB        0.73 GB
    This month        12.44 MB/s          6.18 GB        4.42 GB        1.76 GB
    This year         12.44 MB/s          6.18 GB        4.42 GB        1.76 GB
    ====================================================================================

    Per-date breakdown (most recent 30 days)
    ------------------------------------------------------------------------------------
    2026-03-14         2.31 MB/s        412.55 MB      305.20 MB      107.35 MB
    2026-03-13         8.92 MB/s        934.10 MB      689.75 MB      244.35 MB
    2026-03-12         4.05 MB/s        512.44 MB      370.12 MB      142.32 MB

## Uninstall

Run as root:

    sudo cargo make uninstall

This removes the binary, the systemd unit, and optionally the data directory.

## Security

Nelva runs as root and writes a root-owned database. See SECURITY.md for the
full threat model, the privilege model, the hardening checklist, and what Nelva
does and does not protect against.

Key points:

- The service uses no Linux capabilities (CapabilityBoundingSet is empty)
- The systemd unit enables ProtectSystem=strict, NoNewPrivileges, and PrivateTmp
- The database is 0640 root:nelva and refuses to open symlinked paths
- All SQL uses parameter binding; no user input is formatted into queries
- nelva report opens the database read-only
- Members of the nelva group can read all usage data for the host

## Limitations

- Linux only. Uses /sys/class/net, systemd, and Unix file permissions.
- Host-wide only. Counters cannot tell you which user or process used data.
- Peak bandwidth is the maximum average rate over a poll window, not an
  instantaneous peak.
- Passive measurement. Nelva reads counters; it does not probe the link.
- Dates use local time. Changing the clock or timezone can create or merge rows.

## Automation

The project uses cargo-make instead of CMake. Install it with:

    cargo install cargo-make

Then run tasks with cargo make <task>. See the Makefile.toml file for the full
list.

## Contributing

1. Fork the repository
2. Create a feature branch
3. Run cargo make ci before committing
4. Open a pull request

Please do not open public issues for security vulnerabilities. See SECURITY.md
for the private reporting process.

## License

MIT License. See LICENSE for details.

Copyright (c) 2026 Ntando Khanyile