//! Linux interface counter sampling and delta computation.

use anyhow::{Context, Result};
use std::collections::HashMap;
use std::fs;
use std::path::Path;

use crate::config::matches_any;

/// Cumulative byte counters for a single network interface.
#[derive(Debug, Clone, Copy, Default)]
pub struct InterfaceCounters {
    /// Cumulative received bytes (`rx_bytes`).
    pub rx_bytes: u64,
    /// Cumulative transmitted bytes (`tx_bytes`).
    pub tx_bytes: u64,
}

/// Snapshot every interface, excluding those that match `excludes`.
///
/// If `excludes` contains `"*"`, every interface is excluded (used to test
/// empty accounting).
pub fn snapshot(excludes: &[String]) -> Result<HashMap<String, InterfaceCounters>> {
    let mut out = HashMap::new();
    let base = Path::new("/sys/class/net");
    for entry in fs::read_dir(base).with_context(|| format!("reading {:?}", base))? {
        let entry = entry?;
        let name = entry.file_name().to_string_lossy().to_string();
        if matches_any(&name, excludes) {
            continue;
        }
        let stats_dir = entry.path().join("statistics");
        let rx = read_u64(&stats_dir.join("rx_bytes")).unwrap_or(0);
        let tx = read_u64(&stats_dir.join("tx_bytes")).unwrap_or(0);
        out.insert(
            name,
            InterfaceCounters {
                rx_bytes: rx,
                tx_bytes: tx,
            },
        );
    }
    Ok(out)
}

fn read_u64(path: &Path) -> Result<u64> {
    Ok(fs::read_to_string(path)?.trim().parse::<u64>()?)
}

/// Positive-only byte deltas between two snapshots.
pub fn diff(
    prev: &HashMap<String, InterfaceCounters>,
    curr: &HashMap<String, InterfaceCounters>,
) -> (u64, u64) {
    let mut rx = 0u64;
    let mut tx = 0u64;
    for (name, c) in curr {
        if let Some(p) = prev.get(name) {
            if c.rx_bytes >= p.rx_bytes {
                rx = rx.saturating_add(c.rx_bytes - p.rx_bytes);
            }
            if c.tx_bytes >= p.tx_bytes {
                tx = tx.saturating_add(c.tx_bytes - p.tx_bytes);
            }
        }
    }
    (rx, tx)
}
