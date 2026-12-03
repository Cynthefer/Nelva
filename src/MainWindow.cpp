/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "MainWindow.h"
#include <cmath>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Nelva Enterprise");
    resize(1200, 700);

    setupUi();
    applyTheme();

    // Start the Audio Engine
    if (!audioEngine.start()) {
        qCritical("Failed to start PipeWire audio engine!");
    }

    // 60 FPS UI Timer to read the atomic playhead
    uiTimer = new QTimer(this);
    connect(uiTimer, &QTimer::timeout, this, [this]() {
        uint64_t pos = audioEngine.getPlayhead();
        double seconds = static_cast<double>(pos) / audioEngine.getSampleRate();
        
        // Update time label
        int mins = static_cast<int>(seconds) / 60;
        double secs = std::fmod(seconds, 60.0);
        timeLabel->setText(QString("%1:%2")
                           .arg(mins, 2, 10, QChar('0'))
                           .arg(secs, 6, 'f', 3, QChar('0')));
    });
    uiTimer->start(16); // ~60 FPS
}

void MainWindow::setupUi() {
    centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // --- Top Toolbar ---
    QWidget *toolbar = new QWidget(this);
    toolbar->setFixedHeight(60);
    toolbar->setObjectName("Toolbar");
    
    QHBoxLayout *toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(20, 10, 20, 10);

    playButton = new QPushButton("PLAY", this);
    playButton->setFixedSize(80, 40);
    connect(playButton, &QPushButton::clicked, this, &MainWindow::onPlayClicked);

    stopButton = new QPushButton("STOP", this);
    stopButton->setFixedSize(80, 40);
    connect(stopButton, &QPushButton::clicked, this, &MainWindow::onStopClicked);

    bpmLabel = new QLabel("BPM: 120.0", this);
    bpmLabel->setObjectName("InfoLabel");
    
    timeLabel = new QLabel("00:00.000", this);
    timeLabel->setObjectName("InfoLabel");

    toolbarLayout->addWidget(playButton);
    toolbarLayout->addWidget(stopButton);
    toolbarLayout->addSpacing(40);
    toolbarLayout->addWidget(bpmLabel);
    toolbarLayout->addWidget(timeLabel);
    toolbarLayout->addStretch();

    mainLayout->addWidget(toolbar);

    // --- Timeline View ---
    timeline = new TimelineWidget(this);
    mainLayout->addWidget(timeline);
}

void MainWindow::applyTheme() {
    QString qss = R"(
        QMainWindow { background-color: #18181b; }
        QWidget { color: #e4e4e7; font-family: sans-serif; }
        
        #Toolbar {
            background-color: #27272a;
            border-bottom: 1px solid #3f3f46;
        }
        
        QPushButton {
            background-color: #18181b;
            border: 1px solid #3f3f46;
            border-radius: 4px;
            font-weight: bold;
        }
        QPushButton:hover { border: 1px solid #f97316; }
        QPushButton:pressed { background-color: #f97316; color: #18181b; }
        
        #InfoLabel {
            font-family: monospace;
            font-size: 16px;
            background-color: #18181b;
            border: 1px solid #3f3f46;
            border-radius: 4px;
            padding: 5px 10px;
        }
    )";
    setStyleSheet(qss);
}

void MainWindow::onPlayClicked() {
    audioEngine.setPlaying(true);
    timeline->setPlaying(true);
    playButton->setStyleSheet("border: 1px solid #f97316; color: #f97316;");
}

void MainWindow::onStopClicked() {
    audioEngine.stopAndRewind();
    timeline->setPlaying(false);
    playButton->setStyleSheet("");
    timeLabel->setText("00:00.000");
}