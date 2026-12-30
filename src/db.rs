//! SQLite persistence layer for Nelva.

use anyhow::Result;
use jiff::civil::Date;
use jiff::{Span, ZonedDateTime};
use rusqlite::{params, Connection, OpenFlags, OptionalExtension};
use std::fs::symlink_metadata;
use std::path::PathBuf;
use std::time::Duration as StdDuration;

use crate::config;

/// A single daily usage bucket returned from SQLite.
#[derive(Debug, Clone)]
pub struct DayRow {
    /// Calendar date of the bucket (local time when recorded).
    pub date: Date,
    /// Total bytes downloaded on that day.
    pub rx_bytes: u64,
    /// Total bytes uploaded on that day.
    pub tx_bytes: u64,
    /// Peak download rate observed during the day, in bytes/second.
    pub peak_rx_bps: u64,
    /// Peak upload rate observed during the day, in bytes/second.
    pub peak_tx_bps: u64,
    /// ISO-8601 timestamp of `peak_rx_bps`, if recorded.
    pub peak_rx_at: Option<String>,
    /// ISO-8601 timestamp of `peak_tx_bps`, if recorded.
    pub peak_tx_at: Option<String>,
}

impl DayRow {
    /// Total data used during the day (download plus upload).
    pub fn used(&self) -> u64 {
        self.rx_bytes.saturating_add(self.tx_bytes)
    }

    /// Higher of the two peak rates, in bytes/second.
    pub fn peak_bps(&self) -> u64 {
        self.peak_rx_bps.max(self.peak_tx_bps)
    }

    /// Timestamp of whichever direction had the higher peak.
    pub fn peak_bps_at(&self) -> Option<&str> {
        if self.peak_rx_bps >= self.peak_tx_bps {
            self.peak_rx_at.as_deref()
        } else {
            self.peak_tx_at.as_deref()
        }
    }
}

fn get_u64(r: &rusqlite::Row<'_>, idx: usize) -> rusqlite::Result<u64> {
    let v: i64 = r.get(idx)?;
    u64::try_from(v).map_err(|_| rusqlite::Error::IntegralValueOutOfRange(idx, v))
}

fn row_from_sql(r: &rusqlite::Row<'_>) -> rusqlite::Result<DayRow> {
    let date_s: String = r.get(0)?;
    let date = date_s
        .parse::<Date>()
        .map_err(|e| rusqlite::Error::ToSqlConversionFailure(Box::new(e)))?;
    Ok(DayRow {
        date,
        rx_bytes: get_u64(r, 1)?,
        tx_bytes: get_u64(r, 2)?,
        peak_rx_bps: get_u64(r, 3)?,
        peak_tx_bps: get_u64(r, 4)?,
        peak_rx_at: r.get(5)?,
        peak_tx_at: r.get(6)?,
    })
}

/// Handle to the Nelva SQLite database.
pub struct Db {
    conn: Connection,
    writable: bool,
}

impl Db {
    /// Open the database for writing, creating schema if needed.
    pub fn open_writer() -> Result<Self> {
        Self::open(config::db_path(), true)
    }

    /// Open the database read-only.
    pub fn open_reader() -> Result<Self> {
        Self::open(config::db_path(), false)
    }

