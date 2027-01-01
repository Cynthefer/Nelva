//! Report building, formatting, self-checks, and auxiliary commands.

use anyhow::Result;
use jiff::civil::{Date, Weekday};
use jiff::{Span, ZonedDateTime};
use serde::Serialize;
use std::os::unix::fs::PermissionsExt;

use crate::db::{DayRow, Db};
use crate::service::{effective_uid, format_now, hostname};

/// One period row in the report (e.g. Today, Last 7 days).
#[derive(Debug, Clone, Default, Serialize)]
pub struct PeriodSummary {
    pub period: String,
    pub peak_bps: u64,
    pub peak_at: Option<String>,
    pub total_used: u64,
    pub downloaded: u64,
    pub uploaded: u64,
}

impl PeriodSummary {
    fn from_row(period: &str, row: &DayRow) -> Self {
        Self {
            period: period.to_string(),
            peak_bps: row.peak_bps(),
            peak_at: row.peak_bps_at().map(|s| s.to_string()),
            total_used: row.used(),
            downloaded: row.rx_bytes,
            uploaded: row.tx_bytes,
        }
    }
}

/// One per-date breakdown row.
#[derive(Debug, Clone, Serialize)]
pub struct DaySummary {
    pub date: String,
    pub peak_bps: u64,
    pub peak_at: Option<String>,
    pub total_used: u64,
    pub downloaded: u64,
    pub uploaded: u64,
}

impl From<&DayRow> for DaySummary {
    fn from(row: &DayRow) -> Self {
        Self {
            date: row.date.strftime("%Y-%m-%d").to_string(),
            peak_bps: row.peak_bps(),
            peak_at: row.peak_bps_at().map(|s| s.to_string()),
            total_used: row.used(),
            downloaded: row.rx_bytes,
            uploaded: row.tx_bytes,
        }
    }
}

/// Complete report payload, also serialized for `--json`.
#[derive(Debug, Clone, Serialize)]
pub struct ReportData {
    pub host: String,
    pub user: String,
    pub generated_at: String,
    pub generated_at_utc: String,
    pub utc_mode: bool,
    pub range: Option<(String, String)>,
    pub iface: Option<String>,
    pub empty: bool,
    pub periods: Vec<PeriodSummary>,
    pub days: Vec<DaySummary>,
}

fn current_date(utc: bool) -> Date {
    if utc {
        ZonedDateTime::now()
            .with_time_zone(jiff::tz::TimeZone::UTC)
            .date()
    } else {
        ZonedDateTime::now().date()
    }
}

fn week_bounds(now: Date) -> (Date, Date) {
    let from_monday = match now.weekday() {
        Weekday::Monday => 0,
        Weekday::Tuesday => 1,
        Weekday::Wednesday => 2,
        Weekday::Thursday => 3,
        Weekday::Friday => 4,
        Weekday::Saturday => 5,
        Weekday::Sunday => 6,
    };
    let start = now
        .checked_sub(Span::new().days(from_monday))
        .expect("valid week start");
    let end = start
        .checked_add(Span::new().days(6))
        .expect("valid week end");
    (start, end)
}

fn month_bounds(now: Date) -> (Date, Date) {
    let start = Date::new(now.year(), now.month(), 1).expect("valid month start");
    let next = start
        .checked_add(Span::new().months(1))
        .expect("valid next month");
    let end = next
        .checked_sub(Span::new().days(1))
        .expect("valid month end");
    (start, end)
}

fn year_bounds(now: Date) -> (Date, Date) {
    let start = Date::new(now.year(), 1, 1).expect("valid year start");
    let end = Date::new(now.year(), 12, 31).expect("valid year end");
    (start, end)
}

