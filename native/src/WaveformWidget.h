#pragma once
#include <QWidget>
#include <array>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QString>
#include <mutex>
#include <thread>
#include <vector>

class WaveformWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit WaveformWidget(QWidget *parent = nullptr);
    ~WaveformWidget() override;
    void loadFile(const QString &path);
    void setPosition(qint64 positionMs, qint64 durationMs);
    void setBpm(float bpm);
    void setHotCues(const std::array<qint64, 4> &positions);
    void setLoop(qint64 startMs, qint64 endMs, bool active);
    void setZoom(float zoom);
signals:
    void seekRequested(qint64 positionMs);
protected:
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
private:
    struct WaveformBin {
        float low = 0.0f;
        float mid = 0.0f;
        float high = 0.0f;
    };
    void analyze(QString path);
    mutable std::mutex mutex_;
    std::vector<WaveformBin> peaks_;
    std::thread worker_;
    double progress_ = 0.0;
    qint64 durationMs_ = 0;
    float bpm_ = 0.0f;
    std::array<qint64, 4> hotCuePositions_{{-1, -1, -1, -1}};
    qint64 loopStartMs_ = 0;
    qint64 loopEndMs_ = 0;
    bool loopActive_ = false;
    float zoom_ = 1.0f;
    double viewStart_ = 0.0;
    bool analyzing_ = false;
};
