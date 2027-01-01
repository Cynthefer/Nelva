//! Configuration loading and data directory resolution.
//!
//! Config lives at `/var/lib/nelva/config.json` (override with `NELVA_DATA_DIR`).

use anyhow::Result;
use serde::{Deserialize, Serialize};
use std::env;
use std::fs;
use std::path::PathBuf;

/// Default interface patterns excluded from host-wide totals.
pub const DEFAULT_EXCLUDES: &[&str] = &["lo", "docker*", "veth*", "vnet*", "tap*", "br-*"];

/// Runtime configuration stored in `config.json`.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Config {
    /// Seconds between counter samples (default 5, valid 1..=3600).
    pub poll_interval_secs: u64,
    /// Days of daily buckets to retain (default 400, valid 1..=3650).
    pub retain_days: u32,
    /// Interface name patterns to exclude from host-wide totals.
    #[serde(default = "default_excludes")]
    pub exclude_interfaces: Vec<String>,
    /// Optional monthly data plan in GiB (0 = disabled).
    #[serde(default)]
    pub plan_gb: f64,
    /// Day of month the plan resets (1..=28, default 1).
    #[serde(default = "default_reset_day")]
    pub plan_reset_day: u32,
    /// Colour mode: "auto" | "always" | "never".
    #[serde(default = "default_color")]
    pub color: String,
}

fn default_excludes() -> Vec<String> {
    DEFAULT_EXCLUDES.iter().map(|s| s.to_string()).collect()
}

fn default_reset_day() -> u32 {
    1
}

fn default_color() -> String {
    "auto".to_string()
}

impl Default for Config {
    fn default() -> Self {
        Self {
            poll_interval_secs: 5,
            retain_days: 400,
            exclude_interfaces: default_excludes(),
            plan_gb: 0.0,
            plan_reset_day: 1,
            color: "auto".to_string(),
        }
    }
}

impl Config {
    /// Validate configuration bounds.
    pub fn validate(&self) -> Result<()> {
        if self.poll_interval_secs == 0 || self.poll_interval_secs > 3600 {
            anyhow::bail!("poll_interval_secs must be in 1..=3600");
        }
        if self.retain_days == 0 || self.retain_days > 3650 {
            anyhow::bail!("retain_days must be in 1..=3650");
        }
        if !(1..=28).contains(&self.plan_reset_day) {
            anyhow::bail!("plan_reset_day must be in 1..=28");
        }
        if self.plan_gb < 0.0 {
            anyhow::bail!("plan_gb must be non-negative");
        }
        match self.color.as_str() {
            "auto" | "always" | "never" => {}
            other => anyhow::bail!("color must be auto|always|never (got {other})"),
        }
        Ok(())
    }
}

/// Return true if `name` matches any pattern in `patterns`.
///
/// Supports exact match and trailing `*` wildcard. `"*"` matches everything,
/// which disables exclusions.
pub fn matches_any(name: &str, patterns: &[String]) -> bool {
    for pat in patterns {
        if pat == "*" {
            return true;
        }
        if let Some(prefix) = pat.strip_suffix('*') {
            if name.starts_with(prefix) {
                return true;
            }
        } else if name == pat {
            return true;
        }
    }
    false
}

/// Return the data directory (`/var/lib/nelva` or `$NELVA_DATA_DIR`).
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
pub fn load() -> Result<Config> {
    let path = config_path();
    if !path.exists() {
        let cfg = Config::default();
        fs::create_dir_all(data_dir())?;
        let tmp = path.with_extension("json.tmp");
        fs::write(&tmp, config_template(&cfg))?;
        fs::rename(&tmp, &path)?;
        return Ok(cfg);
    }
    let cfg: Config = serde_json::from_str(&fs::read_to_string(&path)?)?;
    cfg.validate()?;
    Ok(cfg)
}

/// Produce a documented JSON config with `_comment` keys.
fn config_template(cfg: &Config) -> String {
    serde_json::json!({
        "_comment_poll_interval_secs": "Seconds between counter samples (1..=3600). Default 5.",
        "poll_interval_secs": cfg.poll_interval_secs,
        "_comment_retain_days": "Days of daily buckets to keep (1..=3650). Default 400.",
        "retain_days": cfg.retain_days,
        "_comment_exclude_interfaces": "Interface glob patterns skipped when summing host-wide totals. Use [\"*\"] to include all interfaces.",
        "exclude_interfaces": cfg.exclude_interfaces,
        "_comment_plan_gb": "Optional monthly data plan in GiB. 0 disables plan tracking.",
        "plan_gb": cfg.plan_gb,
        "_comment_plan_reset_day": "Day of month the plan resets (1..=28). Default 1.",
        "plan_reset_day": cfg.plan_reset_day,
        "_comment_color": "Colour mode: auto | always | never.",
        "color": cfg.color,
    })
    .to_string()
}