pub fn human_bytes(bytes: u64) -> String {
    const UNITS: [&str; 6] = ["B", "KB", "MB", "GB", "TB", "PB"];
    let mut v = bytes as f64;
    let mut i = 0;
    while v >= 1024.0 && i < UNITS.len() - 1 {
        v /= 1024.0;
        i += 1;
    }
    if i == 0 {
        format!("{} B", bytes)
    } else {
        format!("{:.2} {}", v, UNITS[i])
    }
}

pub fn human_rate(bps: u64) -> String {
    format!("{}/s", human_bytes(bps))
}

fn format_peak(summary: &PeriodSummary) -> String {
    match &summary.peak_at {
        Some(at) => {
            let time_part = at.split('T').nth(1).unwrap_or(at);
            format!("{} at {}", human_rate(summary.peak_bps), time_part)
        }
        None => human_rate(summary.peak_bps),
    }
}

fn colorize(text: String, code: &str, enabled: bool) -> String {
    if enabled {
        format!("\x1b[{code}m{text}\x1b[0m")
    } else {
        text
    }
}

fn print_header() {
    println!(
        "{:<14} {:>24} {:>12} {:>12} {:>12}  {:<16} {:>7}",
        "Period", "Peak BW", "Used", "Download", "Upload", "Usage", "Share"
    );
    println!("{}", "-".repeat(98));
}

fn print_summary_with_bar(s: &PeriodSummary, max_used: u64, total_used: u64, color: bool) {
    let used_cell = colorize(human_bytes(s.total_used), "32", color);
    let share = if total_used > 0 {
        format!("{:>6.1}%", 100.0 * s.total_used as f64 / total_used as f64)
    } else {
        "   -  ".to_string()
    };
    println!(
        "{:<14} {:>24} {:>12} {:>12} {:>12}  {} {}",
        s.period,
        format_peak(s),
        used_cell,
        human_bytes(s.downloaded),
        human_bytes(s.uploaded),
        bar(s.total_used, max_used, 16),
        share,
    );
}

fn print_summary(s: &PeriodSummary, color: bool) {
    let used_cell = colorize(human_bytes(s.total_used), "32", color);
    println!(
        "{:<14} {:>24} {:>12} {:>12} {:>12}",
        s.period,
        format_peak(s),
        used_cell,
        human_bytes(s.downloaded),
        human_bytes(s.uploaded),
    );
}

