//! Nelva — a system-wide bandwidth monitoring service.

mod config;
mod db;
mod monitor;
mod service;
mod stats;

use anyhow::Result;
use clap::{CommandFactory, Parser, Subcommand};
use clap_complete::Shell;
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
        #[arg(long, conflicts_with_all = ["from", "to"])]
        date: Option<String>,
        #[arg(long, alias = "since")]
        from: Option<String>,
        #[arg(long)]
        to: Option<String>,
        #[arg(long)]
        utc: bool,
        #[arg(long)]
        json: bool,
        #[arg(long)]
        csv: bool,
        #[arg(long)]
        total_only: bool,
        #[arg(long)]
        top: Option<u32>,
        #[arg(long)]
        iface: Option<String>,
    },
    /// Show where the database and config live.
    Path {
        #[arg(long)]
        utc: bool,
    },
    /// Show service status and database summary.
    Status,
    /// Export history as CSV.
    Export {
        #[arg(long, alias = "since")]
        from: Option<String>,
        #[arg(long)]
        to: Option<String>,
        #[arg(long)]
        out: Option<String>,
    },
    /// Delete rows older than N days (requires root).
    Prune {
        #[arg(long)]
        days: u32,
    },
    /// Print detailed version information.
    Version,
    /// Generate shell completions.
    Completions { shell: Shell },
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
            csv,
            total_only,
            top,
            iface,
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

            stats::print_report(date, from, to, utc, json, csv, total_only, top, iface)?;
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
            println!("Host: {}  |  User: {}  |  Time: {}", host, user, now);
            println!("data dir: {}", config::data_dir().display());
            println!("db:       {}", config::db_path().display());
            println!("config:   {}", config::config_path().display());
        }
        Commands::Status => stats::print_status()?,
        Commands::Export { from, to, out } => {
            let from = from
                .as_deref()
                .map(|s| parse_date(s, "from"))
                .transpose()?;
            let to = to
                .as_deref()
                .map(|s| parse_date(s, "to"))
                .transpose()?;
            stats::export_csv(from, to, out.as_deref())?;
        }
        Commands::Prune { days } => {
            let euid = service::effective_uid()?;
            if euid != 0 {
                anyhow::bail!("nelva prune must be run as root (euid={euid})");
            }
            let db = db::Db::open_writer()?;
            let removed = db.prune(days)?;
            println!("Pruned {} rows older than {} days", removed, days);
        }
        Commands::Version => {
            let version = env!("CARGO_PKG_VERSION");
            let commit = option_env!("NELVA_GIT_COMMIT").unwrap_or("unknown");
            let build_date = option_env!("NELVA_BUILD_DATE").unwrap_or("unknown");
            println!("nelva {}", version);
            println!("commit: {}", commit);
            println!("built: {}", build_date);
        }
        Commands::Completions { shell } => {
            let mut cmd = Cli::command();
            clap_complete::generate(shell, &mut cmd, "nelva", &mut std::io::stdout());
        }
    }
    Ok(())
}