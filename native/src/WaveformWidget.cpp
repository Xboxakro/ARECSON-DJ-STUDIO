#include "WaveformWidget.h"
#include <QPainter>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QMetaObject>
#include <array>
#include <algorithm>
#include <cmath>
#include <miniaudio.h>

WaveformWidget::WaveformWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumWidth(180);
    setFocusPolicy(Qt::StrongFocus);
    setToolTip("Forma de onda multibanda · rueda del ratón para zoom");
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
        durationMs_ = 0;
        viewStart_ = 0.0;
        zoom_ = 1.0f;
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
        {
            std::lock_guard<std::mutex> lock(mutex_);
            analyzing_ = false;
        }
        QMetaObject::invokeMethod(this, [this] { update(); }, Qt::QueuedConnection);
        return;
    }
    ma_uint64 totalFrames = 0;
    const bool knownLength = ma_data_source_get_length_in_pcm_frames(&decoder, &totalFrames) == MA_SUCCESS && totalFrames > 0;
    constexpr std::size_t bins = 2400;
    std::vector<WaveformBin> peaks(bins);
    std::array<float, 2048> buffer{};
    // Three inexpensive one-pole bands provide a useful frequency-coloured
    // overview without running FFT work on the audio thread.
    float lowState = 0.0f;
    float lowMidState = 0.0f;
    constexpr float lowAlpha = 0.018f;    // approximately 140 Hz at 48 kHz
    constexpr float midAlpha = 0.16f;     // approximately 1.3 kHz at 48 kHz
    ma_uint64 cursor = 0, got = 0;
    while (ma_decoder_read_pcm_frames(&decoder, buffer.data(), 1024, &got) == MA_SUCCESS && got > 0) {
        for (ma_uint64 i = 0; i < got; ++i) {
            const float left = buffer[static_cast<std::size_t>(i) * 2];
            const float right = buffer[static_cast<std::size_t>(i) * 2 + 1];
            const float mono = (left + right) * 0.5f;
            lowState += lowAlpha * (mono - lowState);
            lowMidState += midAlpha * (mono - lowMidState);
            const float low = std::abs(lowState);
            const float mid = std::abs(lowMidState - lowState);
            const float high = std::abs(mono - lowMidState);
            const std::size_t bin = knownLength
                ? std::min(bins - 1, static_cast<std::size_t>((cursor + i) * bins / totalFrames))
                : std::min(bins - 1, static_cast<std::size_t>((cursor + i) / 1024));
            peaks[bin].low = std::max(peaks[bin].low, low);
            peaks[bin].mid = std::max(peaks[bin].mid, mid);
            peaks[bin].high = std::max(peaks[bin].high, high);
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
    if (durationMs > 0) durationMs_ = durationMs;
    if (std::abs(next - progress_) > 0.001) {
        progress_ = next;
        const double visible = 1.0 / double(zoom_);
        if (progress_ < viewStart_ || progress_ > viewStart_ + visible)
            viewStart_ = std::clamp(progress_ - visible * 0.15, 0.0, 1.0 - visible);
        update();
    }
}
void WaveformWidget::setBpm(float bpm)
{
    const float next = bpm >= 60.0f && bpm <= 200.0f ? bpm : 0.0f;
    if (std::abs(next - bpm_) > 0.05f) { bpm_ = next; update(); }
}
void WaveformWidget::setHotCues(const std::array<qint64, 4> &positions)
{
    if (hotCuePositions_ == positions) return;
    hotCuePositions_ = positions;
    update();
}
void WaveformWidget::setLoop(qint64 startMs, qint64 endMs, bool active)
{
    if (loopStartMs_ == startMs && loopEndMs_ == endMs && loopActive_ == active) return;
    loopStartMs_ = startMs;
    loopEndMs_ = endMs;
    loopActive_ = active;
    update();
}
void WaveformWidget::setZoom(float zoom)
{
    const float next = std::clamp(zoom, 1.0f, 16.0f);
    if (std::abs(next - zoom_) < 0.01f) return;
    const double center = viewStart_ + (progress_ - viewStart_) / double(zoom_);
    zoom_ = next;
    const double visible = 1.0 / double(zoom_);
    viewStart_ = std::clamp(center - visible * 0.5, 0.0, 1.0 - visible);
    update();
}
void WaveformWidget::wheelEvent(QWheelEvent *event)
{
    const float factor = event->angleDelta().y() >= 0 ? 1.25f : 0.8f;
    setZoom(zoom_ * factor);
    event->accept();
}
void WaveformWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || durationMs_ <= 0 || width() <= 0) {
        QWidget::mousePressEvent(event);
        return;
    }
    const double visible = 1.0 / double(zoom_);
    const double fraction = std::clamp(viewStart_ +
        (event->position().x() / double(width())) * visible, 0.0, 1.0);
    emit seekRequested(qint64(std::llround(fraction * double(durationMs_))));
    event->accept();
}
void WaveformWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillRect(rect(), QColor("#090d16"));
    std::vector<WaveformBin> peaks;
    bool busy = false;
    { std::lock_guard<std::mutex> lock(mutex_); peaks = peaks_; busy = analyzing_; }
    const int midY = height() / 2;
    const double visible = 1.0 / double(zoom_);
    const std::size_t count = peaks.size();
    if (!peaks.empty()) {
        const std::size_t first = std::min(count - 1, static_cast<std::size_t>(viewStart_ * count));
        const std::size_t last = std::min(count, std::max(first + 1, static_cast<std::size_t>((viewStart_ + visible) * count)));
        const double shown = double(last - first);
        const double step = double(width()) / shown;
        for (std::size_t i = first; i < last; ++i) {
            const int x = int(double(i - first) * step);
            const int lowH = std::max(1, int(std::min(1.0f, peaks[i].low * 2.8f) * (height() * 0.43)));
            const int midH = std::max(1, int(std::min(1.0f, peaks[i].mid * 2.8f) * (height() * 0.43)));
            const int highH = std::max(1, int(std::min(1.0f, peaks[i].high * 2.8f) * (height() * 0.43)));
            const int band = std::max(1, int(step));
            const bool played = (double(i) / double(count)) <= progress_;
            const QColor lowColor = played ? QColor("#ff9a70") : QColor("#36c9d5");
            const QColor midColor = played ? QColor("#e6a16c") : QColor("#a78bfa");
            const QColor highColor = played ? QColor("#f5c46b") : QColor("#72a7ff");
            painter.setPen(QPen(lowColor, band));
            painter.drawLine(x, midY - lowH, x, midY + lowH);
            painter.setPen(QPen(midColor, band));
            painter.drawLine(x, midY - midH / 2, x, midY + midH / 2);
            painter.setPen(QPen(highColor, band));
            painter.drawPoint(x, midY - highH);
            painter.drawPoint(x, midY + highH);
        }
    } else {
        painter.setPen(QColor("#a99bff"));
        painter.drawText(rect(), Qt::AlignCenter, busy ? "ANALIZANDO FORMA DE ONDA…" : "CARGA UNA CANCIÓN");
    }
    // Approximate beat ruler from detected deck BPM. This is a tempo guide,
    // not a verified downbeat/beatgrid analysis.
    if (bpm_ >= 60.0f && bpm_ <= 200.0f && durationMs_ > 0) {
        const double beatFraction = 60000.0 / double(bpm_) / double(durationMs_);
        if (beatFraction > 0.0) {
            const int firstBeat = std::max(0, int(std::floor(viewStart_ / beatFraction)));
            for (int beat = firstBeat; beat * beatFraction <= viewStart_ + visible; ++beat) {
                const double fraction = beat * beatFraction;
                const int x = int((fraction - viewStart_) / visible * width());
                if (x < 0 || x >= width()) continue;
                const bool bar = (beat % 4) == 0;
                painter.setPen(QPen(bar ? QColor("#f7d27a") : QColor("#52627b"),
                                     bar ? 2 : 1, bar ? Qt::SolidLine : Qt::DotLine));
                painter.drawLine(x, 0, x, height());
            }
        }
    }
    // Persistent hot-cue pins and the active loop range follow deck state.
    if (durationMs_ > 0) {
        auto timelineX = [&](qint64 ms) {
            const double fraction = std::clamp(double(ms) / double(durationMs_), 0.0, 1.0);
            return int((fraction - viewStart_) / visible * width());
        };
        if (loopActive_ && loopEndMs_ > loopStartMs_) {
            const int x1 = timelineX(loopStartMs_);
            const int x2 = timelineX(loopEndMs_);
            const int left = std::max(0, std::min(x1, x2));
            const int right = std::min(width(), std::max(x1, x2));
            if (right > left) {
                painter.fillRect(QRect(left, 0, right - left, height()), QColor(82, 220, 174, 28));
                painter.setPen(QPen(QColor("#52dcae"), 2));
                painter.drawLine(x1, 0, x1, height());
                painter.drawLine(x2, 0, x2, height());
                painter.setPen(QColor("#8af0ca"));
                painter.drawText(QRect(left + 3, height() - 16, std::max(20, right-left-6), 13),
                                 Qt::AlignLeft | Qt::AlignVCenter, "LOOP");
            }
        }
        const std::array<QColor, 4> cueColors{{QColor("#ff5c75"), QColor("#ffc45c"),
                                               QColor("#5cbcff"), QColor("#c08cff")}};
        for (std::size_t cue = 0; cue < hotCuePositions_.size(); ++cue) {
            if (hotCuePositions_[cue] < 0) continue;
            const int x = timelineX(hotCuePositions_[cue]);
            if (x < 0 || x >= width()) continue;
            painter.setPen(QPen(cueColors[cue], 2));
            painter.drawLine(x, 0, x, height());
            painter.setPen(cueColors[cue]);
            painter.drawText(QRect(x + 3, 17, 34, 13), Qt::AlignLeft | Qt::AlignVCenter,
                             QString("CUE %1").arg(cue + 1));
        }
    }
    painter.setPen(QPen(QColor("#ffffff"), 2));
    const double relativePlayhead = (progress_ - viewStart_) / visible;
    if (relativePlayhead >= 0.0 && relativePlayhead <= 1.0) {
        const int playhead = int(relativePlayhead * width());
        painter.drawLine(playhead, 0, playhead, height());
    }
    painter.setPen(QColor("#8e9bb3"));
    painter.drawText(QRect(7, 3, width() - 14, 14), Qt::AlignLeft | Qt::AlignVCenter,
                     QString("ZOOM %1×  ·  %2 BPM%3")
                         .arg(zoom_, 0, 'f', 1)
                         .arg(bpm_ > 0.0f ? QString::number(bpm_, 'f', 1) : QString("—"))
                         .arg(bpm_ > 0.0f ? " · REFERENCIA BPM (ORIGEN 0)" : ""));
}
