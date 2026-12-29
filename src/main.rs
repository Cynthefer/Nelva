//! Nelva — a system-wide bandwidth monitoring service.

mod config;
mod db;
mod monitor;
mod service;
mod stats;

use anyhow::Result;
use clap::{Parser, Subcommand};
use jiff::civil::Date;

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
        #[arg(long)]
        date: Option<String>,
        #[arg(long)]
        from: Option<String>,
        #[arg(long)]
        to: Option<String>,
        #[arg(long)]
        utc: bool,
        #[arg(long)]
        json: bool,
    },
    /// Show where the database and config live.
    Path,
}

fn parse_date(s: &str, flag: &str) -> Result<Date> {
    s.parse::<Date>()
        .map_err(|e| anyhow::anyhow!("invalid --{flag} date '{s}': {e}"))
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
            stats::print_report(date, from, to, utc, json)?;
        }
        Commands::Path => {
            println!("data dir: {}", config::data_dir().display());
            println!("db:       {}", config::db_path().display());
            println!("config:   {}", config::config_path().display());
        }
    }
    Ok(())
}