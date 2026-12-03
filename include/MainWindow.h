/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <QMainWindow>
#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "TimelineWidget.h"
#include "AudioEngine.h"

/**
 * @file MainWindow.h
 * @brief Defines the primary application shell for Nelva.
 */

/**
 * @class MainWindow
 * @brief The root window of the DAW.
 * 
 * This class acts as the application shell. It manages the high-level layout
 * (toolbar, transport controls, main view) and ties the UI elements to the
 * core engine components.
 * 
 * @note As Nelva grows, this class will not handle audio directly. It will
 *       translate UI events into commands pushed into lock-free ring buffers
 *       for the audio engine to process.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    /**
     * @brief Constructs the MainWindow.
     * @param parent The parent widget (defaults to nullptr).
     */
    explicit MainWindow(QWidget *parent = nullptr);

    /**
     * @brief Destroys the MainWindow.
     */
    ~MainWindow() override = default;

private slots:
    /**
     * @brief Handles the Play button click event.
     * 
     * Toggles the timeline playhead movement and updates the UI styling
     * to reflect the playing state.
     */
    void onPlayClicked();

    /**
     * @brief Handles the Stop button click event.
     * 
     * Halts the playhead and returns the UI styling to the stopped state.
     */
    void onStopClicked();

private:
    /**
     * @brief Initializes the UI layout, widgets, and signal/slot connections.
     * 
     * Builds the vertical layout (Toolbar on top, Timeline below).
     */
    void setupUi();

    /**
     * @brief Applies the Obsidian dark theme via Qt Style Sheets (QSS).
     */
    void applyTheme();

    // --- UI Components ---
    QWidget *centralWidget;       /**< The root container for the window. */
    TimelineWidget *timeline;     /**< The custom-painted arrangement view. */
    QPushButton *playButton;      /**< Button to start playback. */
    QPushButton *stopButton;      /**< Button to stop playback. */
    QLabel *timeLabel;            /**< Displays the current transport time. */
    QLabel *bpmLabel;             /**< Displays the current tempo. */
    AudioEngine audioEngine;      /**< The core audio engine instance. */
    QTimer *uiTimer;         /**< Timer to refresh the UI at 60 FPS. */
};