pub fn build_report(
    db: &Db,
    date: Option<Date>,
    from: Option<Date>,
    to: Option<Date>,
    utc: bool,
    iface: Option<&str>,
    top: Option<u32>,
) -> Result<ReportData> {
    let now = current_date(utc);
    let host = hostname();
    let euid = effective_uid().unwrap_or(0);
    let user = if euid == 0 {
        "root".to_string()
    } else {
        format!("uid:{euid}")
    };

    let generated_at = format_now(utc);
    let generated_at_utc = format_now(true);

    if let Some(d) = date {
        let days = db.list_days_range(d, d)?;
        let row = db.sum_range_iface(d, d, iface)?;
        let is_empty = days.is_empty();
        let periods = if is_empty {
            vec![]
        } else {
            vec![PeriodSummary::from_row(
                &d.strftime("%Y-%m-%d").to_string(),
                &row,
            )]
        };
        return Ok(ReportData {
            host,
            user,
            generated_at,
            generated_at_utc,
            utc_mode: utc,
            range: Some((
                d.strftime("%Y-%m-%d").to_string(),
                d.strftime("%Y-%m-%d").to_string(),
            )),
            iface: iface.map(|s| s.to_string()),
            empty: is_empty,
            periods,
            days: days.iter().map(DaySummary::from).collect(),
        });
    }

    if from.is_some() || to.is_some() {
        let start = match from {
            Some(d) => d,
            None => db.earliest_date()?.unwrap_or(now),
        };
        let end = to.unwrap_or(now);
        if start > end {
            anyhow::bail!("--from ({}) is after --to ({})", start, end);
        }
        let mut days = db.list_days_range(start, end)?;
        let row = db.sum_range_iface(start, end, iface)?;
        let is_empty = days.is_empty();
        if let Some(n) = top {
            days.sort_by_key(|a| std::cmp::Reverse(a.used()));
            days.truncate(n as usize);
        }
        let label = format!(
            "{}..{}",
            start.strftime("%Y-%m-%d"),
            end.strftime("%Y-%m-%d")
        );
        let periods = if is_empty {
            vec![]
        } else {
            vec![PeriodSummary::from_row(&label, &row)]
        };
        return Ok(ReportData {
            host,
            user,
            generated_at,
            generated_at_utc,
            utc_mode: utc,
            range: Some((
                start.strftime("%Y-%m-%d").to_string(),
                end.strftime("%Y-%m-%d").to_string(),
            )),
            iface: iface.map(|s| s.to_string()),
            empty: is_empty,
            periods,
            days: days.iter().map(DaySummary::from).collect(),
        });
    }

    let (w0, w1) = week_bounds(now);
    let (m0, m1) = month_bounds(now);
    let (y0, y1) = year_bounds(now);

    let today_row = db.sum_range_iface(now, now, iface)?;
    let last7_row =
        db.sum_range_iface(now.checked_sub(Span::new().days(6)).unwrap(), now, iface)?;
    let week_row = db.sum_range_iface(w0, w1, iface)?;
    let month_row = db.sum_range_iface(m0, m1, iface)?;
    let year_row = db.sum_range_iface(y0, y1, iface)?;

    let periods = vec![
        PeriodSummary::from_row("Today", &today_row),
        PeriodSummary::from_row("Last 7 days", &last7_row),
        PeriodSummary::from_row("This week", &week_row),
        PeriodSummary::from_row("This month", &month_row),
        PeriodSummary::from_row("This year", &year_row),
    ];

    let days: Vec<DaySummary> = if let Some(n) = top {
        db.top_days(n)?.iter().map(DaySummary::from).collect()
    } else {
        db.list_days(Some(30))?
            .iter()
            .map(DaySummary::from)
            .collect()
    };

    Ok(ReportData {
        host,
        user,
        generated_at,
        generated_at_utc,
        utc_mode: utc,
        range: None,
        iface: iface.map(|s| s.to_string()),
        empty: days.is_empty(),
        periods,
        days,
    })
}

fn print_csv(data: &ReportData) {
    println!("period,peak_bps,peak_at,total_used,downloaded,uploaded");
    for p in &data.periods {
        println!(
            "{},{},{},{},{},{}",
            p.period,
            p.peak_bps,
            p.peak_at.as_deref().unwrap_or(""),
            p.total_used,
            p.downloaded,
            p.uploaded,
        );
    }
    for d in &data.days {
        println!(
            "{},{},{},{},{},{}",
            d.date,
            d.peak_bps,
            d.peak_at.as_deref().unwrap_or(""),
            d.total_used,
            d.downloaded,
            d.uploaded,
        );
    }
}

fn bar(value: u64, max: u64, width: usize) -> String {
    if max == 0 {
        return " ".repeat(width);
    }
    let filled = ((value as f64 / max as f64) * width as f64).round() as usize;
    let filled = filled.min(width);
    format!("{}{}", "#".repeat(filled), " ".repeat(width - filled))
}

fn sparkline(days: &[DaySummary]) -> String {
    const BLOCKS: [char; 8] = ['▁', '▂', '▃', '▄', '▅', '▆', '▇', '█'];
    if days.is_empty() {
        return String::new();
    }
    let max = days.iter().map(|d| d.total_used).max().unwrap_or(0);
    if max == 0 {
        return "▁".repeat(days.len());
    }
    days.iter()
        .map(|d| {
            let idx = ((d.total_used as f64 / max as f64) * 7.0).round() as usize;
            BLOCKS[idx.min(7)]
        })
        .collect()
}

