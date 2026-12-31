#include "WaveformWidget.h"
#include <QPainter>
#include <QPaintEvent>
#include <QMetaObject>
#include <array>
#include <algorithm>
#include <cmath>
#include <miniaudio.h>

WaveformWidget::WaveformWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumWidth(180);
    setStyleSheet("background:#090d16;border:1px solid #343b52;border-radius:7px;");
}
WaveformWidget::~WaveformWidget()
{
    if (worker_.joinable()) worker_.join();
}
void WaveformWidget::loadFile(const QString &path)
{
    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        peaks_.clear();
        progress_ = 0.0;
        analyzing_ = true;
    }
    update();
    worker_ = std::thread(&WaveformWidget::analyze, this, path);
}
void WaveformWidget::analyze(QString path)
{
    ma_decoder decoder{};
    ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 2, 48000);
    if (ma_decoder_init_file(path.toUtf8().constData(), &config, &decoder) != MA_SUCCESS) {
        std::lock_guard<std::mutex> lock(mutex_);
        analyzing_ = false;
        return;
    }
    ma_uint64 totalFrames = 0;
    const bool knownLength = ma_data_source_get_length_in_pcm_frames(&decoder, &totalFrames) == MA_SUCCESS && totalFrames > 0;
    const std::size_t bins = 1800;
    std::vector<float> peaks(bins, 0.0f);
    std::array<float, 2048> buffer{};
    ma_uint64 cursor = 0, got = 0;
    while (ma_decoder_read_pcm_frames(&decoder, buffer.data(), 1024, &got) == MA_SUCCESS && got > 0) {
        for (ma_uint64 i = 0; i < got; ++i) {
            const float peak = std::max(std::abs(buffer[static_cast<std::size_t>(i) * 2]),
                                        std::abs(buffer[static_cast<std::size_t>(i) * 2 + 1]));
            const std::size_t bin = knownLength
                ? std::min(bins - 1, static_cast<std::size_t>((cursor + i) * bins / totalFrames))
                : std::min(bins - 1, static_cast<std::size_t>((cursor + i) / 1024));
            peaks[bin] = std::max(peaks[bin], peak);
        }
        cursor += got;
        if (!knownLength && cursor / 1024 >= bins) break;
    }
    ma_decoder_uninit(&decoder);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        peaks_ = std::move(peaks);
        analyzing_ = false;
    }
    QMetaObject::invokeMethod(this, [this] { update(); }, Qt::QueuedConnection);
}
void WaveformWidget::setPosition(qint64 positionMs, qint64 durationMs)
{
    const double next = durationMs > 0 ? std::clamp(double(positionMs) / double(durationMs), 0.0, 1.0) : 0.0;
    if (std::abs(next - progress_) > 0.001) { progress_ = next; update(); }
}
void WaveformWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillRect(rect(), QColor("#090d16"));
    std::vector<float> peaks;
    bool busy = false;
    { std::lock_guard<std::mutex> lock(mutex_); peaks = peaks_; busy = analyzing_; }
    const int mid = height() / 2;
    painter.setPen(QPen(QColor("#263149"), 1));
    painter.drawLine(0, mid, width(), mid);
    if (!peaks.empty()) {
        const double step = double(width()) / double(peaks.size());
        for (std::size_t i = 0; i < peaks.size(); ++i) {
            const int x = int(double(i) * step);
            const int h = std::max(1, int(peaks[i] * (height() * 0.43)));
            painter.setPen(QPen(double(i) / double(peaks.size()) <= progress_ ? QColor("#ff946e") : QColor("#a99bff"), std::max(1, int(step))));
            painter.drawLine(x, mid - h, x, mid + h);
        }
    } else if (busy) {
        painter.setPen(QColor("#a99bff"));
        painter.drawText(rect(), Qt::AlignCenter, "ANALYZING WAVEFORM...");
    } else {
        painter.setPen(QColor("#68718a"));
        painter.drawText(rect(), Qt::AlignCenter, "LOAD TRACK — WAVEFORM");
    }
    painter.setPen(QPen(QColor("#ffffff"), 1));
    const int playhead = int(progress_ * width());
    painter.drawLine(playhead, 0, playhead, height());
}