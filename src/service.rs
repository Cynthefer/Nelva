//! Background monitoring service loop.

use anyhow::{Context, Result};
use jiff::ZonedDateTime;
use log::{info, warn};
use std::time::{Duration, Instant};
use tokio::time::sleep;

use crate::{config, db::Db, monitor};

/// Read the effective UID without `unsafe` by parsing `/proc/self/status`.
///
/// Returns an error if the file cannot be read or the `Uid:` line is missing.
pub fn effective_uid() -> Result<u32> {
    let status =
        std::fs::read_to_string("/proc/self/status").context("reading /proc/self/status")?;
    for line in status.lines() {
        if let Some(rest) = line.strip_prefix("Uid:") {
            let mut it = rest.split_whitespace();
            let _real = it.next();
            if let Some(eff) = it.next() {
                return eff
                    .parse::<u32>()
                    .context("parsing effective uid from /proc/self/status");
            }
        }
    }
    anyhow::bail!("Uid line missing from /proc/self/status");
}

/// Return the system hostname, or `"unknown"` if it cannot be read.
pub fn hostname() -> String {
    std::fs::read_to_string("/proc/sys/kernel/hostname")
        .map(|s| s.trim().to_string())
        .unwrap_or_else(|_| "unknown".to_string())
}

/// Format the current time as `YYYY-MM-DD HH:MM:SS` with zone abbreviation.
///
/// When `utc` is true, the timestamp is in UTC with a `UTC` suffix.
pub fn format_now(utc: bool) -> String {
    if utc {
        ZonedDateTime::now()
            .with_time_zone(jiff::tz::TimeZone::UTC)
            .strftime("%Y-%m-%d %H:%M:%S UTC")
            .to_string()
    } else {
        ZonedDateTime::now()
            .strftime("%Y-%m-%d %H:%M:%S %Z")
            .to_string()
    }
}

/// Run the background monitoring loop.
///
/// Must be executed as root. Opens the database in writer mode (which runs
/// schema migrations), samples interface counters on `poll_interval_secs`,
/// upserts samples into `daily_usage` and `interface_usage`, and prunes old
/// rows once per hour.
pub async fn run() -> Result<()> {
    let cfg = config::load()?;
    cfg.validate()?;

    let euid = effective_uid()?;
    if euid != 0 {
        anyhow::bail!(
            "nelva run must be executed as root (euid={euid}); \
             use the systemd service or sudo nelva run"
        );
    }

    let host = hostname();
    let started_at = format_now(false);
    info!("Host: {host}  |  User: root (uid {euid})  |  Time: {started_at}");
    info!(
        "nelva starting (poll {}s, retain {}d)",
        cfg.poll_interval_secs, cfg.retain_days
    );

    let db = Db::open_writer()?;

    let mut prev = monitor::snapshot()?;
    let mut names: Vec<_> = prev.keys().cloned().collect();
    names.sort();
    info!("accounting interfaces: {}", names.join(", "));

    let mut prev_tick = Instant::now();
    let interval = Duration::from_secs(cfg.poll_interval_secs);
    let mut prune_tick = Instant::now();

    loop {
        sleep(interval).await;

        match monitor::snapshot() {
            Ok(curr) => {
                let elapsed = prev_tick.elapsed().as_secs_f64().max(0.5);
                let (rx, tx) = monitor::diff(&prev, &curr);

                if rx > 0 || tx > 0 {
                    let rx_bps = (rx as f64 / elapsed) as u64;
                    let tx_bps = (tx as f64 / elapsed) as u64;

                    let now = ZonedDateTime::now();
                    let sample_at = now.strftime("%Y-%m-%dT%H:%M:%S").to_string();
                    let today = now.date();

                    if let Err(e) = db.add_sample(today, rx, tx, rx_bps, tx_bps, &sample_at) {
                        warn!("db write failed: {e:#}");
                    }

                    for (iface, curr_c) in &curr {
                        if let Some(prev_c) = prev.get(iface) {
                            let irx = curr_c.rx_bytes.saturating_sub(prev_c.rx_bytes);
                            let itx = curr_c.tx_bytes.saturating_sub(prev_c.tx_bytes);
                            if irx > 0 || itx > 0 {
                                let irx_bps = (irx as f64 / elapsed) as u64;
                                let itx_bps = (itx as f64 / elapsed) as u64;
                                if let Err(e) = db.add_interface_sample(
                                    today, iface, irx, itx, irx_bps, itx_bps, &sample_at,
                                ) {
                                    warn!("iface write failed ({iface}): {e:#}");
                                }
                            }
                        }
                    }
                }

                prev = curr;
                prev_tick = Instant::now();
            }
            Err(e) => warn!("snapshot failed: {e:#}"),
        }

        if prune_tick.elapsed() >= Duration::from_secs(3600) {
            if let Err(e) = db.prune(cfg.retain_days) {
                warn!("prune failed: {e:#}");
            }
            prune_tick = Instant::now();
        }
    }
}
