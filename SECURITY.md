# Security Policy

## Supported Versions

| Version | Supported |
|---------|-----------|
| 0.0.x   | Yes       |

Only the latest 0.0.x release receives security fixes. As the project is
pre-1.0, breaking changes may land at any time.

## Reporting a Vulnerability

Do not open a public issue for security problems.

Report vulnerabilities privately to:

- Email: cynthefer@gmail.com
- GitHub: use the private vulnerability reporting form at
  https://github.com/Cynthefer/Nelva/security/advisories/new

Please include:

1. A description of the issue and its impact.
2. Steps to reproduce (a minimal proof of concept is ideal).
3. The Nelva version (nelva --version) and OS/kernel version.
4. Your assessment of severity, if you have one.

You should receive an acknowledgement within 72 hours. We aim to ship a
fix or mitigation within 14 days for high-severity issues.

We will credit reporters in the release notes unless you ask us not to.

---

## Threat Model

Nelva is a system-wide bandwidth monitor. It runs as root under systemd,
samples kernel interface counters, and writes daily totals to a SQLite
database. This document describes what it protects against and what it
explicitly does not.

### Trust boundaries

    +------------------------------+
    |  Kernel (trusted)            |  /sys/class/net/*/statistics/*
    |                              |  /proc, time, filesystem
    +-------------+----------------+
                  | read
    +-------------v----------------+
    |  nelva service (root)        |  writes /var/lib/nelva/nelva.db
    +-------------+----------------+
                  | writes 0640 root:nelva
    +-------------v----------------+
    |  nelva report (nelva group)  |  reads DB read-only
    +------------------------------+

### Assumed trusted

- The Linux kernel and its network stack.
- The root account and systemd.
- The filesystem under /var/lib/nelva.
- The system clock (jiff::ZonedDateTime::now()).

### Assumed untrusted

- Network peers, including ISPs (see "Limits of measurement" below).
- Non-root local users, including members of the nelva group.
- Any traffic passing through the machine.

---

## Privilege Model

| Component           | Runs as                 | Access to DB |
|---------------------|-------------------------|--------------|
| nelva run (service) | root                    | read + write |
| nelva report        | any user in nelva group | read-only    |
| Everyone else       | -                       | no access    |

Why root? Reading /sys/class/net/*/statistics/* needs no privileges on
Linux. Root is only required so the service can write to /var/lib/nelva
with permissions that other users cannot alter. The systemd unit drops all
capabilities (CapabilityBoundingSet=) and enables full hardening
(ProtectSystem=strict, NoNewPrivileges=true, PrivateTmp=true,
ProtectHome=true, etc.).

nelva run refuses to start if euid != 0. This is a safety net against a
misconfigured unit; it is not a security boundary by itself.

### Commands added in v0.0.3

- nelva backup --out PATH: read-only VACUUM INTO; requires read access,
  runnable by the nelva group. Destination must be writable by the caller.
- nelva restore --from PATH: requires root; stops the service, verifies the
  backup with PRAGMA integrity_check, replaces the live database, restarts
  the service.
- nelva vacuum: opens the DB as writer; requires root.
- nelva doctor: checks permissions, DB state, freshness, systemd; some
  checks are skipped if systemd is unavailable.

---

## Files and Permissions

After sudo cargo make install:

| Path                              | Owner      | Mode |
|-----------------------------------|------------|------|
| /var/lib/nelva                    | root:nelva | 0750 |
| /var/lib/nelva/nelva.db           | root:nelva | 0640 |
| /var/lib/nelva/nelva.db-wal       | root:nelva | 0640 |
| /var/lib/nelva/nelva.db-shm       | root:nelva | 0640 |
| /var/lib/nelva/config.json        | root:nelva | 0640 |
| /usr/local/bin/nelva              | root:root  | 0755 |
| /etc/systemd/system/nelva.service | root:root  | 0644 |

Implications of group read access: any user added to the nelva group can
read the entire usage history. Treat nelva group membership as equivalent
to "can see this host's bandwidth usage". Do not add untrusted users to it.

---

## What Nelva Does Protect Against

- SQL injection - all queries use parameter binding (params![], ?1). No user
  input is ever formatted into SQL. LIMIT is bound as a parameter, not
  interpolated.
- Database file tampering by non-root users - the DB is 0640 root:nelva
  and lives in a 0750 directory; only root can write it.
- Symlink attacks on the database - Db::open refuses to open a path whose
  symlink_metadata reports a symlink, closing the "swap nelva.db for a
  link to /etc/shadow" class of bug.
- Counter resets / wraparound - interface counters that go backwards
  (interface bounce, 32-bit wrap) are ignored rather than being recorded
  as a giant spike.
- Config race conditions - config.json is written to a temp file and
  renamed; partial writes are impossible.
- Corrupted database - PRAGMA integrity_check runs on every open and
  aborts if the file is malformed.
- Maliciously crafted DB rows - integer columns are read via
  u64::try_from(i64); a negative value in rx_bytes errors out instead of
  silently becoming a huge unsigned number.
- Concurrency between writer and readers - WAL mode plus a 2-second
  busy_timeout lets nelva report run while the service is writing without
  either side failing.
- Unbounded resource growth - retain_days is validated to 1..=3650; rows
  outside the window are pruned hourly.
- Regressions in the SQL-injection surface - the CI runs cargo clippy with
  warnings as errors and cargo deny check on every push.
- Vulnerable or yanked dependencies - cargo audit and cargo deny run in
  CI; deny.toml denies wildcard dependencies and unmaintained advisories.
- Unsafe code - nelva contains no unsafe blocks. Effective UID is read by
  parsing /proc/self/status rather than calling libc::geteuid(). Semgrep
  enforces this with a custom nelva-no-unsafe rule.
- Unmaintained dependencies - chrono has been replaced with jiff, and
  rusqlite is pinned to 0.41+ (libsqlite3-sys 0.39+) to fix
  RUSTSEC-2026-0459 (CVE-2026-119375).
- Backup integrity on restore - nelva restore opens the backup read-only
  and runs PRAGMA integrity_check before replacing the live database.

---

## What Nelva Does Not Protect Against

### 1. A compromised kernel

Nelva reads its numbers from /sys/class/net. A kernel that lies about
interface byte counters will produce a database that lies. There is no
cross-check against an independent source.

### 2. A compromised root account

Anyone with root can edit /var/lib/nelva/nelva.db directly with sqlite3,
fabricate history, backdate rows, or delete the database. Nelva has no
signing, hash chain, or remote attestation. If the database is used for
billing or compliance, it must be backed up and integrity-checked out of
band.

### 3. A changed system clock

jiff::ZonedDateTime::now() is trusted. An attacker who can set the system
clock can write to any date in daily_usage. There is no monotonicity check.

### 4. On-path network manipulation

Nelva is passive - it reads counters, it does not probe the link. An ISP
cannot fabricate bytes that were not transmitted (the kernel counters only
increment on real traffic), but it can silently shape or throttle traffic
while reporting "normal" counters. Nelva cannot detect that the link is
being degraded.

If you need to defend against this, you must run an active measurement tool
(e.g. iperf3, speedtest) against a server you trust and compare. Nelva does
not do that.

### 5. Per-user or per-process attribution

The kernel interface counters are host-wide. They cannot tell you "user
alice used 3 GB today" or "firefox used 200 MB this hour". If you need
that, you need a different mechanism:

- nftables per-UID counters - meta skuid counters in a kernel table.
  Requires CAP_NET_ADMIN and a custom nftables ruleset.
- eBPF - a cgroup_skb program incrementing a per-UID map (kernel >= 5.7).
- Per-process accounting - net_cls cgroup plus a classifier.

Nelva currently implements none of these. Do not rely on its output for
per-user billing or fair-use enforcement.

### 6. Traffic on other hosts

Nelva measures this machine's interfaces only. It has no visibility into
bridged, routed, or forwarded traffic that does not traverse a monitored
interface (e.g. VM traffic on a veth that is not accounted for, or traffic
bypassed at the NIC level via SR-IOV).

### 7. Root-less operation with the current database

The database is root-owned by design. Running the service as a non-root
user is not supported; nelva run will refuse. If you need unprivileged
operation, you must change the DB path, change the unit's User=, and
accept that the file can then be modified by that user.

### 8. The nelva group

Group members can read all usage data for all users of the host. This is
intentional (that is what "system-wide reporting" means) but it must be
treated as privileged information. Do not add users to nelva casually. In
particular:

- Do not add nogroup, nobody, or other catch-all accounts.
- Do not add systemd service users.
- Do not add users whose shells are exposed to untrusted commands
  (e.g. CI runners) unless you accept that they can read usage history.

### 9. Denial of service from the local machine

A local attacker can:

- Flood the network so the database grows to retain_days rows quickly.
  Bounded, but the file can still grow to a few hundred KB.
- Fill /var/lib/nelva (needs root or quota bypass) to make writes fail.
  The service logs a warning and continues.
- Send SIGSTOP to the service (requires root).

None of these are considered vulnerabilities.

### 10. Logging

The service logs to the systemd journal as root. Log lines contain:
interface names, poll interval, retention, and errors. They do not contain
byte counts or usage data - that stays in the database. Journal access is
governed by the system's normal permissions.

---

## Hardening Checklist

When deploying Nelva, verify:

- [ ] /var/lib/nelva is 0750 root:nelva.
- [ ] /var/lib/nelva/nelva.db and sidecar files are 0640 root:nelva.
- [ ] The systemd unit has NoNewPrivileges=true, ProtectSystem=strict,
      ProtectHome=true, CapabilityBoundingSet=.
- [ ] nelva group membership is reviewed - no catch-all accounts.
- [ ] Root login is restricted to trusted administrators.
- [ ] A backup of /var/lib/nelva/nelva.db is taken regularly if the data
      matters (e.g. sqlite3 ... ".backup /path/to/backup.db" or
      sudo nelva backup --out /path/to/backup.db).
- [ ] cargo make ci passes on the deployed revision (fmt, clippy, test,
      deny, semgrep).

If any of these is not true, treat the deployment as having reduced
security guarantees.

---

## Known Limitations (non-security)

These are documented here because users often misread them as security
guarantees:

- Byte counts are approximate. Kernel counters are exact per interface,
  but the polling interval means a spike shorter than poll_interval_secs
  may be attributed to the wrong second, and therefore the wrong "peak".
- Peak bandwidth is per-day, not per-second. peak_rx_bps and peak_tx_bps
  are the maximum average rate over any single poll window in that day,
  not a true instantaneous peak.
- Peak timestamps are approximate. daily_usage stores peak_rx_at and
  peak_tx_at (ISO-8601 local time) recorded when the peak rate was observed.
  The timestamp marks the end of the poll window that produced the peak,
  accurate to poll_interval_secs (default 5 seconds). Rows migrated from
  older databases have NULL peak timestamps.
- Interface exclusions by default. Nelva excludes lo, docker*, veth*,
  vnet*, tap*, and br-* from host-wide totals. On hosts running VMs or
  containers this prevents double-counting; if you need every interface
  included, set exclude_interfaces to ["*"] in config.json.
- Local time. Dates and peak timestamps use the local timezone at the
  moment of recording. Changing the timezone or the clock can create or
  merge rows. Use --utc on nelva report to display times in UTC.
- Month and year boundaries use ISO weeks for "this week" and calendar
  months for "this month". "This year" is the calendar year.

---

## Incident Response

If you believe the deployed Nelva database has been tampered with:

1. Stop the service: sudo systemctl stop nelva.
2. Preserve the evidence: copy /var/lib/nelva/nelva.db* to a safe location
   before running PRAGMA integrity_check or any other tool.
3. Run sqlite3 /path/to/copy/nelva.db "PRAGMA integrity_check;". If the
   result is not ok, the file is corrupt or was deliberately modified in a
   way SQLite can detect. If it is ok, assume it can still have been edited
   by a root-level attacker - SQLite cannot detect semantically valid edits.
4. Compare with backups. If you have historical backups, diff the rows.
   sqlite3 ... ".dump" on both and diff the output.
5. Rebuild the DB from trusted backups if tampering is confirmed, then
   restart the service: sudo systemctl start nelva.

There is no cryptographic mechanism to detect a root-level editor. If
tamper-evidence matters, wrap the database in an append-only log or hash
chain - this is out of scope for v0.x.

---

## Changes to This Document

Material changes to the threat model or the security properties of Nelva
will be listed in the release notes for the version that introduces them.