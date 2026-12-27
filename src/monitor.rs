use anyhow::{Context, Result};
use std::collections::HashMap;
use std::fs;
use std::path::Path;

#[derive(Debug, Clone, Copy, Default)]
pub struct InterfaceCounters {
    pub rx_bytes: u64,
    pub tx_bytes: u64,
}

/// Host-wide snapshot of all non-loopback interfaces.
/// These counters include traffic from every user and process.
pub fn snapshot() -> Result<HashMap<String, InterfaceCounters>> {
    let mut out = HashMap::new();
    let base = Path::new("/sys/class/net");
    for entry in fs::read_dir(base).with_context(|| format!("reading {:?}", base))? {
        let entry = entry?;
        let name = entry.file_name().to_string_lossy().to_string();
        if name == "lo" {
            continue;
        }
        let stats_dir = entry.path().join("statistics");
        let rx = read_u64(&stats_dir.join("rx_bytes")).unwrap_or(0);
        let tx = read_u64(&stats_dir.join("tx_bytes")).unwrap_or(0);
        out.insert(name, InterfaceCounters { rx_bytes: rx, tx_bytes: tx });
    }
    Ok(out)
}

fn read_u64(path: &Path) -> Result<u64> {
    Ok(fs::read_to_string(path)?.trim().parse::<u64>()?)
}

/// Positive-only deltas. Negative deltas (counter reset on interface bounce)
/// are ignored rather than interpreted as wraparound.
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