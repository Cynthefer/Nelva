# Threat Model

Nelva runs as root under systemd, samples kernel interface counters, and writes
daily totals to a SQLite database. This page summarises what it protects
against and what it does not. The full policy lives in `SECURITY.md` at the
repository root.

## Trust boundaries

    Kernel (trusted)
        |  /sys/class/net/*/statistics/*
        v
    nelva service (root)
        |  writes /var/lib/nelva/nelva.db (0640 root:nelva)
        v
    nelva report (nelva group)
        reads DB read-only

Assumed trusted: the Linux kernel, root, systemd, the filesystem under
/var/lib/nelva, the system clock.

Assumed untrusted: network peers including ISPs, non-root local users
including the nelva group, traffic passing through the machine.

## What Nelva protects against

- SQL injection - all queries use parameter binding
- DB file tampering by non-root users - 0640 root:nelva inside 0750 dir
- Symlink attacks on the DB file - symlinked paths refused
- Counter resets / wraparound - negative deltas ignored
- Config write races - temp file + rename
- Corrupted DB - integrity check on every open
- Malicious DB rows - checked u64 conversion
- Writer/reader concurrency - WAL + busy_timeout
- Unbounded growth - retain_days validated, pruned hourly
- Vulnerable dependencies - cargo audit + cargo deny in CI
- Unsafe code - none; Semgrep enforces a no-unsafe rule
- Backup integrity on restore - PRAGMA integrity_check before replacing

## What Nelva does not protect against

1. A compromised kernel - a lying kernel produces a lying database.
2. A compromised root account - root can edit the database directly.
3. A changed system clock - dates can be fabricated or merged.
4. On-path manipulation - Nelva is passive; an ISP can shape or throttle
   without Nelva noticing.
5. Per-user or per-process attribution - counters are host-wide.
6. Traffic on other hosts - only this machine's interfaces are measured.
7. Root-less operation - the DB is root-owned by design.
8. The nelva group - members can read all usage data.
9. Local DoS - network flooding, disk fill, SIGSTOP.
10. Logging - journal lines contain metadata, not usage bytes.

## Privilege model

- nelva run (service): root, read+write DB
- nelva report: nelva group, read-only DB
- nelva backup --out PATH: nelva group (read-only VACUUM INTO)
- nelva restore --from PATH: root, stops service, verifies integrity, replaces DB, restarts
- nelva vacuum: root, opens DB as writer
- nelva doctor: permissions, DB state, freshness, systemd

The systemd unit drops all capabilities (CapabilityBoundingSet=) and enables
ProtectSystem=strict, NoNewPrivileges, PrivateTmp, ProtectHome.