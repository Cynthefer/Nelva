use anyhow::Result;
use chrono::{Duration, Local, NaiveDate};
use rusqlite::{params, Connection, OpenFlags, OptionalExtension};
use std::fs::symlink_metadata;
use std::time::Duration as StdDuration;

use crate::config;

#[derive(Debug, Clone)]
pub struct DayRow {
    pub date: NaiveDate,
    pub rx_bytes: u64,
    pub tx_bytes: u64,
    pub peak_rx_bps: u64,
    pub peak_tx_bps: u64,
}

impl DayRow {
    pub fn used(&self) -> u64 {
        self.rx_bytes.saturating_add(self.tx_bytes)
    }
    pub fn peak_bps(&self) -> u64 {
        self.peak_rx_bps.max(self.peak_tx_bps)
    }
}

fn get_u64(r: &rusqlite::Row<'_>, idx: usize) -> rusqlite::Result<u64> {
    let v: i64 = r.get(idx)?;
    u64::try_from(v).map_err(|_| rusqlite::Error::IntegralValueOutOfRange(idx, v))
}

fn row_from_sql(r: &rusqlite::Row<'_>) -> rusqlite::Result<DayRow> {
    let date_s: String = r.get(0)?;
    let date = NaiveDate::parse_from_str(&date_s, "%Y-%m-%d")
        .map_err(|e| rusqlite::Error::ToSqlConversionFailure(Box::new(e)))?;
    Ok(DayRow {
        date,
        rx_bytes: get_u64(r, 1)?,
        tx_bytes: get_u64(r, 2)?,
        peak_rx_bps: get_u64(r, 3)?,
        peak_tx_bps: get_u64(r, 4)?,
    })
}

pub struct Db {
    conn: Connection,
    writable: bool,
}

impl Db {
    /// Writer — used by `nelva run` as root.
    pub fn open_writer() -> Result<Self> {
        Self::open(config::db_path(), true)
    }

    /// Reader — used by `nelva report` from any `nelva` group member.
    pub fn open_reader() -> Result<Self> {
        Self::open(config::db_path(), false)
    }

    fn open(path: std::path::PathBuf, writable: bool) -> Result<Self> {
        if let Ok(md) = symlink_metadata(&path) {
            if md.file_type().is_symlink() {
                anyhow::bail!("refusing to open symlinked database: {}", path.display());
            }
        }

        let flags = if writable {
            OpenFlags::SQLITE_OPEN_READ_WRITE
                | OpenFlags::SQLITE_OPEN_CREATE
                | OpenFlags::SQLITE_OPEN_NO_MUTEX
        } else {
            OpenFlags::SQLITE_OPEN_READ_ONLY | OpenFlags::SQLITE_OPEN_NO_MUTEX
        };

        let conn = Connection::open_with_flags(&path, flags)?;
        conn.busy_timeout(StdDuration::from_secs(2))?;

        if writable {
            conn.pragma_update(None, "journal_mode", "WAL")?;
            conn.pragma_update(None, "synchronous", "NORMAL")?;
        }

        let db = Self { conn, writable };
        if writable {
            db.migrate()?;
        }
        db.integrity_check()?;
        Ok(db)
    }

    fn migrate(&self) -> Result<()> {
        self.conn.execute_batch(
            r#"
            CREATE TABLE IF NOT EXISTS daily_usage (
                date        TEXT PRIMARY KEY NOT NULL,   -- YYYY-MM-DD (local)
                rx_bytes    INTEGER NOT NULL DEFAULT 0,
                tx_bytes    INTEGER NOT NULL DEFAULT 0,
                peak_rx_bps INTEGER NOT NULL DEFAULT 0,
                peak_tx_bps INTEGER NOT NULL DEFAULT 0
            );
            "#,
        )?;
        Ok(())
    }

    fn integrity_check(&self) -> Result<()> {
        let ok: String = self
            .conn
            .query_row("PRAGMA integrity_check", [], |r| r.get(0))?;
        if ok != "ok" {
            anyhow::bail!("database integrity check failed: {ok}");
        }
        Ok(())
    }

    pub fn add_sample(
        &self,
        date: NaiveDate,
        rx_delta: u64,
        tx_delta: u64,
        rx_bps: u64,
        tx_bps: u64,
    ) -> Result<()> {
        if !self.writable {
            anyhow::bail!("db handle is read-only");
        }
        let date_s = date.format("%Y-%m-%d").to_string();
        self.conn.execute(
            r#"
            INSERT INTO daily_usage (date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps)
            VALUES (?1, ?2, ?3, ?4, ?5)
            ON CONFLICT(date) DO UPDATE SET
                rx_bytes    = rx_bytes    + excluded.rx_bytes,
                tx_bytes    = tx_bytes    + excluded.tx_bytes,
                peak_rx_bps = MAX(peak_rx_bps, excluded.peak_rx_bps),
                peak_tx_bps = MAX(peak_tx_bps, excluded.peak_tx_bps)
            "#,
            params![
                date_s,
                rx_delta as i64,
                tx_delta as i64,
                rx_bps as i64,
                tx_bps as i64,
            ],
        )?;
        Ok(())
    }

    pub fn prune(&self, retain_days: u32) -> Result<()> {
        if !self.writable {
            return Ok(());
        }
        let cutoff = (Local::now().date_naive() - Duration::days(retain_days as i64))
            .format("%Y-%m-%d")
            .to_string();
        self.conn
            .execute("DELETE FROM daily_usage WHERE date < ?1", params![cutoff])?;
        Ok(())
    }

    pub fn sum_range(&self, from: NaiveDate, to: NaiveDate) -> Result<DayRow> {
        let from_s = from.format("%Y-%m-%d").to_string();
        let to_s = to.format("%Y-%m-%d").to_string();
        let row = self.conn.query_row(
            r#"
            SELECT COALESCE(SUM(rx_bytes), 0),
                   COALESCE(SUM(tx_bytes), 0),
                   COALESCE(MAX(peak_rx_bps), 0),
                   COALESCE(MAX(peak_tx_bps), 0)
            FROM daily_usage WHERE date BETWEEN ?1 AND ?2
            "#,
            params![from_s, to_s],
            |r| {
                Ok(DayRow {
                    date: from,
                    rx_bytes: get_u64(r, 0)?,
                    tx_bytes: get_u64(r, 1)?,
                    peak_rx_bps: get_u64(r, 2)?,
                    peak_tx_bps: get_u64(r, 3)?,
                })
            },
        )?;
        Ok(row)
    }

    pub fn list_days(&self, limit: Option<u32>) -> Result<Vec<DayRow>> {
        let sql = if limit.is_some() {
            "SELECT date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps \
             FROM daily_usage ORDER BY date DESC LIMIT ?1"
        } else {
            "SELECT date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps \
             FROM daily_usage ORDER BY date DESC"
        };
        let mut stmt = self.conn.prepare(sql)?;
        let rows = if let Some(n) = limit {
            stmt.query_map(params![n], row_from_sql)?
                .collect::<Result<Vec<_>, _>>()?
        } else {
            stmt.query_map([], row_from_sql)?
                .collect::<Result<Vec<_>, _>>()?
        };
        Ok(rows)
    }

    pub fn is_initialized(&self) -> Result<bool> {
        let n: Option<i64> = self
            .conn
            .query_row(
                "SELECT COUNT(*) FROM sqlite_master \
                 WHERE type='table' AND name='daily_usage'",
                [],
                |r| r.get(0),
            )
            .optional()?;
        Ok(n.unwrap_or(0) > 0)
    }
}