fn plan_summary(cfg: &crate::config::Config, month_used: u64) -> Option<String> {
    if cfg.plan_gb <= 0.0 {
        return None;
    }
    let plan_bytes = (cfg.plan_gb * 1024.0 * 1024.0 * 1024.0) as u64;
    if month_used >= plan_bytes {
        Some(format!(
            "Plan: {} of {} used (over by {})",
            human_bytes(month_used),
            human_bytes(plan_bytes),
            human_bytes(month_used - plan_bytes),
        ))
    } else {
        Some(format!(
            "Plan: {} of {} used ({} remaining, resets day {})",
            human_bytes(month_used),
            human_bytes(plan_bytes),
            human_bytes(plan_bytes - month_used),
            cfg.plan_reset_day,
        ))
    }
}

#[allow(clippy::too_many_arguments)]
pub fn print_report(
    date: Option<Date>,
    from: Option<Date>,
    to: Option<Date>,
    utc: bool,
    json: bool,
    csv: bool,
    total_only: bool,
    top: Option<u32>,
    iface: Option<String>,
    spark: bool,
    prometheus: bool,
    compare: Option<String>,
    quiet: bool,
    verbose: bool,
    color: bool,
) -> Result<()> {
    let db = Db::open_reader()?;
    if !db.is_initialized()? {
        anyhow::bail!("nelva database not initialized - has the service run?");
    }

    let cfg = crate::config::load()?;
    let data = build_report(&db, date, from, to, utc, iface.as_deref(), top)?;

    if json {
        println!("{}", serde_json::to_string_pretty(&data)?);
        return Ok(());
    }

    if csv {
        print_csv(&data);
        return Ok(());
    }

    if prometheus {
        println!("# HELP nelva_bytes_total Bytes by period and direction");
        println!("# TYPE nelva_bytes_total counter");
        for p in &data.periods {
            let label = p.period.to_lowercase().replace(' ', "_");
            println!(
                "nelva_bytes_total{{period=\"{label}\",direction=\"rx\"}} {}",
                p.downloaded
            );
            println!(
                "nelva_bytes_total{{period=\"{label}\",direction=\"tx\"}} {}",
                p.uploaded
            );
            println!("nelva_peak_bps{{period=\"{label}\"}} {}", p.peak_bps);
        }
        return Ok(());
    }

    if !quiet {
        println!("Nelva data usage report");
        println!(
            "Host: {}  |  User: {}  |  Time: {}",
            data.host, data.user, data.generated_at
        );
        if let Some(i) = &data.iface {
            println!("Interface: {}", i);
        }
        if let Some((start, end)) = &data.range {
            if start == end {
                println!("Date: {}", start);
            } else {
                println!("Range: {} to {}", start, end);
            }
        }
    }

    if data.range.is_some() && data.empty {
        println!();
        println!("No data recorded for this range.");
        return Ok(());
    }

    let now = current_date(utc);
    let (m0, m1) = month_bounds(now);
    let month_used = db
        .sum_range_iface(m0, m1, iface.as_deref())
        .map(|r| r.used())
        .unwrap_or(0);

    println!("{}", "=".repeat(98));
    print_header();
    for p in &data.periods {
        print_summary(p, color);
    }
    println!("{}", "=".repeat(98));

    if let Some(row) = compare.as_deref().and_then(|c| compare_row(&db, c)) {
        println!();
        println!("Comparison: {}", row);
    }

    if let Some(p) = plan_summary(&cfg, month_used) {
        println!("{}", p);
    }

    if total_only {
        return Ok(());
    }

    let show_breakdown = match &data.range {
        Some((start, end)) => start != end,
        None => true,
    };

    if show_breakdown && !data.days.is_empty() {
        println!();
        if data.range.is_none() && top.is_none() {
            println!("Per-date breakdown (most recent 30 days)");
        } else if top.is_some() {
            println!("Per-date breakdown (top days by usage)");
        } else {
            println!("Per-date breakdown");
        }
        print_header();
        let max_used = data.days.iter().map(|d| d.total_used).max().unwrap_or(0);
        let sum_used: u64 = data.days.iter().map(|d| d.total_used).sum();
        for d in &data.days {
            let s = PeriodSummary {
                period: d.date.clone(),
                peak_bps: d.peak_bps,
                peak_at: d.peak_at.clone(),
                total_used: d.total_used,
                downloaded: d.downloaded,
                uploaded: d.uploaded,
            };
            print_summary_with_bar(&s, max_used, sum_used, color);
        }
        let avg = if data.days.is_empty() {
            0
        } else {
            sum_used / data.days.len() as u64
        };
        println!("{}", "-".repeat(98));
        println!("Average per day: {}", human_bytes(avg));
        if spark {
            println!("Sparkline: {}", sparkline(&data.days));
        }
        if verbose {
            println!();
            println!("(verbose) breakdown bars scaled to max used day");
        }
    }
    Ok(())
}

