# Release v0.0.3

**Release Date:** January 2, 2027  
**Author:** Ntando Khanyile  
**License:** MIT  
**Repository:** https://github.com/Cynthefer/Nelva

## Highlights

- Virtual interface exclusions by default (`lo`, `docker*`, `veth*`, `vnet*`, `tap*`, `br-*`) to prevent double-counting on VM and container hosts
- Schema versioning with `schema_version` table
- `nelva doctor` self-check covering permissions, DB state, freshness, and systemd
- Operational commands: `backup`, `restore`, `vacuum`, `whoami`, `list-interfaces`
- Reporting polish: time shortcuts, bar chart, sparkline, Prometheus output, `--compare`, plan tracking, `--quiet`/`--verbose`, colour output, `--pager`
- Rate-limited warnings with suppressed-count logging
- Commented config template with `_comment` keys and `config.example.json`
- Documentation: `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, issue and PR templates

## Upgrade from v0.0.2

    git pull
    sudo cargo make install
    sudo systemctl restart nelva

The service performs the migration automatically on first start: it adds the
`schema_version` table (and records version 1) and keeps existing data intact.

## Notes

- Existing `config.json` files without the new fields get sensible defaults:
  `plan_gb = 0`, `plan_reset_day = 1`, `color = "auto"`, and the default
  exclusion list.
- The report table has new columns (bar chart and share percentage) and a wider
  separator; terminals under 100 columns may wrap — widen the window or use
  `--total-only`.
- `--pager` pipes output through `less -R` on a TTY.

## Checksums

See `nelva-0.0.3.tar.gz.sha256` attached to this release.

## Changelog

See [CHANGELOG.md](../../CHANGELOG.md).