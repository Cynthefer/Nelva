use anyhow::Result;
use chrono::Local;
use log::{info, warn};
use std::time::{Duration, Instant};
use tokio::time::sleep;

use crate::{config, db::Db, monitor};

pub async fn run() -> Result<()> {
    let cfg = config::load()?;
    cfg.validate()?;

    let euid = unsafe { libc::geteuid() };
    info!("nelva starting as uid {euid} (poll {}s, retain {}d)",
          cfg.poll_interval_secs, cfg.retain_days);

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
                    let today = Local::now().date_naive();
                    if let Err(e) = db.add_sample(today, rx, tx, rx_bps, tx_bps) {
                        warn!("db write failed: {e:#}");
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