fn compare_row(db: &Db, what: &str) -> Option<String> {
    let today = current_date(false);
    let today_row = db.sum_range_iface(today, today, None).ok()?;
    let other_date = match what {
        "yesterday" => today.checked_sub(Span::new().days(1)).ok()?,
        "last-week" => today.checked_sub(Span::new().days(7)).ok()?,
        _ => return None,
    };
    let other_row = db.sum_range_iface(other_date, other_date, None).ok()?;
    let diff = today_row.used() as i128 - other_row.used() as i128;
    let sign = if diff >= 0 { "+" } else { "-" };
    Some(format!(
        "today {} vs {} = {}{}",
        human_bytes(today_row.used()),
        what,
        sign,
        human_bytes(diff.unsigned_abs() as u64)
    ))
}

pub fn print_status() -> Result<()> {
    let db = Db::open_reader()?;
    let host = hostname();
    let euid = effective_uid().unwrap_or(0);
    let user = if euid == 0 {
        "root".to_string()
    } else {
        format!("uid:{euid}")
    };
    let now = format_now(false);

    println!("Nelva status");
    println!("Host: {}  |  User: {}  |  Time: {}", host, user, now);

    let db_path = crate::config::db_path();
    let db_size = std::fs::metadata(&db_path)
        .map(|m| human_bytes(m.len()))
        .unwrap_or_else(|_| "n/a".to_string());
    println!("Database: {} ({})", db_path.display(), db_size);

    if !db.is_initialized()? {
        println!("State: not initialized");
        return Ok(());
    }

    let sv = db.schema_version()?;
    println!("Schema version: v{}", sv);

    let last = db.last_sample_at()?;
    println!(
        "Last sample: {}",
        last.as_deref().unwrap_or("never recorded")
    );

    let ifaces = db.known_interfaces()?;
    if ifaces.is_empty() {
        println!("Interfaces recorded: none");
    } else {
        println!("Interfaces recorded: {}", ifaces.join(", "));
    }

    let earliest = db.earliest_date()?;
    println!(
        "Earliest date: {}",
        earliest
            .map(|d| d.strftime("%Y-%m-%d").to_string())
            .unwrap_or_else(|| "n/a".to_string())
    );

    let live = db.live_bytes()?;
    println!("Live data: {}", human_bytes(live));

    Ok(())
}

pub fn list_interfaces() -> Result<()> {
    let db = Db::open_reader()?;
    let rows = db.interface_last_seen()?;
    if rows.is_empty() {
        println!("No interfaces recorded");
        return Ok(());
    }
    println!("{:<16} {:<24}", "Interface", "Last seen");
    for (iface, ts) in rows {
        println!("{:<16} {}", iface, ts.as_deref().unwrap_or("unknown"));
    }
    Ok(())
}

