# Configuration

Nelva reads its config from `/var/lib/nelva/config.json`. Override the directory
with `NELVA_DATA_DIR`.

The file is created on first run with `_comment` keys documenting each field.

## Fields

### poll_interval_secs

Seconds between counter samples. Default 5. Valid range 1..=3600.

Lower values give sharper peak-rate detection at the cost of more SQLite writes
per day. 1 second is acceptable on a fast SSD; 5 seconds is the balanced default.

### retain_days

Days of daily buckets to keep. Default 400. Valid range 1..=3650.

Rows older than this are pruned hourly by the service. Keep >365 to make
"this year" accurate across New Year.

### exclude_interfaces

List of glob patterns for interfaces to skip when summing host-wide totals.
Default:

    ["lo", "docker*", "veth*", "vnet*", "tap*", "br-*"]

Why: on hosts running VMs or containers, the same traffic appears on both the
physical NIC and a virtual interface (`veth*`, `vnet*`, `docker*`, `br-*`).
Summing both double-counts. Excluding virtual interfaces by default gives a
realistic physical-link total.

Pattern syntax:

- exact name: `"eth0"`
- trailing wildcard: `"veth*"` matches anything starting with `veth`
- `"*"` matches everything (disables exclusions)

To include every interface, set:

    "exclude_interfaces": ["*"]

### plan_gb

Optional monthly data plan in GiB. 0 disables plan tracking.

When > 0, `nelva report` prints:

    Plan: 45.20 GB of 100.00 GB used (54.80 GB remaining, resets day 1)

### plan_reset_day

Day of month the plan resets. Default 1. Valid range 1..=28.

### color

Colour output mode: `"auto"`, `"always"`, or `"never"`.

`auto` respects the `NO_COLOR` environment variable.

## Example

    {
      "_comment_poll_interval_secs": "Seconds between counter samples (1..=3600). Default 5.",
      "poll_interval_secs": 5,
      "_comment_retain_days": "Days of daily buckets to keep (1..=3650). Default 400.",
      "retain_days": 400,
      "_comment_exclude_interfaces": "Interface glob patterns skipped when summing host-wide totals. Use [\"*\"] to include all interfaces.",
      "exclude_interfaces": ["lo", "docker*", "veth*", "vnet*", "tap*", "br-*"],
      "_comment_plan_gb": "Optional monthly data plan in GiB. 0 disables plan tracking.",
      "plan_gb": 100.0,
      "_comment_plan_reset_day": "Day of month the plan resets (1..=28). Default 1.",
      "plan_reset_day": 1,
      "_comment_color": "Colour mode: auto | always | never.",
      "color": "auto"
    }

After editing, restart the service:

    sudo systemctl restart nelva