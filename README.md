# Nelva

![Nelva Logo](nelva.jpg)

![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)
![Version: 0.0.3](https://img.shields.io/badge/version-0.0.3-informational.svg)
![Platform: Linux](https://img.shields.io/badge/platform-Linux-lightgrey.svg)
![Rust](https://img.shields.io/badge/rust-stable-orange.svg)
![Backend: SQLite](https://img.shields.io/badge/backend-SQLite-003B57.svg)
![Build: cargo-make](https://img.shields.io/badge/build-cargo--make-green.svg)
![Security: Semgrep](https://img.shields.io/badge/security-Semgrep-blueviolet.svg)
![CI](https://github.com/Cynthefer/Nelva/actions/workflows/ci.yml/badge.svg)

A system-wide bandwidth monitoring service written in Rust, backed by SQLite.

- Author: Ntando Khanyile
- Repository: [github.com/Cynthefer/Nelva](https://github.com/Cynthefer/Nelva)
- License: MIT
- Version: 0.0.3
- Last Updated: January 2, 2027

Nelva runs as a background service, samples host-wide network interface counters,
and records daily bandwidth usage in a SQLite database. It tracks data across all
accounts on the machine and reports peak bandwidth (with the time it occurred),
total data used, total downloads, and total uploads for today, the past 7 days,
the current week, the current month, and the current year — with a per-date
breakdown, date/range queries, and operational commands.

## Features

- Runs as a background service managed by systemd
- Records bandwidth across all accounts and interfaces (host-wide counters)
- Excludes virtual and container interfaces by default to avoid double-counting
- Stores one row per day in SQLite (WAL mode) with schema versioning
- Tracks peak download/upload bandwidth (bytes/sec) and when each peak occurred
- Tracks total data used, total downloaded, and total uploaded per day
- Reports today, last 7 days, this week, this month, and this year
- Per-date breakdown with usage bars, share percentage, and average per day
- Query a single date (--date) or a range (--from/--to, --since)
- Time shortcuts: --today, --yesterday, --week, --last-week, --month, --last-month, --year
- --json, --csv, and --prometheus output modes
- --spark for a 30-day sparkline, --compare for period comparisons
- --top N for the highest-usage days, --iface for a single interface
- Optional monthly data plan tracking (plan_gb, plan_reset_day)
- Operational commands: status, doctor, whoami, list-interfaces, backup, restore, vacuum, prune
- Read-only report command for members of the nelva group
- Zero unsafe code; automated build, test, audit, and install via cargo-make

## How it works

On each poll interval (5 seconds by default), Nelva reads the cumulative byte
counters from /sys/class/net/*/statistics/rx_bytes and tx_bytes for every
non-excluded interface. These counters are maintained by the Linux kernel and
include traffic from every user and every process on the host.

For each sample, Nelva computes the byte delta since the previous sample,
divides by the elapsed time to get the instantaneous rate, and upserts the
result into today's row in SQLite:

- rx_bytes and tx_bytes are summed
- peak_rx_bps and peak_tx_bps take the maximum observed value
- peak_rx_at and peak_tx_at record when the peak occurred
- Counter resets (negative deltas) are ignored

Reports are derived from the daily rows using SQL SUM and MAX aggregations.

## Interface exclusions

By default Nelva excludes lo, docker*, veth*, vnet*, tap*, and br-* from
host-wide totals. Without this, hosts running VMs or containers would
double-count the same traffic (once on the physical NIC, once on the virtual
interface). Configure exclude_interfaces in /var/lib/nelva/config.json:

    "exclude_interfaces": ["lo", "docker*", "veth*", "vnet*", "tap*", "br-*"]

Set it to ["*"] (or []) to include every interface.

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
    ├── CHANGELOG.md
    ├── RELEASE.md
    ├── config.example.json
    ├── CONTRIBUTING.md
    ├── CODE_OF_CONDUCT.md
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
    │       ├── v0.0.1.md
    │       ├── v0.0.2.md
    │       └── v0.0.3.md
    ├── .github/
    │   ├── workflows/
    │   │   ├── ci.yml
    │   │   └── release.yml
    │   ├── ISSUE_TEMPLATE/
    │   │   ├── bug.md
    │   │   └── feature.md
    │   └── PULL_REQUEST_TEMPLATE.md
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

    CREATE TABLE IF NOT EXISTS schema_version (
        version    INTEGER PRIMARY KEY,
        applied_at TEXT NOT NULL
    );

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
interface in interface_usage. schema_version records which migrations ran.

Columns map directly to the report:

| Report column | Source                                      |
|---------------|---------------------------------------------|
| Peak BW       | MAX(peak_rx_bps, peak_tx_bps) + timestamp   |
| Total Used    | SUM(rx_bytes) + SUM(tx_bytes)               |
| Download      | SUM(rx_bytes)                               |
| Upload        | SUM(tx_bytes)                               |

Older databases are migrated automatically when the service opens them as writer.

## Configuration

The config file /var/lib/nelva/config.json is created with defaults and
_comment keys on first run:

    {
      "_comment_poll_interval_secs": "Seconds between counter samples (1..=3600). Default 5.",
      "poll_interval_secs": 5,
      "_comment_retain_days": "Days of daily buckets to keep (1..=3650). Default 400.",
      "retain_days": 400,
      "_comment_exclude_interfaces": "Interface glob patterns skipped when summing host-wide totals. Use [\"*\"] to include all interfaces.",
      "exclude_interfaces": ["lo", "docker*", "veth*", "vnet*", "tap*", "br-*"],
      "_comment_plan_gb": "Optional monthly data plan in GiB. 0 disables plan tracking.",
      "plan_gb": 0.0,
      "_comment_plan_reset_day": "Day of month the plan resets (1..=28). Default 1.",
      "plan_reset_day": 1,
      "_comment_color": "Colour mode: auto | always | never.",
      "color": "auto"
    }

Fields:

- poll_interval_secs: seconds between counter samples (1..=3600)
- retain_days: days of daily buckets to retain (1..=3650)
- exclude_interfaces: interface glob patterns to skip (trailing * supported; "*" includes all)
- plan_gb: optional monthly data plan in GiB (0 disables)
- plan_reset_day: day of month the plan resets (1..=28)
- color: auto | always | never

A standalone template is available as config.example.json. To change a setting,
edit the file and restart the service:

    sudo systemctl restart nelva

## Plan tracking

If plan_gb > 0, nelva report prints how much of the monthly plan has been used
and what remains:

    Plan: 12.40 GB of 100.00 GB used (87.60 GB remaining, resets day 1)

## Usage

    nelva run                                         run monitor (systemd)
    nelva report                                      default report
    nelva report --today                              shortcuts: --yesterday, --week, --last-week,
                                                      --month, --last-month, --year
    nelva report --date 2026-12-29                    single date
    nelva report --from 2026-12-20 --to 2026-12-29    date range
    nelva report --since 2026-12-25                   from date to today
    nelva report --json                               JSON output
    nelva report --csv                                CSV output
    nelva report --prometheus                         Prometheus textfile
    nelva report --spark                              sparkline
    nelva report --compare yesterday                  compare vs yesterday or last-week
    nelva report --top 10                             top days
    nelva report --iface eth0                         single interface
    nelva report --quiet                              suppress header
    nelva report --verbose                            extra detail
    nelva report --color always                       force colour (respects NO_COLOR)
    nelva report --pager                              pipe through less -R on TTY
    nelva status                                      summary
    nelva doctor                                      self-check (PASS/FAIL per check)
    nelva whoami                                      capabilities
    nelva list-interfaces                             recorded interfaces + last seen
    nelva export --from 2026-12-01 --to 2026-12-29 --out history.csv
    sudo nelva backup --out /var/backups/nelva.db
    sudo nelva restore --from /var/backups/nelva.db
    sudo nelva vacuum
    sudo nelva prune --days 30
    nelva path                                        paths
    nelva version                                     version + git + build date
    nelva completions bash                            shell completions

To let a non-root user read reports, add them to the nelva group:

    sudo usermod -aG nelva <username>

They must log out and back in for the group change to take effect.

## Example report

    Nelva data usage report
    Host: fedora  |  User: root  |  Time: 2026-12-29 22:11:41 SAST
    Date: 2026-12-28
    ==================================================================================================
    Period                          Peak BW         Used     Download       Upload  Usage            Share
    --------------------------------------------------------------------------------------------------
    Today               12.68 MB/s at 19:14         7.95 GB      6.74 GB      1.21 GB
    Last 7 days         14.20 MB/s at 08:30        21.40 GB     18.10 GB      3.30 GB
    This week           14.20 MB/s at 08:30        21.40 GB     18.10 GB      3.30 GB
    This month          15.80 MB/s at 03:12        45.20 GB     38.10 GB      7.10 GB
    This year           15.80 MB/s at 03:12        45.20 GB     38.10 GB      7.10 GB
    ==================================================================================================

    Comparison: today 7.95 GB vs yesterday = +1.20 GB
    Plan: 45.20 GB of 100.00 GB used (54.80 GB remaining, resets day 1)

    Per-date breakdown (most recent 30 days)
    Period                          Peak BW         Used     Download       Upload  Usage            Share
    --------------------------------------------------------------------------------------------------
    2026-12-28          12.68 MB/s at 19:14         7.95 GB      6.74 GB      1.21 GB  ################ 35.1%
    2026-12-27           9.10 MB/s at 11:02         6.75 GB      5.80 GB      0.95 GB  #############    29.8%
    2026-12-26           6.40 MB/s at 21:45         4.10 GB      3.40 GB      0.70 GB  ########         18.1%
    --------------------------------------------------------------------------------------------------
    Average per day: 6.27 GB
    Sparkline: ▁▂▄▆█▇▅▃▂▁▂▄▅▆▇█

## Timestamps

Every command that prints output includes a header line:

    Host: fedora  |  User: root  |  Time: 2026-12-29 22:11:41 SAST

Use --utc on nelva report or nelva path to display the header time and peak
timestamps in UTC instead of local time.

## Diagnostics

If the service appears to be running but no data is recorded:

    nelva doctor

Checks:

- Data directory permissions (0750 root:nelva)
- Database file permissions (0640 root:nelva)
- Effective UID (root)
- Database readable and initialized
- Schema version up to date, no pending migrations
- Last sample fresh (within 5 × poll_interval_secs)
- Database writable
- systemd service active and enabled

Each check prints PASS or FAIL; the command exits non-zero if any check fails.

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
- restore verifies the backup with PRAGMA integrity_check before replacing
- Members of the nelva group can read all usage data for the host

## Limitations

- Linux only. Uses /sys/class/net, systemd, and Unix file permissions.
- Host-wide only. Counters cannot tell you which user or process used data.
- Peak bandwidth is the maximum average rate over a poll window, not an
  instantaneous peak. Timestamps mark the end of that poll window.
- Passive measurement. Nelva reads counters; it does not probe the link.
- Local time. Changing the clock or timezone can create or merge rows.
  Use --utc to display in UTC.
- Report table is 98 characters wide. Widen the terminal or use --total-only.

## FAQ

### Why is my total higher than my ISP says?

Kernel interface counters include all traffic on the interface, including
retransmissions, protocol overhead, and traffic from every user and process on
the machine. ISPs bill at the IP or link layer with their own accounting and may
exclude some traffic, round differently, or apply caps. The two figures will
never match exactly. Use nelva report to understand your own machine's traffic,
not as a billing oracle.

### Why does my VM host show double the traffic?

Before v0.0.3, traffic was summed across all interfaces including veth*, vnet*,
docker*, and br-*. That double-counts traffic passing through a bridge. v0.0.3
excludes those patterns by default. If you still see inflated totals, check
exclude_interfaces in config.json.

### Why is peak bandwidth not what speedtest shows?

Peak bandwidth is the maximum average rate over a single poll window (default
5 seconds), not an instantaneous peak. Short bursts under the poll window are
averaged out. If you need sharper peaks, lower poll_interval_secs (1 gives
sub-second accuracy at the cost of 5× more SQLite writes).

## Automation

The project uses cargo-make instead of CMake. Install it with:

    cargo install cargo-make

Then run tasks with cargo make <task>. See Makefile.toml for the full list.

## Contributing

1. Fork [github.com/Cynthefer/Nelva](https://github.com/Cynthefer/Nelva)
2. Create a feature branch
3. Run cargo make ci before committing
4. Open a pull request

See [CONTRIBUTING.md](CONTRIBUTING.md) for details. Please do not open public
issues for security vulnerabilities. See [SECURITY.md](SECURITY.md) for the
private reporting process.

## License

MIT License. See [LICENSE](LICENSE) for details.

Copyright (c) 2025–2027 Ntando Khanyile