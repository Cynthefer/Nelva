use anyhow::Result;
use chrono::{Datelike, Duration, Local, NaiveDate};

use crate::db::{DayRow, Db};

fn week_bounds(now: NaiveDate) -> (NaiveDate, NaiveDate) {
    let from_monday = now.weekday().num_days_from_monday() as i64;
    let start = now - Duration::days(from_monday);
    (start, start + Duration::days(6))
}

fn month_bounds(now: NaiveDate) -> (NaiveDate, NaiveDate) {
    let start = NaiveDate::from_ymd_opt(now.year(), now.month(), 1).unwrap();
    let (ny, nm) = if now.month() == 12 {
        (now.year() + 1, 1)
    } else {
        (now.year(), now.month() + 1)
    };
    let next = NaiveDate::from_ymd_opt(ny, nm, 1).unwrap();
    (start, next - Duration::days(1))
}

fn year_bounds(now: NaiveDate) -> (NaiveDate, NaiveDate) {
    (
        NaiveDate::from_ymd_opt(now.year(), 1, 1).unwrap(),
        NaiveDate::from_ymd_opt(now.year(), 12, 31).unwrap(),
    )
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
        format!("{} {}", bytes, UNITS[0])
    } else {
        format!("{:.2} {}", v, UNITS[i])
    }
}

pub fn human_rate(bps: u64) -> String {
    format!("{}/s", human_bytes(bps))
}

fn print_header() {
    println!(
        "{:<14}  {:>14}  {:>14}  {:>14}  {:>14}",
        "Period", "Peak BW", "Total Used", "Downloaded", "Uploaded"
    );
    println!("{}", "-".repeat(84));
}

fn print_row(label: &str, row: &DayRow) {
    println!(
        "{:<14}  {:>14}  {:>14}  {:>14}  {:>14}",
        label,
        human_rate(row.peak_bps()),
        human_bytes(row.used()),
        human_bytes(row.rx_bytes),
        human_bytes(row.tx_bytes),
    );
}

pub fn print_report() -> Result<()> {
    let db = Db::open_reader()?;
    if !db.is_initialized()? {
        anyhow::bail!("nelva database not initialized — has the service run?");
    }

    let now = Local::now().date_naive();
    let (w0, w1) = week_bounds(now);
    let (m0, m1) = month_bounds(now);
    let (y0, y1) = year_bounds(now);

    let today = db.sum_range(now, now)?;
    let last7 = db.sum_range(now - Duration::days(6), now)?;
    let week = db.sum_range(w0, w1)?;
    let month = db.sum_range(m0, m1)?;
    let year = db.sum_range(y0, y1)?;

    println!("Nelva data usage report");
    println!("{}", "=".repeat(84));
    print_header();
    print_row("Today", &today);
    print_row("Last 7 days", &last7);
    print_row("This week", &week);
    print_row("This month", &month);
    print_row("This year", &year);
    println!("{}", "=".repeat(84));
    println!();

    println!("Per-date breakdown (most recent 30 days)");
    print_header();
    for d in db.list_days(Some(30))? {
        print_row(&d.date.format("%Y-%m-%d").to_string(), &d);
    }
    Ok(())
}