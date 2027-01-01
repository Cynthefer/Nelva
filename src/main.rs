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
use std::io::IsTerminal;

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
    Run,
    Report {
        #[arg(long, conflicts_with_all = [
            "from", "to", "today", "yesterday",
            "week", "last_week", "month", "last_month", "year"
        ])]
        date: Option<String>,
        #[arg(long, alias = "since")]
        from: Option<String>,
        #[arg(long)]
        to: Option<String>,
        #[arg(long)]
        today: bool,
        #[arg(long)]
        yesterday: bool,
        #[arg(long)]
        week: bool,
        #[arg(long)]
        last_week: bool,
        #[arg(long)]
        month: bool,
        #[arg(long)]
        last_month: bool,
        #[arg(long)]
        year: bool,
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
        #[arg(long)]
        iface_all: bool,
        #[arg(long)]
        spark: bool,
        #[arg(long)]
        prometheus: bool,
        #[arg(long)]
        compare: Option<String>,
        #[arg(long)]
        quiet: bool,
        #[arg(long)]
        verbose: bool,
        #[arg(long)]
        color: Option<String>,
        #[arg(long)]
        pager: bool,
    },
    Path {
        #[arg(long)]
        utc: bool,
    },
    Status,
    Doctor,
    ListInterfaces,
    Whoami,
    Backup {
        #[arg(long)]
        out: String,
    },
    Restore {
        #[arg(long)]
        from: String,
    },
    Vacuum,
    Export {
        #[arg(long, alias = "since")]
        from: Option<String>,
        #[arg(long)]
        to: Option<String>,
        #[arg(long)]
        out: Option<String>,
    },
    Prune {
        #[arg(long)]
        days: u32,
    },
    Version,
    Completions {
        shell: Shell,
    },
}

struct Shortcuts {
    today: bool,
    yesterday: bool,
    week: bool,
    last_week: bool,
    month: bool,
    last_month: bool,
    year: bool,
    utc: bool,
}

