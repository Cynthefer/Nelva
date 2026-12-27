mod config;
mod db;
mod monitor;
mod service;
mod stats;

use anyhow::Result;
use clap::{Parser, Subcommand};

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
    /// Print the usage report (read-only; needs `nelva` group membership).
    Report,
    /// Show where the database and config live.
    Path,
}

#[tokio::main]
async fn main() -> Result<()> {
    env_logger::Builder::from_env(
        env_logger::Env::default().default_filter_or("info"),
    )
    .init();

    match Cli::parse().command {
        Commands::Run => {
            let euid = unsafe { libc::geteuid() };
            if euid != 0 {
                anyhow::bail!(
                    "`nelva run` must be executed as root (euid={euid}); \
                     use the systemd service or `sudo nelva run`"
                );
            }
            service::run().await?;
        }
        Commands::Report => stats::print_report()?,
        Commands::Path => {
            println!("data dir: {}", config::data_dir().display());
            println!("db:       {}", config::db_path().display());
            println!("config:   {}", config::config_path().display());
        }
    }
    Ok(())
}