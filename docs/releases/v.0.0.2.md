# Release v0.0.2

**Release Date:** TBD  
**Author:** Ntando Khanyile  
**License:** MIT  
**Repository:** https://github.com/Cynthefer/Nelva

## Highlights

- Query specific dates and ranges (`--date`, `--from`, `--to`, `--since`)
- Peak bandwidth now records the time of day the peak occurred
- CLI headers show host, user, and timestamp (`--utc` supported)
- New output modes: `--json`, `--csv`, `--total-only`
- New subcommands: `status`, `export`, `prune`, `version`, `completions`
- Per-interface tracking (`--iface`) stored in `interface_usage`
- SQLite upgraded to 3.54.1 (fixes RUSTSEC-2026-0459)
- `chrono` replaced by `jiff` (fixes RUSTSEC-2026-0543)
- No `unsafe` blocks; Semgrep and cargo-deny enforced in CI
- Schema auto-migrates from v0.0.1 on first service start

## Database Migration

Opening the database as writer (i.e. starting the service once after upgrading)
adds `peak_rx_at` and `peak_tx_at` to `daily_usage` and creates
`interface_usage`. Existing rows are preserved; peak timestamps remain `NULL`
for days recorded under v0.0.1.

## Upgrade

```bash
git pull
sudo cargo make install
sudo systemctl restart nelva
```