pub fn whoami() -> Result<()> {
    let euid = effective_uid().unwrap_or(0);
    let host = hostname();
    let user = if euid == 0 {
        "root".to_string()
    } else {
        format!("uid:{euid}")
    };
    println!(
        "Host: {}  |  User: {}  |  Time: {}",
        host,
        user,
        format_now(false)
    );
    let in_group = std::process::Command::new("id")
        .args(["-nG"])
        .output()
        .ok()
        .map(|o| String::from_utf8_lossy(&o.stdout).contains("nelva"))
        .unwrap_or(false);
    println!("In nelva group: {}", in_group);
    let can_read = Db::open_reader().is_ok();
    println!("Can run report: {}", can_read);
    println!("Can write DB:   {}", euid == 0);
    Ok(())
}

pub fn export_csv(from: Option<Date>, to: Option<Date>, out: Option<&str>) -> Result<()> {
    let db = Db::open_reader()?;
    if !db.is_initialized()? {
        anyhow::bail!("nelva database not initialized - has the service run?");
    }
    let now = current_date(false);
    let start = match from {
        Some(d) => d,
        None => db.earliest_date()?.unwrap_or(now),
    };
    let end = to.unwrap_or(now);
    if start > end {
        anyhow::bail!("--from ({}) is after --to ({})", start, end);
    }

    let days = db.list_days_range(start, end)?;

    let mut out_buf = String::new();
    out_buf.push_str("date,peak_bps,peak_at,total_used,downloaded,uploaded\n");
    for d in &days {
        out_buf.push_str(&format!(
            "{},{},{},{},{},{}\n",
            d.date.strftime("%Y-%m-%d"),
            d.peak_bps(),
            d.peak_bps_at().unwrap_or(""),
            d.used(),
            d.rx_bytes,
            d.tx_bytes,
        ));
    }

    match out {
        Some(path) => {
            std::fs::write(path, out_buf)?;
            println!("Wrote {} rows to {}", days.len(), path);
        }
        None => {
            print!("{}", out_buf);
        }
    }
    Ok(())
}

pub fn backup(out: &str) -> Result<()> {
    let db = Db::open_reader()?;
    db.backup_to(std::path::Path::new(out))?;
    println!("Backed up to {}", out);
    Ok(())
}

pub fn restore(from: &str) -> Result<()> {
    let src = std::path::Path::new(from);
    if !src.exists() {
        anyhow::bail!("backup {} not found", from);
    }
    let euid = effective_uid()?;
    if euid != 0 {
        anyhow::bail!("nelva restore must run as root");
    }

    // Verify source integrity before replacing the live DB.
    let conn =
        rusqlite::Connection::open_with_flags(src, rusqlite::OpenFlags::SQLITE_OPEN_READ_ONLY)?;
    let ok: String = conn.query_row("PRAGMA integrity_check", [], |r| r.get(0))?;
    if ok != "ok" {
        anyhow::bail!("backup failed integrity check: {ok}");
    }
    drop(conn);

    let dest = crate::config::db_path();
    let _ = std::process::Command::new("systemctl")
        .args(["stop", "nelva"])
        .status();
    std::fs::copy(src, &dest)?;
    let _ = std::process::Command::new("systemctl")
        .args(["start", "nelva"])
        .status();
    println!("Restored from {} to {}", from, dest.display());
    Ok(())
}

pub fn vacuum() -> Result<()> {
    let db = Db::open_writer()?;
    let reclaimed = db.vacuum()?;
    if reclaimed == 0 {
        println!("No free pages; database already compact");
    } else {
        println!("Reclaimed ~{}", human_bytes(reclaimed));
    }
    Ok(())
}

