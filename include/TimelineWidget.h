/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <QWidget>
#include <QTimer>
#include <QPainter>
#include <QMouseEvent>

/**
 * @file TimelineWidget.h
 * @brief Custom QWidget for rendering the arrangement and sequence.
 */

/**
 * @class TimelineWidget
 * @brief The main arrangement view (Track View).
 * 
 * This class uses custom QPainter rendering to draw the timeline grid,
 * track lanes, clips, and playhead. By bypassing standard Qt widgets
 * (like QListView), we can achieve 60 FPS performance with thousands 
 * of clips and deep zoom levels.
 * 
 * The widget operates on a 60 FPS timer loop, independent of Qt's 
 * standard event loop, ensuring smooth playhead animation.
 */
class TimelineWidget : public QWidget {
    Q_OBJECT

public:
    /**
     * @brief Constructs the TimelineWidget.
     * @param parent The parent widget.
     */
    explicit TimelineWidget(QWidget *parent = nullptr);

    /**
     * @brief Destroys the TimelineWidget.
     */
    ~TimelineWidget() override = default;

public slots:
    /**
     * @brief Starts or stops the playhead animation.
     * @param playing True to animate the playhead, false to freeze it.
     */
    void setPlaying(bool playing);

    /**
     * @brief Updates the tempo, which affects playhead speed.
     * @param bpm The new beats-per-minute.
     */
    void setBpm(float bpm);

protected:
    /**
     * @brief Qt event handler for repainting the widget.
     * 
     * This is where all custom rendering happens. It is called by Qt
     * whenever update() is triggered.
     * 
     * @param event The paint event data.
     */
    void paintEvent(QPaintEvent *event) override;

    /**
     * @brief Qt event handler for mouse clicks.
     * 
     * Used to handle seeking (clicking to move the playhead) and in the 
     * future, selecting/moving clips.
     * 
     * @param event The mouse event data.
     */
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    /**
     * @brief The 60 FPS render tick.
     * 
     * Advances the playhead if playing, and calls update() to trigger
     * a repaint.
     */
    void onFrameTick();

private:
    /**
     * @brief Draws the background grid and track lanes.
     * @param painter The QPainter context to draw with.
     */
    void drawGrid(QPainter &painter);

    /**
     * @brief Draws the vertical playhead line and triangle indicator.
     * @param painter The QPainter context to draw with.
     */
    void drawPlayhead(QPainter &painter);

    // --- State ---
    QTimer *frameTimer;           /**< Timer driving the 60 FPS render loop. */
    bool isPlaying;               /**< True if transport is rolling. */
    float currentBpm;             /**< Current tempo (beats per minute). */
    float playheadPos;            /**< Current playhead position in beats. */
    
    // --- View State (for future zoom/scroll implementation) ---
    float zoomLevel;              /**< Horizontal zoom factor. */
    float scrollX;                /**< Horizontal scroll offset in pixels. */
    float scrollY;                /**< Vertical scroll offset in pixels. */
};