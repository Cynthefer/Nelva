//! Nelva — a system-wide bandwidth monitoring service.

mod config;
mod db;
mod monitor;
mod service;
mod stats;

use anyhow::Result;
use clap::{Parser, Subcommand};
use jiff::civil::Date;
use jiff::ZonedDateTime;

#[derive(Parser, Debug)]
#[command(
    name = "nelva",
    version,
    about = "Nelva - a system-wide bandwidth monitoring service",
    author = "Ntando Khanyile"
)]
struct Cli {
    #[command(subcommand)]
    command: Commands,
}

#[derive(Subcommand, Debug)]
enum Commands {
    /// Run the monitor in the foreground (invoked by systemd).
    Run,
    /// Print the usage report (read-only).
    Report {
        /// Single date (YYYY-MM-DD).
        #[arg(long, conflicts_with_all = ["from", "to"])]
        date: Option<String>,
        /// Start of a date range (YYYY-MM-DD).
        #[arg(long)]
        from: Option<String>,
        /// End of a date range (YYYY-MM-DD).
        #[arg(long)]
        to: Option<String>,
        /// Show generated and peak timestamps in UTC.
        #[arg(long)]
        utc: bool,
        /// Output the report as JSON.
        #[arg(long)]
        json: bool,
    },
    /// Show where the database and config live.
    Path {
        /// Show the timestamp in UTC.
        #[arg(long)]
        utc: bool,
    },
}

fn parse_date(s: &str, flag: &str) -> Result<Date> {
    s.parse::<Date>()
        .map_err(|e| anyhow::anyhow!("invalid --{flag} date '{s}': {e}"))
}

fn today(utc: bool) -> Date {
    if utc {
        ZonedDateTime::now()
            .with_time_zone(jiff::tz::TimeZone::UTC)
            .date()
    } else {
        ZonedDateTime::now().date()
    }
}

fn validate_not_future(d: Date, flag: &str, utc: bool) -> Result<()> {
    let now = today(utc);
    if d > now {
        anyhow::bail!("--{flag} ({d}) is in the future (today is {now})");
    }
    Ok(())
}

#[tokio::main]
async fn main() -> Result<()> {
    env_logger::Builder::from_env(
        env_logger::Env::default().default_filter_or("info"),
    )
    .init();

    match Cli::parse().command {
        Commands::Run => service::run().await?,
        Commands::Report {
            date,
            from,
            to,
            utc,
            json,
        } => {
            let date = date
                .as_deref()
                .map(|s| parse_date(s, "date"))
                .transpose()?;
            let from = from
                .as_deref()
                .map(|s| parse_date(s, "from"))
                .transpose()?;
            let to = to
                .as_deref()
                .map(|s| parse_date(s, "to"))
                .transpose()?;

            if let Some(d) = date {
                validate_not_future(d, "date", utc)?;
            }
            if let Some(f) = from {
                validate_not_future(f, "from", utc)?;
            }
            if let Some(t) = to {
                validate_not_future(t, "to", utc)?;
            }
            if let (Some(f), Some(t)) = (from, to) {
                if f > t {
                    anyhow::bail!("--from ({}) must not be after --to ({})", f, t);
                }
            }

            stats::print_report(date, from, to, utc, json)?;
        }
        Commands::Path { utc } => {
            let host = service::hostname();
            let euid = service::effective_uid().unwrap_or(0);
            let user = if euid == 0 {
                "root".to_string()
            } else {
                format!("uid:{euid}")
            };
            let now = service::format_now(utc);
            println!(
                "Host: {}  |  User: {}  |  Time: {}",
                host, user, now
            );
            println!("data dir: {}", config::data_dir().display());
            println!("db:       {}", config::db_path().display());
            println!("config:   {}", config::config_path().display());
        }
    }
    Ok(())
}