struct ResolvedRange {
    from: Option<Date>,
    to: Option<Date>,
    date: Option<Date>,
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

fn resolve_shortcut(s: &Shortcuts) -> Result<Option<ResolvedRange>> {
    let now = today(s.utc);
    let from_monday = now.weekday().to_monday_zero_offset() as i64;
    let week_start = now
        .checked_sub(jiff::Span::new().days(from_monday))
        .unwrap_or(now);
    let week_end = week_start
        .checked_add(jiff::Span::new().days(6))
        .unwrap_or(now);
    let last_week_start = week_start
        .checked_sub(jiff::Span::new().days(7))
        .unwrap_or(now);
    let last_week_end = last_week_start
        .checked_add(jiff::Span::new().days(6))
        .unwrap_or(now);
    let month_start = Date::new(now.year(), now.month(), 1).unwrap_or(now);
    let month_end = month_start
        .checked_add(jiff::Span::new().months(1))
        .and_then(|d| d.checked_sub(jiff::Span::new().days(1)))
        .unwrap_or(now);
    let last_month_end = month_start
        .checked_sub(jiff::Span::new().days(1))
        .unwrap_or(now);
    let last_month_start =
        Date::new(last_month_end.year(), last_month_end.month(), 1).unwrap_or(now);
    let year_start = Date::new(now.year(), 1, 1).unwrap_or(now);
    let year_end = Date::new(now.year(), 12, 31).unwrap_or(now);

    if s.today {
        return Ok(Some(ResolvedRange {
            from: Some(now),
            to: Some(now),
            date: None,
        }));
    }
    if s.yesterday {
        let y = now.checked_sub(jiff::Span::new().days(1)).unwrap_or(now);
        return Ok(Some(ResolvedRange {
            from: Some(y),
            to: Some(y),
            date: None,
        }));
    }
    if s.week {
        return Ok(Some(ResolvedRange {
            from: Some(week_start),
            to: Some(week_end),
            date: None,
        }));
    }
    if s.last_week {
        return Ok(Some(ResolvedRange {
            from: Some(last_week_start),
            to: Some(last_week_end),
            date: None,
        }));
    }
    if s.month {
        return Ok(Some(ResolvedRange {
            from: Some(month_start),
            to: Some(month_end),
            date: None,
        }));
    }
    if s.last_month {
        return Ok(Some(ResolvedRange {
            from: Some(last_month_start),
            to: Some(last_month_end),
            date: None,
        }));
    }
    if s.year {
        return Ok(Some(ResolvedRange {
            from: Some(year_start),
            to: Some(year_end),
            date: None,
        }));
    }
    Ok(None)
}

fn resolve_color(color: Option<&str>) -> bool {
    match color {
        Some("always") => true,
        Some("never") => false,
        _ => std::env::var_os("NO_COLOR").is_none(),
    }
}

#[tokio::main]
async fn main() -> Result<()> {
    env_logger::Builder::from_env(env_logger::Env::default().default_filter_or("info")).init();

    match Cli::parse().command {
        Commands::Run => service::run().await?,
        Commands::Report {
            date,
            from,
            to,
            today,
            yesterday,
            week,
            last_week,
            month,
            last_month,
            year,
            utc,
            json,
            csv,
            total_only,
            top,
            iface,
            iface_all,
            spark,
            prometheus,
            compare,
            quiet,
            verbose,
            color,
            pager,
        } => {
            let sc = Shortcuts {
                today,
                yesterday,
                week,
                last_week,
                month,
                last_month,
                year,
                utc,
            };
            let shortcut = resolve_shortcut(&sc)?;

            let mut date_d = date.as_deref().map(|s| parse_date(s, "date")).transpose()?;
            let mut from_d = from.as_deref().map(|s| parse_date(s, "from")).transpose()?;
            let mut to_d = to.as_deref().map(|s| parse_date(s, "to")).transpose()?;

            if let Some(r) = shortcut {
                date_d = r.date;
                from_d = r.from;
                to_d = r.to;
            }

            if let Some(d) = date_d {
                validate_not_future(d, "date", utc)?;
            }
            if let Some(f) = from_d {
                validate_not_future(f, "from", utc)?;
            }
            if let Some(t) = to_d {
                validate_not_future(t, "to", utc)?;
            }
            if let (Some(f), Some(t)) = (from_d, to_d) {
                if f > t {
                    anyhow::bail!("--from ({}) must not be after --to ({})", f, t);
                }
            }

            let use_color = resolve_color(color.as_deref());
            let _ = iface_all;

            if pager && std::io::stdout().is_terminal() {
                let status = std::process::Command::new("sh")
                    .arg("-c")
                    .arg("less -R")
                    .status();
                if status.is_err() {
                    // Fallback: print normally.
                    stats::print_report(
                        date_d, from_d, to_d, utc, json, csv, total_only, top, iface, spark,
                        prometheus, compare, quiet, verbose, use_color,
                    )?;
                } else {
                    stats::print_report(
                        date_d, from_d, to_d, utc, json, csv, total_only, top, iface, spark,
                        prometheus, compare, quiet, verbose, use_color,
                    )?;
                }
            } else {
                stats::print_report(
                    date_d, from_d, to_d, utc, json, csv, total_only, top, iface, spark,
                    prometheus, compare, quiet, verbose, use_color,
                )?;
            }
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
        Commands::Doctor => stats::print_doctor()?,
        Commands::ListInterfaces => stats::list_interfaces()?,
        Commands::Whoami => stats::whoami()?,
        Commands::Backup { out } => stats::backup(&out)?,
        Commands::Restore { from } => stats::restore(&from)?,
        Commands::Vacuum => stats::vacuum()?,
        Commands::Export { from, to, out } => {
            let from = from.as_deref().map(|s| parse_date(s, "from")).transpose()?;
            let to = to.as_deref().map(|s| parse_date(s, "to")).transpose()?;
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