    fn open(path: PathBuf, writable: bool) -> Result<Self> {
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
                date        TEXT PRIMARY KEY NOT NULL,
                rx_bytes    INTEGER NOT NULL DEFAULT 0,
                tx_bytes    INTEGER NOT NULL DEFAULT 0,
                peak_rx_bps INTEGER NOT NULL DEFAULT 0,
                peak_tx_bps INTEGER NOT NULL DEFAULT 0,
                peak_rx_at  TEXT,
                peak_tx_at  TEXT
            );
            CREATE TABLE IF NOT EXISTS interface_usage (
                date        TEXT NOT NULL,
                iface       TEXT NOT NULL,
                rx_bytes    INTEGER NOT NULL DEFAULT 0,
                tx_bytes    INTEGER NOT NULL DEFAULT 0,
                peak_rx_bps INTEGER NOT NULL DEFAULT 0,
                peak_tx_bps INTEGER NOT NULL DEFAULT 0,
                peak_rx_at  TEXT,
                peak_tx_at  TEXT,
                PRIMARY KEY (date, iface)
            );
            "#,
        )?;

        if !self.has_column("daily_usage", "peak_rx_at")? {
            self.conn
                .execute("ALTER TABLE daily_usage ADD COLUMN peak_rx_at TEXT", [])?;
        }
        if !self.has_column("daily_usage", "peak_tx_at")? {
            self.conn
                .execute("ALTER TABLE daily_usage ADD COLUMN peak_tx_at TEXT", [])?;
        }
        Ok(())
    }

    fn has_column(&self, table: &str, column: &str) -> Result<bool> {
        let mut stmt = self.conn.prepare(&format!("PRAGMA table_info({table})"))?;
        let mut rows = stmt.query([])?;
        while let Some(row) = rows.next()? {
            let name: String = row.get(1)?;
            if name == column {
                return Ok(true);
            }
        }
        Ok(false)
    }

    fn has_peak_at(&self) -> Result<bool> {
        Ok(self.has_column("daily_usage", "peak_rx_at")?
            && self.has_column("daily_usage", "peak_tx_at")?)
    }

    fn has_interface_table(&self) -> Result<bool> {
        let n: Option<i64> = self
            .conn
            .query_row(
                "SELECT COUNT(*) FROM sqlite_master \
                 WHERE type='table' AND name='interface_usage'",
                [],
                |r| r.get(0),
            )
            .optional()?;
        Ok(n.unwrap_or(0) > 0)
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

    /// Upsert a per-interface sample into `interface_usage`.
    #[allow(clippy::too_many_arguments)]
    pub fn add_interface_sample(
        &self,
        date: Date,
        iface: &str,
        rx_delta: u64,
        tx_delta: u64,
        rx_bps: u64,
        tx_bps: u64,
        sample_at: &str,
    ) -> Result<()> {
        if !self.writable {
            anyhow::bail!("db handle is read-only");
        }
        let date_s = date.strftime("%Y-%m-%d").to_string();
        self.conn.execute(
            r#"
            INSERT INTO interface_usage
                (date, iface, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, peak_rx_at, peak_tx_at)
            VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)
            ON CONFLICT(date, iface) DO UPDATE SET
                rx_bytes    = rx_bytes    + excluded.rx_bytes,
                tx_bytes    = tx_bytes    + excluded.tx_bytes,
                peak_rx_at  = CASE
                                WHEN excluded.peak_rx_bps > peak_rx_bps
                                THEN excluded.peak_rx_at
                                ELSE peak_rx_at
                              END,
                peak_tx_at  = CASE
                                WHEN excluded.peak_tx_bps > peak_tx_bps
                                THEN excluded.peak_tx_at
                                ELSE peak_tx_at
                              END,
                peak_rx_bps = MAX(peak_rx_bps, excluded.peak_rx_bps),
                peak_tx_bps = MAX(peak_tx_bps, excluded.peak_tx_bps)
            "#,
            params![
                date_s,
                iface,
                rx_delta as i64,
                tx_delta as i64,
                rx_bps as i64,
                tx_bps as i64,
                sample_at,
                sample_at,
            ],
        )?;
        Ok(())
    }

    /// Upsert a host-wide sample into `daily_usage`.
    pub fn add_sample(
        &self,
        date: Date,
        rx_delta: u64,
        tx_delta: u64,
        rx_bps: u64,
        tx_bps: u64,
        sample_at: &str,
    ) -> Result<()> {
        if !self.writable {
            anyhow::bail!("db handle is read-only");
        }
        let date_s = date.strftime("%Y-%m-%d").to_string();
        self.conn.execute(
            r#"
            INSERT INTO daily_usage
                (date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, peak_rx_at, peak_tx_at)
            VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)
            ON CONFLICT(date) DO UPDATE SET
                rx_bytes    = rx_bytes    + excluded.rx_bytes,
                tx_bytes    = tx_bytes    + excluded.tx_bytes,
                peak_rx_at  = CASE
                                WHEN excluded.peak_rx_bps > peak_rx_bps
                                THEN excluded.peak_rx_at
                                ELSE peak_rx_at
                              END,
                peak_tx_at  = CASE
                                WHEN excluded.peak_tx_bps > peak_tx_bps
                                THEN excluded.peak_tx_at
                                ELSE peak_tx_at
                              END,
                peak_rx_bps = MAX(peak_rx_bps, excluded.peak_rx_bps),
                peak_tx_bps = MAX(peak_tx_bps, excluded.peak_tx_bps)
            "#,
            params![
                date_s,
                rx_delta as i64,
                tx_delta as i64,
                rx_bps as i64,
                tx_bps as i64,
                sample_at,
                sample_at,
            ],
        )?;
        Ok(())
    }

    /// Delete rows older than `retain_days` from both tables.
    /// Returns the number of rows removed from `daily_usage`.
    pub fn prune(&self, retain_days: u32) -> Result<u64> {
        if !self.writable {
            anyhow::bail!("db handle is read-only");
        }
        let today = ZonedDateTime::now().date();
        let cutoff_date = today
            .checked_sub(Span::new().days(retain_days as i64))
            .map_err(|e| anyhow::anyhow!("date underflow while pruning: {e}"))?;
        let cutoff = cutoff_date.strftime("%Y-%m-%d").to_string();
        let n = self
            .conn
            .execute("DELETE FROM daily_usage WHERE date < ?1", params![cutoff])?;
        let _ = self.conn.execute(
            "DELETE FROM interface_usage WHERE date < ?1",
            params![cutoff],
        );
        Ok(n as u64)
    }

    /// Aggregate usage over a date range, optionally filtered by interface.
    pub fn sum_range_iface(&self, from: Date, to: Date, iface: Option<&str>) -> Result<DayRow> {
        let from_s = from.strftime("%Y-%m-%d").to_string();
        let to_s = to.strftime("%Y-%m-%d").to_string();

        if let Some(iface) = iface {
            if !self.has_interface_table()? {
                return Ok(DayRow {
                    date: from,
                    rx_bytes: 0,
                    tx_bytes: 0,
                    peak_rx_bps: 0,
                    peak_tx_bps: 0,
                    peak_rx_at: None,
                    peak_tx_at: None,
                });
            }
            let row = self.conn.query_row(
                r#"
                SELECT
                    COALESCE(SUM(rx_bytes), 0),
                    COALESCE(SUM(tx_bytes), 0),
                    COALESCE(MAX(peak_rx_bps), 0),
                    COALESCE(MAX(peak_tx_bps), 0),
                    (
                        SELECT peak_rx_at FROM interface_usage
                        WHERE iface = ?3 AND date BETWEEN ?1 AND ?2
                          AND peak_rx_bps = (
                              SELECT MAX(peak_rx_bps) FROM interface_usage
                              WHERE iface = ?3 AND date BETWEEN ?1 AND ?2
                          )
                        ORDER BY peak_rx_bps DESC LIMIT 1
                    ),
                    (
                        SELECT peak_tx_at FROM interface_usage
                        WHERE iface = ?3 AND date BETWEEN ?1 AND ?2
                          AND peak_tx_bps = (
                              SELECT MAX(peak_tx_bps) FROM interface_usage
                              WHERE iface = ?3 AND date BETWEEN ?1 AND ?2
                          )
                        ORDER BY peak_tx_bps DESC LIMIT 1
                    )
                FROM interface_usage
                WHERE iface = ?3 AND date BETWEEN ?1 AND ?2
                "#,
                params![from_s, to_s, iface],
                |r| {
                    Ok(DayRow {
                        date: from,
                        rx_bytes: get_u64(r, 0)?,
                        tx_bytes: get_u64(r, 1)?,
                        peak_rx_bps: get_u64(r, 2)?,
                        peak_tx_bps: get_u64(r, 3)?,
                        peak_rx_at: r.get(4)?,
                        peak_tx_at: r.get(5)?,
                    })
                },
            )?;
            return Ok(row);
        }

        let with_peak = self.has_peak_at()?;
        let peak_rx_sub = if with_peak {
            r#"
            (
                SELECT peak_rx_at FROM daily_usage
                WHERE date BETWEEN ?1 AND ?2
                  AND peak_rx_bps = (
                      SELECT MAX(peak_rx_bps) FROM daily_usage
                      WHERE date BETWEEN ?1 AND ?2
                  )
                ORDER BY peak_rx_bps DESC LIMIT 1
            )
            "#
        } else {
            "NULL"
        };
        let peak_tx_sub = if with_peak {
            r#"
            (
                SELECT peak_tx_at FROM daily_usage
                WHERE date BETWEEN ?1 AND ?2
                  AND peak_tx_bps = (
                      SELECT MAX(peak_tx_bps) FROM daily_usage
                      WHERE date BETWEEN ?1 AND ?2
                  )
                ORDER BY peak_tx_bps DESC LIMIT 1
            )
            "#
        } else {
            "NULL"
        };

        let sql = format!(
            r#"
            SELECT
                COALESCE(SUM(rx_bytes), 0),
                COALESCE(SUM(tx_bytes), 0),
                COALESCE(MAX(peak_rx_bps), 0),
                COALESCE(MAX(peak_tx_bps), 0),
                {peak_rx_sub},
                {peak_tx_sub}
            FROM daily_usage
            WHERE date BETWEEN ?1 AND ?2
            "#
        );

        let row = self.conn.query_row(&sql, params![from_s, to_s], |r| {
            Ok(DayRow {
                date: from,
                rx_bytes: get_u64(r, 0)?,
                tx_bytes: get_u64(r, 1)?,
                peak_rx_bps: get_u64(r, 2)?,
                peak_tx_bps: get_u64(r, 3)?,
                peak_rx_at: r.get(4)?,
                peak_tx_at: r.get(5)?,
            })
        })?;
        Ok(row)
    }

    /// List daily rows in a date range, newest first.
    pub fn list_days_range(&self, from: Date, to: Date) -> Result<Vec<DayRow>> {
        let from_s = from.strftime("%Y-%m-%d").to_string();
        let to_s = to.strftime("%Y-%m-%d").to_string();

        let with_peak = self.has_peak_at()?;
        let select_cols = if with_peak {
            "date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, peak_rx_at, peak_tx_at"
        } else {
            "date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, NULL, NULL"
        };

        let sql = format!(
            "SELECT {select_cols} FROM daily_usage \
             WHERE date BETWEEN ?1 AND ?2 ORDER BY date DESC"
        );

        let mut stmt = self.conn.prepare(&sql)?;
        let rows = stmt
            .query_map(params![from_s, to_s], row_from_sql)?
            .collect::<Result<Vec<_>, _>>()?;
        Ok(rows)
    }

    /// List the most recent `limit` daily rows, newest first.
    pub fn list_days(&self, limit: Option<u32>) -> Result<Vec<DayRow>> {
        let with_peak = self.has_peak_at()?;
        let select_cols = if with_peak {
            "date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, peak_rx_at, peak_tx_at"
        } else {
            "date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, NULL, NULL"
        };

        let sql = if limit.is_some() {
            format!("SELECT {select_cols} FROM daily_usage ORDER BY date DESC LIMIT ?1")
        } else {
            format!("SELECT {select_cols} FROM daily_usage ORDER BY date DESC")
        };

        let mut stmt = self.conn.prepare(&sql)?;
        let rows = if let Some(n) = limit {
            stmt.query_map(params![n], row_from_sql)?
                .collect::<Result<Vec<_>, _>>()?
        } else {
            stmt.query_map([], row_from_sql)?
                .collect::<Result<Vec<_>, _>>()?
        };
        Ok(rows)
    }

    /// Return the top `n` days by total bytes used.
    pub fn top_days(&self, n: u32) -> Result<Vec<DayRow>> {
        let with_peak = self.has_peak_at()?;
        let select_cols = if with_peak {
            "date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, peak_rx_at, peak_tx_at"
        } else {
            "date, rx_bytes, tx_bytes, peak_rx_bps, peak_tx_bps, NULL, NULL"
        };
        let sql = format!(
            "SELECT {select_cols} FROM daily_usage \
             ORDER BY (rx_bytes + tx_bytes) DESC, date DESC LIMIT ?1"
        );
        let mut stmt = self.conn.prepare(&sql)?;
        let rows = stmt
            .query_map(params![n], row_from_sql)?
            .collect::<Result<Vec<_>, _>>()?;
        Ok(rows)
    }

    /// Return the most recent sample timestamp, or `None` if no data exists.
    pub fn last_sample_at(&self) -> Result<Option<String>> {
        if !self.has_peak_at()? {
            return Ok(None);
        }
        let s: Option<String> = self
            .conn
            .query_row(
                r#"
                SELECT MAX(ts) FROM (
                    SELECT peak_rx_at AS ts FROM daily_usage
                    UNION ALL
                    SELECT peak_tx_at AS ts FROM daily_usage
                )
                WHERE ts IS NOT NULL
                "#,
                [],
                |r| r.get(0),
            )
            .optional()?
            .flatten();
        Ok(s)
    }

    /// Return the distinct interface names recorded in `interface_usage`.
    pub fn known_interfaces(&self) -> Result<Vec<String>> {
        if !self.has_interface_table()? {
            return Ok(vec![]);
        }
        let mut stmt = self
            .conn
            .prepare("SELECT DISTINCT iface FROM interface_usage ORDER BY iface")?;
        let rows = stmt
            .query_map([], |r| r.get::<_, String>(0))?
            .collect::<Result<Vec<_>, _>>()?;
        Ok(rows)
    }

    /// Return the earliest recorded date, or `None` if the table is empty.
    pub fn earliest_date(&self) -> Result<Option<Date>> {
        let s: Option<String> = self
            .conn
            .query_row("SELECT MIN(date) FROM daily_usage", [], |r| r.get(0))
            .optional()?
            .flatten();
        match s {
            Some(s) => Ok(Some(
                s.parse::<Date>()
                    .map_err(|e| anyhow::anyhow!("invalid date in db: {e}"))?,
            )),
            None => Ok(None),
        }
    }

    /// Return `true` if the `daily_usage` table exists.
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
