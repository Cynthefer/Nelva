//! Report building and formatting for Nelva.

use anyhow::Result;
use jiff::civil::{Date, Weekday};
use jiff::{Span, ZonedDateTime};
use serde::Serialize;

use crate::db::{DayRow, Db};
use crate::service::{effective_uid, format_now, hostname};

/// One period row in the report (e.g. Today, Last 7 days).
#[derive(Debug, Clone, Default, Serialize)]
pub struct PeriodSummary {
    /// Label for the period.
    pub period: String,
    /// Peak bandwidth observed in the period, in bytes/second.
    pub peak_bps: u64,
    /// Timestamp of the peak, if known.
    pub peak_at: Option<String>,
    /// Total bytes used (download + upload).
    pub total_used: u64,
    /// Total downloaded bytes.
    pub downloaded: u64,
    /// Total uploaded bytes.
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
    /// Date string in `YYYY-MM-DD`.
    pub date: String,
    /// Peak bandwidth observed that day.
    pub peak_bps: u64,
    /// Timestamp of the peak, if known.
    pub peak_at: Option<String>,
    /// Total bytes used that day.
    pub total_used: u64,
    /// Total downloaded bytes that day.
    pub downloaded: u64,
    /// Total uploaded bytes that day.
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
    /// Hostname of the machine that generated the report.
    pub host: String,
    /// User that generated the report (`root` or `uid:N`).
    pub user: String,
    /// Generation timestamp in the requested timezone.
    pub generated_at: String,
    /// Generation timestamp in UTC.
    pub generated_at_utc: String,
    /// Whether UTC mode was requested.
    pub utc_mode: bool,
    /// Explicit date or date range, if one was requested.
    pub range: Option<(String, String)>,
    /// Interface filter, if one was requested.
    pub iface: Option<String>,
    /// True when the requested date or range has no data.
    pub empty: bool,
    /// Period summary rows.
    pub periods: Vec<PeriodSummary>,
    /// Per-date breakdown rows.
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

/// Format a byte count using binary units (KB, MB, GB, TB, PB).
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

/// Format a byte-per-second rate.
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

fn print_header() {
    println!(
        "{:<14} {:>24} {:>12} {:>12} {:>12}",
        "Period", "Peak BW", "Used", "Download", "Upload"
    );
    println!("{}", "-".repeat(78));
}

fn print_summary(s: &PeriodSummary) {
    println!(
        "{:<14} {:>24} {:>12} {:>12} {:>12}",
        s.period,
        format_peak(s),
        human_bytes(s.total_used),
        human_bytes(s.downloaded),
        human_bytes(s.uploaded),
    );
}

/// Build a `ReportData` from the database using the requested filters.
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

/// Print the report to stdout in table, JSON, or CSV form.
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
) -> Result<()> {
    let db = Db::open_reader()?;
    if !db.is_initialized()? {
        anyhow::bail!("nelva database not initialized - has the service run?");
    }

    let data = build_report(&db, date, from, to, utc, iface.as_deref(), top)?;

    if json {
        println!("{}", serde_json::to_string_pretty(&data)?);
        return Ok(());
    }

    if csv {
        print_csv(&data);
        return Ok(());
    }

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

    if data.range.is_some() && data.empty {
        println!();
        println!("No data recorded for this range.");
        return Ok(());
    }

    println!("{}", "=".repeat(78));
    print_header();
    for p in &data.periods {
        print_summary(p);
    }
    println!("{}", "=".repeat(78));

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
        for d in &data.days {
            let s = PeriodSummary {
                period: d.date.clone(),
                peak_bps: d.peak_bps,
                peak_at: d.peak_at.clone(),
                total_used: d.total_used,
                downloaded: d.downloaded,
                uploaded: d.uploaded,
            };
            print_summary(&s);
        }
    }
    Ok(())
}

/// Print the status summary (host, user, time, DB size, last sample).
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

    Ok(())
}

/// Export daily history as CSV to stdout or a file.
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
