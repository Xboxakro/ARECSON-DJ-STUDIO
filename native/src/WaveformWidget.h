#pragma once
#include <QWidget>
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
protected:
    void paintEvent(QPaintEvent *event) override;
private:
    void analyze(QString path);
    mutable std::mutex mutex_;
    std::vector<float> peaks_;
    std::thread worker_;
    double progress_ = 0.0;
    bool analyzing_ = false;
};