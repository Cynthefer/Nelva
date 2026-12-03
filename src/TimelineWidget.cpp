#include "TimelineWidget.h"
#include <QPainterPath>

TimelineWidget::TimelineWidget(QWidget *parent) : QWidget(parent) {
    setMinimumSize(400, 300);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setFocusPolicy(Qt::StrongFocus);

    isPlaying = false;
    currentBpm = 120.0f;
    playheadPos = 0.0f;
    zoomLevel = 1.0f;
    scrollX = 0.0f;
    scrollY = 0.0f;

    // 60 FPS Render Timer
    frameTimer = new QTimer(this);
    connect(frameTimer, &QTimer::timeout, this, &TimelineWidget::onFrameTick);
    frameTimer->start(16); // ~60 FPS
}

void TimelineWidget::setPlaying(bool playing) {
    isPlaying = playing;
}

void TimelineWidget::setBpm(float bpm) {
    currentBpm = bpm;
}

void TimelineWidget::onFrameTick() {
    if (isPlaying) {
        // Advance playhead based on BPM (approximate for UI demo)
        // 1 beat = (60 / BPM) seconds.
        playheadPos += (60.0f / currentBpm) * (16.0f / 1000.0f); 
        update(); // Trigger repaint
    }
}

void TimelineWidget::paintEvent(QPaintEvent *event) {
    (void)event;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false); // Crisp lines

    // Background
    painter.fillRect(rect(), QColor("#18181b"));

    drawGrid(painter);
    drawPlayhead(painter);
}

void TimelineWidget::drawGrid(QPainter &painter) {
    int width = this->width();
    int height = this->height();
    
    // Draw Track Lanes (Horizontal)
    int trackHeight = 80;
    for (int y = 0; y < height; y += trackHeight) {
        // Alternating lane colors
        if ((y / trackHeight) % 2 == 0) {
            painter.fillRect(0, y, width, trackHeight, QColor("#1f1f23"));
        }
        
        // Track separator line
        painter.setPen(QPen(QColor("#3f3f46"), 1));
        painter.drawLine(0, y, width, y);
    }

    // Draw Beat Lines (Vertical)
    float beatWidth = 60.0f * zoomLevel;
    int numBeats = (int)(width / beatWidth) + 2;
    
    for (int i = 0; i < numBeats; i++) {
        float x = i * beatWidth - scrollX;
        
        // Every 4th beat is a measure (thicker line)
        if (i % 4 == 0) {
            painter.setPen(QPen(QColor("#3f3f46"), 2));
        } else {
            painter.setPen(QPen(QColor("#27272a"), 1));
        }
        
        painter.drawLine((int)x, 0, (int)x, height);
    }
}

void TimelineWidget::drawPlayhead(QPainter &painter) {
    float beatWidth = 60.0f * zoomLevel;
    float x = playheadPos * beatWidth - scrollX;
    
    // Playhead line
    painter.setPen(QPen(QColor("#f97316"), 2));
    painter.drawLine((int)x, 0, (int)x, height());
    
    // Playhead head (triangle)
    QPainterPath path;
    path.moveTo(x - 6, 0);
    path.lineTo(x + 6, 0);
    path.lineTo(x, 10);
    path.closeSubpath();
    painter.fillPath(path, QColor("#f97316"));
}

void TimelineWidget::mousePressEvent(QMouseEvent *event) {
    // Click to seek (snap to grid)
    if (event->button() == Qt::LeftButton) {
        float beatWidth = 60.0f * zoomLevel;
        float clickX = event->position().x() + scrollX;
        playheadPos = clickX / beatWidth;
        update();
    }
}