pub fn print_doctor() -> Result<()> {
    let mut failures = 0usize;
    let mut checks: Vec<(&str, bool, String)> = Vec::new();

    let data_dir = crate::config::data_dir();
    let db_path = crate::config::db_path();

    match std::fs::metadata(&data_dir) {
        Ok(md) => {
            let mode = md.permissions().mode() & 0o777;
            checks.push((
                "data directory permissions",
                mode == 0o750,
                format!("{} mode {:04o}", data_dir.display(), mode),
            ));
        }
        Err(e) => checks.push((
            "data directory permissions",
            false,
            format!("{} missing: {e}", data_dir.display()),
        )),
    }

    for name in ["nelva.db", "nelva.db-wal", "nelva.db-shm"] {
        let p = data_dir.join(name);
        if p.exists() {
            let mode = std::fs::metadata(&p)?.permissions().mode() & 0o777;
            checks.push((
                name,
                mode == 0o640,
                format!("{} mode {:04o}", p.display(), mode),
            ));
        }
    }

    let euid = effective_uid().unwrap_or(0);
    checks.push(("effective uid", euid == 0, format!("euid {euid}")));

    match Db::open_reader() {
        Ok(db) => {
            let initialized = db.is_initialized()?;
            checks.push((
                "database initialized",
                initialized,
                format!("{}", db_path.display()),
            ));

            if initialized {
                let sv = db.schema_version()?;
                checks.push((
                    "schema version",
                    sv >= Db::LATEST_SCHEMA_VERSION,
                    format!("v{} (latest {})", sv, Db::LATEST_SCHEMA_VERSION),
                ));

                let pending = db.has_pending_migrations()?;
                checks.push((
                    "pending migrations",
                    !pending,
                    if pending { "yes" } else { "none" }.to_string(),
                ));

                let cfg = crate::config::load()?;
                match db.last_sample_at()? {
                    Some(ts) => {
                        let age = estimate_age_secs(&ts);
                        let limit = cfg.poll_interval_secs.saturating_mul(5) as i64;
                        checks.push((
                            "last sample freshness",
                            age >= 0 && age <= limit,
                            format!("{ts} ({age}s ago, limit {limit}s)"),
                        ));
                    }
                    None => checks.push((
                        "last sample freshness",
                        false,
                        "no samples recorded".to_string(),
                    )),
                }
            }
        }
        Err(e) => checks.push(("database readable", false, format!("{e:#}"))),
    }

    match Db::open_writer() {
        Ok(db) => {
            let probe_ok = db.probe_writable().unwrap_or(false);
            checks.push((
                "database writable",
                probe_ok,
                if probe_ok { "ok" } else { "failed" }.to_string(),
            ));
        }
        Err(e) => checks.push(("database writable", false, format!("{e:#}"))),
    }

    if let Ok(out) = std::process::Command::new("systemctl")
        .args(["is-active", "nelva"])
        .output()
    {
        let state = String::from_utf8_lossy(&out.stdout).trim().to_string();
        checks.push(("systemd service active", state == "active", state));
    }
    if let Ok(out) = std::process::Command::new("systemctl")
        .args(["is-enabled", "nelva"])
        .output()
    {
        let state = String::from_utf8_lossy(&out.stdout).trim().to_string();
        checks.push(("systemd service enabled", state == "enabled", state));
    }

    println!("Nelva doctor");
    for (name, ok, detail) in &checks {
        println!(
            "[{}] {:<28} {}",
            if *ok { "PASS" } else { "FAIL" },
            name,
            detail
        );
        if !ok {
            failures += 1;
        }
    }

    if failures > 0 {
        anyhow::bail!("{} check(s) failed", failures);
    }
    Ok(())
}

fn estimate_age_secs(ts: &str) -> i64 {
    let now = ZonedDateTime::now()
        .strftime("%Y-%m-%dT%H:%M:%S")
        .to_string();
    if ts == now {
        return 0;
    }
    if ts.len() >= 19 && now.len() >= 19 {
        if ts > now.as_str() {
            return -1;
        }
        if ts.get(0..10) == now.get(0..10) {
            return 1;
        }
        return 86400;
    }
    -1
}
