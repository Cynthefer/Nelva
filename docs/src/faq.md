# FAQ

## Why is my total higher than my ISP says?

Kernel interface counters include all traffic on the interface, including
retransmissions, protocol overhead, and traffic from every user and process on
the machine. ISPs bill at the IP or link layer with their own accounting and
may exclude some traffic, round differently, or apply caps. The two figures
will never match exactly. Use nelva report to understand your own machine's
traffic, not as a billing oracle.

## Why does my VM host show double the traffic?

Before v0.0.3, traffic was summed across all interfaces including veth*, vnet*,
docker*, and br-*. That double-counts traffic passing through a bridge. v0.0.3
excludes those patterns by default. If you still see inflated totals, check
exclude_interfaces in config.json.

## Why is peak bandwidth not what speedtest shows?

Peak bandwidth is the maximum average rate over a single poll window (default
5 seconds), not an instantaneous peak. Short bursts under the poll window are
averaged out. If you need sharper peaks, lower poll_interval_secs (1 gives
sub-second accuracy at the cost of 5x more SQLite writes).

## Does Nelva work on macOS or BSD?

Not yet. Nelva is Linux-only because it reads /sys/class/net and uses systemd.
Cross-platform support is deferred to v1.0.0. The SQLite layer, date handling,
and report formatter are portable; only monitor.rs and the service integration
are Linux-specific.

## Can I see per-user usage?

Not currently. Kernel interface counters are host-wide and cannot tell you
which user or process generated the traffic. Per-UID attribution needs
nftables skuid counters or an eBPF cgroup program and is out of scope for 0.x.

## Where is the database stored?

/var/lib/nelva/nelva.db (SQLite, WAL mode). Override the directory with
NELVA_DATA_DIR.

## How do I back up and restore?

    sudo nelva backup --out /var/backups/nelva.db
    sudo nelva restore --from /var/backups/nelva.db

backup uses VACUUM INTO for a consistent copy while the service runs. restore
verifies the backup with PRAGMA integrity_check before replacing the live DB.

## How do I check if the service is healthy?

    nelva doctor

Prints PASS/FAIL for data directory permissions, DB file permissions, effective
UID, DB readability, schema version, pending migrations, last-sample freshness,
DB writability, and systemd state. Exits non-zero if any check fails.

## How do I let a user read reports without root?

    sudo usermod -aG nelva <username>

They must log out and back in. After that:

    nelva report

Group members can read all usage data on the host. Treat the group as
privileged.

## Why is the report table wider than my terminal?

The table is 98 characters wide (with the bar chart and share percentage).
Widen the terminal to 100+ columns or use:

    nelva report --total-only

for a narrower summary.