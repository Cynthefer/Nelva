//! Configuration loading and data directory resolution.

use anyhow::Result;
use serde::{Deserialize, Serialize};
use std::env;
use std::fs;
use std::path::PathBuf;

/// Runtime configuration stored in `config.json`.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Config {
    /// Seconds between counter samples.
    pub poll_interval_secs: u64,
    /// Number of days of daily buckets to retain.
    pub retain_days: u32,
}

impl Default for Config {
    fn default() -> Self {
        Self {
            poll_interval_secs: 5,
            retain_days: 400,
        }
    }
}

impl Config {
    /// Validate configuration bounds.
    ///
    /// Returns an error if `poll_interval_secs` is outside `1..=3600`
    /// or `retain_days` is outside `1..=3650`.
    pub fn validate(&self) -> Result<()> {
        if self.poll_interval_secs == 0 || self.poll_interval_secs > 3600 {
            anyhow::bail!("poll_interval_secs must be in 1..=3600");
        }
        if self.retain_days == 0 || self.retain_days > 3650 {
            anyhow::bail!("retain_days must be in 1..=3650");
        }
        Ok(())
    }
}

/// Return the data directory: `/var/lib/nelva` by default, or
/// `$NELVA_DATA_DIR` when set.
pub fn data_dir() -> PathBuf {
    match env::var_os("NELVA_DATA_DIR") {
        Some(v) => PathBuf::from(v),
        None => PathBuf::from("/var/lib/nelva"),
    }
}

/// Return the path to the SQLite database file.
pub fn db_path() -> PathBuf {
    data_dir().join("nelva.db")
}

/// Return the path to the configuration file.
pub fn config_path() -> PathBuf {
    data_dir().join("config.json")
}

/// Load the configuration from disk, creating a default file on first run.
///
/// Returns an error if the existing file is invalid or fails validation.
pub fn load() -> Result<Config> {
    let path = config_path();
    if !path.exists() {
        let cfg = Config::default();
        fs::create_dir_all(data_dir())?;
        let tmp = path.with_extension("json.tmp");
        fs::write(&tmp, serde_json::to_string_pretty(&cfg)?)?;
        fs::rename(&tmp, &path)?;
        return Ok(cfg);
    }
    let cfg: Config = serde_json::from_str(&fs::read_to_string(&path)?)?;
    cfg.validate()?;
    Ok(cfg)
}
