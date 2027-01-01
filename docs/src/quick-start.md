# Quick Start

Nelva is a system-wide bandwidth monitoring service for Linux. It samples kernel
interface counters, stores daily usage in SQLite, and reports peak bandwidth,
total used, downloads, and uploads.

## Requirements

- Linux with systemd
- Rust stable (1.89+)
- cargo-make (optional but recommended)
- Root access for install and the service

## Build

    cargo build --release

Or with cargo-make:

    cargo make release

## Install

    git clone https://github.com/Cynthefer/Nelva.git
    cd Nelva
    cargo install cargo-make
    sudo cargo make install

The install task creates the nelva group, /var/lib/nelva, the binary, the man
page, and the systemd unit.

## Start

    sudo systemctl enable --now nelva
    sudo systemctl status nelva

## First report

    nelva report

To read reports as a non-root user:

    sudo usermod -aG nelva <username>

Log out and back in, then:

    nelva report

## Common commands

    nelva report --today
    nelva report --week
    nelva report --date 2026-12-29
    nelva report --from 2026-12-20 --to 2026-12-29
    nelva report --json
    nelva report --spark
    nelva status
    nelva doctor
    nelva path

## Next steps

- [Configuration](configuration.md)
- [Threat Model](threat-model.md)
- [FAQ](faq.md)