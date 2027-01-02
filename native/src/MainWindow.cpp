#include "MainWindow.h"
#include <QApplication>
#include <QFileDialog>
#include <QProcess>
#include <QStandardPaths>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QDirIterator>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QHash>
#include <QSet>
#include <QDateTime>
#include <QDir>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QButtonGroup>
#include <QStatusBar>
#include <QFileInfo>
#include <QMimeData>
#include <QClipboard>
#include <QUrl>
#include <QStyle>
#include <climits>
#include <algorithm>
#include <QSettings>
#include <QTime>
#include <QTimer>
#include <QElapsedTimer>
#include <QProgressBar>
#include <QDial>
#include <QDialog>
#include <QPointer>
#include <QThreadPool>
#include <QSlider>
#include <QTextBrowser>
#include <QPainter>
#include <QPixmap>
#include <QPainterPath>
#include <QTransform>
#include <QMouseEvent>
#include <QPolygonF>
#include <QMenuBar>
#include <QAction>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QListWidget>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QDockWidget>
#include <QStackedWidget>
#include <QTabWidget>
#include <QSplitter>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QDrag>
#include "WaveformWidget.h"
#include <utility>
#include <functional>
#include <cmath>
#include <memory>


class AcidPatternWidget final : public QWidget
{
public:
    struct Step { int note = 48; int length = 1; bool enabled = false; };
    using Change = std::function<void(int, const Step &)>;
    explicit AcidPatternWidget(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(190); setMaximumHeight(220);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); setMouseTracking(true);
        steps_[0]={48,1,true}; steps_[3]={48,1,true}; steps_[5]={55,2,true};
        steps_[7]={53,1,true}; steps_[10]={50,1,true}; steps_[12]={55,2,true}; steps_[15]={43,1,true};
    }
    void setChangeCallback(Change callback) { change_=std::move(callback); }
protected:
    QRectF gridRect() const { return QRectF(rect()).adjusted(25,12,-7,-20); }
    int stepAt(qreal x) const { auto r=gridRect(); return qBound(0,int((x-r.left())/(r.width()/16.0)),15); }
    int noteAt(qreal y) const { auto r=gridRect(); return 59-qBound(0,int((y-r.top())/(r.height()/12.0)),11); }
    void publish(int i) { if(change_) change_(i,steps_[static_cast<std::size_t>(i)]); update(); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing); p.fillRect(rect(),QColor("#0a111c"));
        const QRectF r=gridRect(); const qreal cw=r.width()/16.0,rh=r.height()/12.0;
        for(int row=0;row<12;++row){
            int note=59-row;
            if(note%12==0||note%12==5||note%12==7) p.fillRect(QRectF(r.left(),r.top()+row*rh,r.width(),rh),QColor("#111e2c"));
            p.setPen(QColor("#8190a7")); p.setFont(QFont("Sans Serif",7,QFont::DemiBold));
            p.drawText(QRectF(1,r.top()+row*rh,22,rh),Qt::AlignCenter,QString::number(note));
        }
        for(int i=0;i<16;++i){
            qreal x=r.left()+i*cw; p.setPen(QPen(i%4==0?QColor("#60728e"):QColor("#28364a"),i%4==0?1.4:0.7));
            p.drawLine(QPointF(x,r.top()),QPointF(x,r.bottom()));
            p.setPen(QColor("#8492a8")); p.setFont(QFont("Sans Serif",7));
            p.drawText(QRectF(x,r.bottom()+2,cw,14),Qt::AlignCenter,QString::number(i+1));
            const auto &s=steps_[static_cast<std::size_t>(i)]; if(!s.enabled) continue;
            int row=59-s.note; QRectF n(r.left()+i*cw+1.5,r.top()+row*rh+1.5,std::max(5.0,cw*std::min(s.length,4)-3.0),rh-3.0);
            p.setPen(QPen(QColor("#ffb44d"),1)); p.setBrush(QColor("#c46b25")); p.drawRoundedRect(n,3,3);
            p.setPen(QColor("#fff0cf")); p.drawLine(QPointF(n.right()-3,n.top()+2),QPointF(n.right()-3,n.bottom()-2));
        }
        p.setPen(QColor("#35445a")); p.drawRect(r);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(!gridRect().contains(e->position())) return;
        const int clickedStep=stepAt(e->position().x());
        if(e->button()==Qt::RightButton) {
            auto &target=steps_[static_cast<std::size_t>(clickedStep)];
            target.enabled=false; publish(clickedStep); e->accept(); return;
        }
        if(e->button()!=Qt::LeftButton) return;
        source_=clickedStep; auto &s=steps_[static_cast<std::size_t>(source_)];
        if(s.enabled){ qreal right=gridRect().left()+(source_+s.length)*(gridRect().width()/16.0);
            resizing_=e->position().x()>=right-7.0; dragging_=!resizing_;
        }else{s={noteAt(e->position().y()),1,true};dragging_=true;resizing_=false;publish(source_);}
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(source_<0||(!dragging_&&!resizing_)) return;
        int target=stepAt(e->position().x());
        if(resizing_){auto &s=steps_[static_cast<std::size_t>(source_)];s.length=qBound(1,target-source_+1,4);publish(source_);}
        else{
            if(target!=source_&&!steps_[static_cast<std::size_t>(target)].enabled){
                Step moved=steps_[static_cast<std::size_t>(source_)];steps_[static_cast<std::size_t>(source_)].enabled=false;
                int old=source_;source_=target;steps_[static_cast<std::size_t>(target)]=moved;publish(old);publish(target);
            }
            auto &s=steps_[static_cast<std::size_t>(source_)];int pitch=noteAt(e->position().y());
            if(s.note!=pitch){s.note=pitch;publish(source_);}
        } e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {source_=-1;dragging_=resizing_=false;e->accept();}
private:
    std::array<Step,16> steps_{}; Change change_; int source_=-1; bool dragging_=false,resizing_=false;
};

class TrackLibraryWidget final : public QListWidget
{
public:
    explicit TrackLibraryWidget(QWidget *parent = nullptr) : QListWidget(parent)
    {
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setDefaultDropAction(Qt::CopyAction);
        setAlternatingRowColors(true);
        setToolTip("Arrastra una o varias canciones desde aquí hasta el DECK A o el DECK B.");
    }
protected:
    void startDrag(Qt::DropActions) override
    {
        QList<QUrl> urls;
        for (auto *item : selectedItems()) {
            const QString path = item->data(Qt::UserRole).toString();
            if (!path.isEmpty()) urls.push_back(QUrl::fromLocalFile(path));
        }
        if (urls.isEmpty()) return;
        auto *mime = new QMimeData;
        mime->setUrls(urls);
        auto *drag = new QDrag(this);
        drag->setMimeData(mime);
        drag->exec(Qt::CopyAction);
    }
};

class ControllerFaceplate final : public QFrame
{
public:
    explicit ControllerFaceplate(QWidget *parent = nullptr) : QFrame(parent)
    {
        setFrameShape(QFrame::NoFrame);
        setObjectName("controllerWorkspace");
        setAttribute(Qt::WA_StyledBackground, true);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor("#0E1015"));
        p.setPen(QPen(QColor("#262B38"), 1.0));
        p.setBrush(QColor("#161922"));
        p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 9, 9);
    }
};

class VerticalStereoMeterWidget final : public QWidget
{
public:
    explicit VerticalStereoMeterWidget(std::function<float(int)> source, QWidget *parent = nullptr)
        : QWidget(parent), source_(std::move(source))
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        setMinimumWidth(28);
        setMaximumWidth(32);
        setMinimumHeight(200);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        timer_ = new QTimer(this);
        timer_->setInterval(33);
        connect(timer_, &QTimer::timeout, this, [this] {
            for (int channel = 0; channel < 2; ++channel) {
                const float peak = source_ ? qBound(0.0f, source_(channel), 1.0f) : 0.0f;
                levels_[static_cast<std::size_t>(channel)] =
                    peak >= levels_[static_cast<std::size_t>(channel)]
                        ? peak : levels_[static_cast<std::size_t>(channel)] * 0.82f;
            }
            update();
        });
        timer_->start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF frame = QRectF(rect()).adjusted(2, 5, -2, -5);
        p.setPen(QPen(QColor("#40516a"), 1));
        p.setBrush(QColor(5, 11, 19, 235));
        p.drawRoundedRect(frame, 5, 5);
        const qreal gap = 3.0;
        const qreal barW = (frame.width() - 10.0 - gap) / 2.0;
        const qreal top = frame.top() + 8;
        const qreal bottom = frame.bottom() - 8;
        constexpr int segments = 24;
        const qreal segmentGap = 2.0;
        const qreal segmentH = (bottom - top - (segments - 1) * segmentGap) / segments;
        for (int channel = 0; channel < 2; ++channel) {
            const int active = qBound(0, qRound(levels_[static_cast<std::size_t>(channel)] * segments), segments);
            const qreal x = frame.left() + 5 + channel * (barW + gap);
            for (int i = 0; i < segments; ++i) {
                const int fromBottom = segments - 1 - i;
                QRectF segment(x, top + i * (segmentH + segmentGap), barW, segmentH);
                QColor color;
                if (i >= 18) color = QColor("#F04455");
                else if (i >= 14) color = QColor("#F2C14E");
                else color = QColor("#36C98F");
                if (fromBottom >= active) color = QColor("#263243");
                p.setPen(Qt::NoPen);
                p.setBrush(color);
                p.drawRoundedRect(segment, 1.2, 1.2);
            }
        }
        p.setPen(QColor("#aebbd0"));
        QFont label("Sans Serif", 6, QFont::Bold);
        p.setFont(label);
        p.drawText(QRectF(frame.left(), frame.bottom()-7, frame.width(), 7),
                   Qt::AlignCenter, "L  R");
    }
private:
    std::function<float(int)> source_;
    QTimer *timer_ = nullptr;
    std::array<float, 2> levels_{{0.0f, 0.0f}};
};

class PhotoDial final : public QDial
{
public:
    explicit PhotoDial(QWidget *parent = nullptr) : QDial(parent)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        setStyleSheet("background:transparent;border:0;");
        setMinimumSize(24, 24);
        setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const qreal side = qMin(width(), height());
        const QPointF c(width()*.5, height()*.5);
        const qreal r = side*.43;
        const QRectF face(c.x()-r,c.y()-r,r*2,r*2);
        const QColor accent = objectName().contains("B") ? QColor("#FF6B00") : QColor("#00D2FF");
        p.setPen(QPen(QColor("#303849"),1.0));
        p.setBrush(QColor("#111722"));
        p.drawEllipse(face);
        p.setPen(QPen(QColor("#252D3B"),2.0));
        p.setBrush(QColor("#1B2230"));
        p.drawEllipse(face.adjusted(3,3,-3,-3));
        const qreal span = maximum()>minimum()
            ? qreal(value()-minimum())/(maximum()-minimum()) : .5;
        p.setPen(QPen(QColor("#303849"),2.2,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(face.adjusted(5,5,-5,-5),135*16,270*16);
        p.setPen(QPen(accent,2.4,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(face.adjusted(5,5,-5,-5),135*16,qRound(span*270*16));
        p.save();
        p.translate(c);
        p.rotate(135.0+span*270.0);
        p.setPen(QPen(accent,2.4,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(0,0),QPointF(0,-r*.68));
        p.setBrush(QColor("#F4F7FC"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(0,0),qMax(2.0,side*.045),qMax(2.0,side*.045));
        p.restore();
    }
};

class JogPlatterWidget final : public QWidget
{
public:
    explicit JogPlatterWidget(QWidget *parent = nullptr) : QWidget(parent)
    {
        // The global QWidget stylesheet paints opaque rectangular backgrounds.
        // This custom-painted platter must remain transparent outside its circular
        // geometry so the controller faceplate shows through around the jog.
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        setStyleSheet("background: transparent;");
        // Large premium platter: let each deck give the jog most of its vertical
        // space, while keeping a responsive ceiling for smaller laptop windows.
        setMinimumSize(190, 190);
        setMaximumSize(350, 350);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::OpenHandCursor);
        setToolTip("Arrastra el plato para hacer scratch; suelta para volver a la reproducción.");
        motionStopTimer_ = new QTimer(this);
        motionStopTimer_->setSingleShot(true);
        motionStopTimer_->setInterval(70);
        connect(motionStopTimer_, &QTimer::timeout, this, [this] {
            if (touched_ && moveCallback_) moveCallback_(0.0f);
        });
        spinTimer_ = new QTimer(this);
        spinTimer_->setInterval(33);
        connect(spinTimer_, &QTimer::timeout, this, [this] {
            // 33⅓ RPM ≈ 198 degrees per second.
            markerAngle_ = std::fmod(markerAngle_ + 6.6, 360.0);
            update();
        });
    }
    QSize sizeHint() const override { return QSize(340, 340); }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return width; }
    void setTouchCallback(std::function<void(bool)> callback) { touchCallback_ = std::move(callback); }
    void setMoveCallback(std::function<void(float)> callback) { moveCallback_ = std::move(callback); }
    void setPlaying(bool playing) {
        playing_ = playing;
        if (playing_ && !touched_) spinTimer_->start();
        else spinTimer_->stop();
    }
    void setHardwareTouch(bool touched) {
        touched_ = touched;
        if (touched_) spinTimer_->stop();
        else if (playing_) spinTimer_->start();
        update();
    }
    void advanceMarker(qreal degrees) {
        markerAngle_ = std::fmod(markerAngle_ + degrees, 360.0);
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const qreal side = qMin(width(), height());
        const QPointF center(width() * .5, height() * .5);
        const qreal radius = side * .465;
        const QRectF disc(center.x()-radius, center.y()-radius, radius*2, radius*2);
        const QColor accent = objectName().contains("B") ? QColor("#FF6B00") : QColor("#00D2FF");

        // Flat, high-contrast platter: no faux plastic, bevels or textures.
        p.setPen(QPen(QColor("#303849"), 1.0));
        p.setBrush(QColor("#0B0E14"));
        p.drawEllipse(disc);
        p.setPen(QPen(QColor("#202838"), 1.0));
        p.setBrush(QColor("#111722"));
        p.drawEllipse(disc.adjusted(8,8,-8,-8));

        // Progress ring and active playhead.
        const QRectF ring = disc.adjusted(5,5,-5,-5);
        p.setPen(QPen(QColor("#252D3B"), 5.0, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ring, 90*16, -360*16);
        const qreal progress = property("trackProgress").toDouble();
        if (progress > 0.0) {
            p.setPen(QPen(accent, 5.0, Qt::SolidLine, Qt::RoundCap));
            p.drawArc(ring, 90*16, -qRound(qBound(0.0, progress, 1.0)*360*16));
        }
        p.save();
        p.translate(center);
        p.rotate(markerAngle_);
        p.setPen(QPen(touched_ ? QColor("#FFFFFF") : accent, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, -radius*.78), QPointF(0, -radius*.98));
        p.setBrush(touched_ ? QColor("#FFFFFF") : accent);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(0, -radius*.98), 3.2, 3.2);
        p.restore();

        // Minimal central readout; values are updated by the owning deck.
        const QString bpm = property("bpmText").toString().isEmpty()
            ? QString("--.-") : property("bpmText").toString();
        const QString time = property("timeText").toString().isEmpty()
            ? QString("00:00") : property("timeText").toString();
        p.setPen(QColor("#F3F6FB"));
        QFont bpmFont("DejaVu Sans", qMax(13, int(side*.075)), QFont::DemiBold);
        p.setFont(bpmFont);
        p.drawText(QRectF(center.x()-radius*.62, center.y()-radius*.18,
                          radius*1.24, radius*.38), Qt::AlignCenter, bpm);
        p.setPen(QColor("#929BAD"));
        p.setFont(QFont("DejaVu Sans Mono", qMax(8, int(side*.035)), QFont::Medium));
        p.drawText(QRectF(center.x()-radius*.62, center.y()+radius*.18,
                          radius*1.24, radius*.2), Qt::AlignCenter, time);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button()!=Qt::LeftButton) return;
        touched_=true; lastAngle_=angleAt(e->position()); motionClock_.start();
        spinTimer_->stop();
        motionStopTimer_->stop();
        setCursor(Qt::ClosedHandCursor);
        if(touchCallback_) touchCallback_(true);
        update(); e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if(!touched_) return;
        const qreal a=angleAt(e->position());
        qreal delta=a-lastAngle_;
        while(delta>180) delta-=360;
        while(delta<-180) delta+=360;
        lastAngle_=a; markerAngle_+=delta;
        const qint64 elapsedMs = qMax<qint64>(1, motionClock_.restart());
        // A 33⅓ RPM record turns at about 198 degrees per second.
        // Convert pointer angular velocity into a playback-rate ratio instead
        // of treating an angle delta as a fixed speed.
        if(moveCallback_ && qAbs(delta)>0.01) {
            const float rate = static_cast<float>((delta * 1000.0 / elapsedMs) / 198.0);
            moveCallback_(std::clamp(rate, -8.0f, 8.0f));
            motionStopTimer_->start();
        }
        update(); e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if(e->button()!=Qt::LeftButton || !touched_) return;
        touched_=false; motionStopTimer_->stop();
        if(moveCallback_) moveCallback_(0.0f);
        setCursor(Qt::OpenHandCursor);
        if(touchCallback_) touchCallback_(false);
        if (playing_) spinTimer_->start();
        update(); e->accept();
    }
private:
    qreal angleAt(const QPointF &point) const
    {
        const QPointF d=point-QPointF(width()/2.0,height()/2.0);
        return std::atan2(d.y(),d.x())*180.0/3.14159265359;
    }
    std::function<void(bool)> touchCallback_;
    std::function<void(float)> moveCallback_;
    qreal lastAngle_=0;
    qreal markerAngle_=-90;
    QElapsedTimer motionClock_;
    QTimer *motionStopTimer_ = nullptr;
    QTimer *spinTimer_ = nullptr;
    bool playing_=false;
    bool touched_=false;
};

class FrequencyLinesWidget final : public QWidget
{
public:
    explicit FrequencyLinesWidget(std::function<float(int)> source, QWidget *parent = nullptr)
        : QWidget(parent), source_(std::move(source))
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        setStyleSheet("background:transparent;border:0;");
        setMinimumHeight(64);
        setMaximumHeight(76);
        auto *timer = new QTimer(this);
        timer->setInterval(33);
        connect(timer, &QTimer::timeout, this, [this] {
            for (int band = 0; band < 8; ++band) {
                const float raw = source_ ? std::clamp(source_(band), 0.0f, 1.0f) : 0.0f;
                const auto index = static_cast<std::size_t>(band);
                levels_[index] = raw >= levels_[index] ? raw : levels_[index] * 0.78f;
            }
            update();
        });
        timer->start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF area = QRectF(rect()).adjusted(10, 7, -10, -17);
        p.setPen(QPen(QColor("#263149"), 1));
        for (int i = 1; i < 4; ++i) {
            const qreal y = area.top() + area.height() * i / 4.0;
            p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        }

        constexpr int bands = 8;
        const qreal gap = 5.0;
        const qreal barWidth = (area.width() - gap * (bands - 1)) / bands;
        for (int band = 0; band < bands; ++band) {
            const qreal x = area.left() + band * (barWidth + gap);
            const qreal value = std::clamp<qreal>(levels_[static_cast<std::size_t>(band)], 0.0, 1.0);
            const qreal barHeight = value * area.height();
            const QRectF bar(x, area.bottom() - barHeight, barWidth, barHeight);
            QLinearGradient gradient(bar.topLeft(), bar.bottomLeft());
            gradient.setColorAt(0.0, QColor("#ff657e"));
            gradient.setColorAt(0.42, QColor("#ffb45e"));
            gradient.setColorAt(1.0, QColor("#59d9c8"));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#182536"));
            p.drawRoundedRect(QRectF(x, area.top(), barWidth, area.height()), 2, 2);
            p.setBrush(gradient);
            if (barHeight > 1.0) p.drawRoundedRect(bar, 2, 2);
        }

        // Keep the three frequency captions in independent thirds. Drawing
        // all three into the same full-width rectangle caused the labels to
        // collide and produced the stray-looking glyph/line on compact decks.
        p.setPen(QColor("#8992aa"));
        p.setFont(QFont("Sans Serif", 8, QFont::DemiBold));
        const QRectF captions(8, height() - 16, width() - 16, 13);
        const qreal third = captions.width() / 3.0;
        p.drawText(QRectF(captions.left(), captions.top(), third, captions.height()),
                   Qt::AlignLeft | Qt::AlignVCenter, "55 Hz");
        p.drawText(QRectF(captions.left() + third, captions.top(), third, captions.height()),
                   Qt::AlignHCenter | Qt::AlignVCenter, "440 Hz");
        p.drawText(QRectF(captions.left() + 2.0 * third, captions.top(), third, captions.height()),
                   Qt::AlignRight | Qt::AlignVCenter, "7 kHz");
    }
private:
    std::function<float(int)> source_;
    std::array<float, 8> levels_{{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};
};

class PartyModeVisualizer final : public QWidget
{
public:
    explicit PartyModeVisualizer(AudioEngine *audio, QWidget *parent = nullptr)
        : QWidget(parent), audio_(audio)
    {
        setMinimumSize(640, 360);
        setAttribute(Qt::WA_OpaquePaintEvent);
        timer_.setInterval(33);
        QObject::connect(&timer_, &QTimer::timeout, this, [this] {
            phase_ += mode_ == 1 ? 0.012 : 0.045;
            update();
        });
        timer_.start();
    }

    void setMode(int mode)
    {
        mode_ = qBound(0, mode, 2);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal w = width(), h = height();
        p.fillRect(rect(), QColor("#02030a"));

        // Subtle atmospheric haze behind the three reactive light columns.
        QRadialGradient haze(QPointF(w * .5, h * .72), w * .72);
        haze.setColorAt(0, QColor(35, 18, 68, 72));
        haze.setColorAt(.55, QColor(12, 12, 36, 34));
        haze.setColorAt(1, QColor(0, 0, 0, 0));
        p.fillRect(rect(), haze);

        // Read the post-crossfader master spectrum: muted decks and silent
        // channels therefore cannot keep the room lights dancing.
        const float bass = audio_ ? audio_->masterFrequencyLevel(0) : 0.0f;
        const float mid = audio_ ? (audio_->masterFrequencyLevel(2) + audio_->masterFrequencyLevel(3)) * .5f : 0.0f;
        const float high = audio_ ? (audio_->masterFrequencyLevel(5) + audio_->masterFrequencyLevel(6) + audio_->masterFrequencyLevel(7)) / 3.0f : 0.0f;
        const std::array<float, 3> energy{{
            std::clamp(bass * 2.2f, 0.0f, 1.0f),
            std::clamp(mid * 2.0f, 0.0f, 1.0f),
            std::clamp(high * 2.4f, 0.0f, 1.0f)
        }};
        // STROBE is triggered by a real low-frequency rise, not a free-running
        // timer. Keep the flash tinted and brief instead of flashing white.
        if (mode_ == 2 && energy[0] > .34f && lastBass_ <= .34f)
            strobeFrames_ = 2;
        lastBass_ = energy[0];
        const std::array<qreal, 3> centres{{.18, .50, .82}};
        const std::array<qreal, 3> hues{{330.0, 195.0, 275.0}};
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        for (int i = 0; i < 3; ++i) {
            const qreal rawPulse = .12 + energy[static_cast<std::size_t>(i)] * .88;
            const qreal pulse = mode_ == 1 ? .18 + rawPulse * .34 : rawPulse;
            const qreal sway = std::sin(phase_ * (i == 1 ? .72 : 1.0) + i * 2.1) * w * (mode_ == 1 ? .012 : .035);
            const qreal x = w * centres[static_cast<std::size_t>(i)] + sway;
            const qreal spread = w * (.055 + pulse * .045);
            QColor core = QColor::fromHsvF(std::fmod(hues[static_cast<std::size_t>(i)] / 360.0 + phase_ * .012, 1.0), .88, 1.0);
            const int alpha = mode_ == 1 ? 30 + qRound(pulse * 75.0) : 45 + qRound(pulse * 150.0);

            QRadialGradient pool(QPointF(x, h * .91), spread * 3.6);
            QColor poolColor = core; poolColor.setAlpha(alpha / 2);
            pool.setColorAt(0, poolColor);
            pool.setColorAt(1, QColor(0, 0, 0, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(pool);
            p.drawEllipse(QPointF(x, h * .91), spread * 3.6, h * .20);

            QLinearGradient shaft(QPointF(x, h * .08), QPointF(x, h * .96));
            QColor top = core; top.setAlpha(0);
            QColor middle = core; middle.setAlpha(alpha);
            QColor bottom = core; bottom.setAlpha(8);
            shaft.setColorAt(0, top);
            shaft.setColorAt(.38, middle);
            shaft.setColorAt(1, bottom);
            QPolygonF beam;
            beam << QPointF(x - spread * .16, 0)
                 << QPointF(x + spread * .16, 0)
                 << QPointF(x + spread * (1.1 + pulse * .65), h)
                 << QPointF(x - spread * (1.1 + pulse * .65), h);
            p.setBrush(shaft);
            p.drawPolygon(beam);

            QRadialGradient flare(QPointF(x, h * (.30 + .08 * std::sin(phase_ + i))), spread * (1.5 + pulse));
            QColor flareColor = core; flareColor.setAlpha(alpha);
            flare.setColorAt(0, flareColor);
            flare.setColorAt(1, QColor(0, 0, 0, 0));
            p.setBrush(flare);
            p.drawEllipse(QPointF(x, h * .30), spread * (1.5 + pulse), h * .25);
        }

        // Tiny high-frequency sparkles; no flashing full-screen white frames.
        const float sparkle = std::max(energy[1], energy[2]);
        if (mode_ != 1 && sparkle > .08f) {
            QColor spark(210, 230, 255, qRound(sparkle * 65));
            p.setPen(QPen(spark, 1.0));
            for (int i = 0; i < 18; ++i) {
                const qreal x = std::fmod((i * 97.0 + phase_ * 90.0), qMax<qreal>(1, w));
                const qreal y = h * (.12 + .72 * std::fmod(i * .173, 1.0));
                p.drawPoint(QPointF(x, y));
            }
        }
        if (mode_ == 2 && strobeFrames_ > 0) {
            QColor bassFlash("#a84cff");
            bassFlash.setAlpha(strobeFrames_ == 2 ? 58 : 26);
            p.fillRect(rect(), bassFlash);
            --strobeFrames_;
        }
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

private:
    AudioEngine *audio_ = nullptr;
    QTimer timer_;
    int mode_ = 0;
    int strobeFrames_ = 0;
    float lastBass_ = 0.0f;
    qreal phase_ = 0.0;
};

static QString timeText(qint64 ms)
{
    const qint64 seconds = qMax<qint64>(0, ms / 1000);
    return QString("%1:%2").arg(seconds / 60, 2, 10, QLatin1Char('0'))
                           .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), leftDeck(&engine, 0), rightDeck(&engine, 1)
{
    setWindowTitle("ARECSON DJ STUDIO PRO");

    // Make the top navigation read as a row of real, clickable controls.
    // Apply this to the menu bar itself so both dropdown menus and direct
    // actions (GUIDE, CREDITS, WELCOME) share the same clear button language.
    menuBar()->setNativeMenuBar(false);
    menuBar()->setMinimumHeight(46);
    menuBar()->setContentsMargins(8, 5, 8, 5);
    menuBar()->setStyleSheet(R"(
        QMenuBar {
            background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                stop:0 #151f2d, stop:1 #0b111b);
            color: #dce7f5;
            border-bottom: 1px solid #35465d;
            spacing: 7px;
            padding: 5px 8px;
        }
        QMenuBar::item {
            background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                stop:0 #26364a, stop:1 #182536);
            color: #dce7f5;
            border: 1px solid #50647e;
            border-bottom: 2px solid #62d9c8;
            border-radius: 7px;
            padding: 7px 15px;
            margin: 1px 2px;
            spacing: 5px;
            font-size: 10px;
            font-weight: 800;
        }
        QMenuBar::item:hover, QMenuBar::item:selected {
            background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                stop:0 #38536e, stop:1 #22364c);
            color: #ffffff;
            border: 1px solid #80e8dc;
            border-bottom: 2px solid #80e8dc;
        }
        QMenuBar::item:pressed {
            background: #102c34;
            color: #8ffff0;
            border: 1px solid #62d9c8;
            border-bottom: 2px solid #62d9c8;
            padding-top: 8px;
            padding-bottom: 6px;
        }
        QMenu {
            background: #111a27;
            color: #e2eaf5;
            border: 1px solid #50647e;
            padding: 5px;
        }
        QMenu::item {
            background: transparent;
            color: #dce7f5;
            padding: 8px 24px 8px 12px;
            border-radius: 5px;
            font-size: 10px;
        }
        QMenu::item:selected {
            background: #29445a;
            color: #ffffff;
        }
        QMenu::separator {
            height: 1px;
            background: #35465d;
            margin: 5px 7px;
        }
    )");
    auto *programMenu = menuBar()->addMenu("PROGRAMA");
    auto *recordWavAction = programMenu->addAction("Grabar sesión en WAV…");
    connect(recordWavAction, &QAction::triggered, this, [this] {
        if (engine.isRecording()) {
            stopSessionRecording();
            return;
        }
        const QString suggested = QDir::homePath() + "/ARECSON_Sesion_" +
            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".wav";
        QString path = QFileDialog::getSaveFileName(this, "Guardar sesión sin compresión",
            suggested, "Audio WAV estéreo (*.wav)");
        if (path.isEmpty()) return;
        if (!path.endsWith(".wav", Qt::CaseInsensitive)) path += ".wav";
        mp3RecordingTempPath.clear();
        mp3RecordingFinalPath.clear();
        if (!engine.startRecording(path.toStdString())) {
            QMessageBox::warning(this, "Grabación", "No se pudo iniciar la grabación. Comprueba si ya hay una sesión grabándose.");
            return;
        }
        statusBar()->showMessage("Grabando sesión master en WAV · 48 kHz / 16 bit", 5000);
    });
    auto *recordMp3Action = programMenu->addAction("Grabar sesión en MP3 (320 kbps)…");
    connect(recordMp3Action, &QAction::triggered, this, [this] {
        if (engine.isRecording()) {
            QMessageBox::information(this, "Grabación activa", "Detén primero la grabación actual antes de iniciar otra.");
            return;
        }
        const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty()) {
            QMessageBox::warning(this, "MP3 no disponible",
                "No se encuentra FFmpeg en el sistema. Instálalo para habilitar la conversión MP3. "
                "La grabación WAV seguirá disponible.");
            return;
        }
        const QString suggested = QDir::homePath() + "/ARECSON_Sesion_" +
            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".mp3";
        QString finalPath = QFileDialog::getSaveFileName(this, "Guardar sesión MP3",
            suggested, "Audio MP3 (*.mp3)");
        if (finalPath.isEmpty()) return;
        if (!finalPath.endsWith(".mp3", Qt::CaseInsensitive)) finalPath += ".mp3";
        const QString tempPath = finalPath + ".recording.wav";
        if (!engine.startRecording(tempPath.toStdString())) {
            QMessageBox::warning(this, "Grabación", "No se pudo iniciar la grabación. Comprueba si ya hay una sesión grabándose.");
            return;
        }
        mp3RecordingTempPath = tempPath;
        mp3RecordingFinalPath = finalPath;
        statusBar()->showMessage("Grabando sesión master · se convertirá a MP3 320 kbps al detener", 6000);
    });
    auto *stopRecordAction = programMenu->addAction("Detener y guardar grabación");
    connect(stopRecordAction, &QAction::triggered, this, [this] {
        stopSessionRecording();
    });
    programMenu->addSeparator();
    auto *exitAction = programMenu->addAction("Salir");
    exitAction->setShortcut(QKeySequence("Alt+F4"));
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    auto *songsMenu = menuBar()->addMenu("CANCIONES");
    auto *openDeckA = songsMenu->addAction("Abrir canción en DECK A…");
    openDeckA->setShortcut(QKeySequence("Ctrl+1"));
    connect(openDeckA, &QAction::triggered, this, [this] {
        loadTrackIntoDeck(&leftDeck, leftWaveform);
    });
    auto *openDeckB = songsMenu->addAction("Abrir canción en DECK B…");
    openDeckB->setShortcut(QKeySequence("Ctrl+2"));
    connect(openDeckB, &QAction::triggered, this, [this] {
        loadTrackIntoDeck(&rightDeck, rightWaveform);
    });
    songsMenu->addSeparator();
    auto *openAnyDeck = songsMenu->addAction("Abrir canción y elegir deck…");
    connect(openAnyDeck, &QAction::triggered, this, [this] {
        auto *dialog = new QDialog(this);
        dialog->setWindowTitle("¿En qué deck quieres cargarla?");
        auto *buttons = new QHBoxLayout(dialog);
        auto *a = new QPushButton("DECK A");
        auto *b = new QPushButton("DECK B");
        buttons->addWidget(a);
        buttons->addWidget(b);
        connect(a, &QPushButton::clicked, dialog, [this, dialog] {
            dialog->accept();
            loadTrackIntoDeck(&leftDeck, leftWaveform);
        });
        connect(b, &QPushButton::clicked, dialog, [this, dialog] {
            dialog->accept();
            loadTrackIntoDeck(&rightDeck, rightWaveform);
        });
        dialog->exec();
        dialog->deleteLater();
    });
    auto *keyboardMenu = menuBar()->addMenu("TECLADO");
    auto addKeyboardAction = [this, keyboardMenu](const QString &label, const QKeySequence &shortcut,
                                                   const std::function<void()> &callback) {
        auto *action = keyboardMenu->addAction(label);
        const QString settingsKey = QString("keyboard/%1").arg(label);
        QSettings settings("ARECSON", "DJ STUDIO");
        action->setProperty("factoryShortcut", shortcut.toString(QKeySequence::PortableText));
        action->setShortcut(QKeySequence(settings.value(settingsKey, shortcut.toString()).toString()));
        keyboardActions.insert(label, action);
        connect(action, &QAction::triggered, this, callback);
    };
    addKeyboardAction("PLAY Deck A", QKeySequence("A"), [this] { leftDeck.play(); });
    addKeyboardAction("CUE Deck A", QKeySequence("S"), [this] { leftDeck.returnToCue(); });
    addKeyboardAction("PLAY Deck B", QKeySequence("D"), [this] { rightDeck.play(); });
    addKeyboardAction("CUE Deck B", QKeySequence("F"), [this] { rightDeck.returnToCue(); });
    keyboardMenu->addSeparator();
    addKeyboardAction("Pausa ambos decks", QKeySequence(Qt::Key_Space), [this] {
        leftDeck.pause();
        rightDeck.pause();
    });
    keyboardMenu->addSeparator();
    addKeyboardAction("Deck A — Pad 1", QKeySequence("Q"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_A1")) button->click(); });
    addKeyboardAction("Deck A — Pad 2", QKeySequence("W"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_A2")) button->click(); });
    addKeyboardAction("Deck A — Pad 3", QKeySequence("E"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_A3")) button->click(); });
    addKeyboardAction("Deck A — Pad 4", QKeySequence("R"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_A4")) button->click(); });
    keyboardMenu->addSeparator();
    addKeyboardAction("Deck B — Pad 1", QKeySequence("U"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_B1")) button->click(); });
    addKeyboardAction("Deck B — Pad 2", QKeySequence("I"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_B2")) button->click(); });
    addKeyboardAction("Deck B — Pad 3", QKeySequence("O"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_B3")) button->click(); });
    addKeyboardAction("Deck B — Pad 4", QKeySequence("P"), [this] { if (QPushButton *button = midiButtons.value("HOTCUE_B4")) button->click(); });

    keyboardMenu->addSeparator();
    auto *configureKeys = keyboardMenu->addAction("Personalizar asignación de teclas…");
    connect(configureKeys, &QAction::triggered, this, [this] {
        QDialog dialog(this);
        dialog.setWindowTitle("Personalizar teclado — ARECSON DJ STUDIO PRO");
        dialog.resize(520, 560);
        auto *layout = new QVBoxLayout(&dialog);
        auto *form = new QFormLayout;
        QHash<QString, QKeySequenceEdit*> editors;
        for (auto it = keyboardActions.cbegin(); it != keyboardActions.cend(); ++it) {
            auto *editor = new QKeySequenceEdit(it.value()->shortcut(), &dialog);
            editor->setClearButtonEnabled(true);
            editors.insert(it.key(), editor);
            form->addRow(it.key(), editor);
        }
        layout->addWidget(new QLabel("Asigna teclas distintas a cada función. Deja una asignación vacía para desactivarla.", &dialog));
        layout->addLayout(form);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, editors, this] {
            QHash<QString, QString> used;
            for (auto it = editors.cbegin(); it != editors.cend(); ++it) {
                const QString sequence = it.value()->keySequence().toString(QKeySequence::PortableText);
                if (sequence.isEmpty()) continue;
                if (used.contains(sequence)) {
                    statusBar()->showMessage("No se guardó: la tecla " + sequence + " está asignada a dos funciones.", 6000);
                    return;
                }
                used.insert(sequence, it.key());
            }
            QSettings settings("ARECSON", "DJ STUDIO");
            for (auto it = editors.cbegin(); it != editors.cend(); ++it) {
                const QKeySequence sequence = it.value()->keySequence();
                keyboardActions.value(it.key())->setShortcut(sequence);
                settings.setValue(QString("keyboard/%1").arg(it.key()), sequence.toString(QKeySequence::PortableText));
            }
            statusBar()->showMessage("Asignación de teclado guardada.", 4000);
            dialog.accept();
        });
        dialog.exec();
    });

    keyboardMenu->addSeparator();
    auto *resetMappings = keyboardMenu->addAction("Restablecer teclado…");
    connect(resetMappings, &QAction::triggered, this, [this] {
        const auto answer = QMessageBox::question(this, "Restablecer teclado",
            "Se restaurarán únicamente los atajos de teclado originales. "
            "Los mapeos MIDI aprendidos de la controladora se conservarán. ¿Continuar?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;

        QSettings settings("ARECSON", "DJ STUDIO");
        settings.remove("keyboard");
        settings.sync();
        for (auto it = keyboardActions.begin(); it != keyboardActions.end(); ++it) {
            const QString factory = it.value()->property("factoryShortcut").toString();
            it.value()->setShortcut(QKeySequence::fromString(factory, QKeySequence::PortableText));
        }

        statusBar()->showMessage(
            "Atajos de teclado restaurados. Los mapeos MIDI se han conservado.",
            5000);
    });

    auto *guideAction = menuBar()->addAction("GUÍA PARA APRENDER");
    connect(guideAction, &QAction::triggered, this, [this] {
        auto *dialog = new QDialog(this);
        dialog->setWindowTitle("ARECSON DJ STUDIO PRO — Manual de iniciación");
        dialog->resize(980, 760);
        auto *dialogLayout = new QVBoxLayout(dialog);
        auto *browser = new QTextBrowser(dialog);
        browser->setOpenExternalLinks(true);
        browser->setSource(QUrl("qrc:/guide/index.html"));
        dialogLayout->addWidget(browser);
        dialog->exec();
        dialog->deleteLater();
    });
    auto *voiceFxAction = menuBar()->addAction("VOICE FX");
    connect(voiceFxAction, &QAction::triggered, this, [this] {
        QDialog dialog(this);
        dialog.setWindowTitle("ARECSON VOICE FX — Micrófono");
        dialog.setMinimumWidth(440);
        auto *layout = new QVBoxLayout(&dialog);
        auto *status = new QLabel(engine.microphoneAvailable()
            ? "Entrada de micrófono abierta."
            : "No se ha podido abrir el micrófono. Comprueba los permisos del sistema.", &dialog);
        status->setWordWrap(true);
        layout->addWidget(status);
        auto *inputDevice = new QComboBox(&dialog);
        inputDevice->setObjectName("voiceFxInputDevice");
        inputDevice->addItem("Entrada predeterminada del sistema");
        const auto availableInputs = engine.inputDevices();
        int defaultInputIndex = -1;
        for (std::size_t i = 0; i < availableInputs.size(); ++i) {
            inputDevice->addItem(QString::fromStdString(availableInputs[i].name));
            if (availableInputs[i].isDefault) defaultInputIndex = static_cast<int>(i);
        }
        inputDevice->setCurrentIndex(defaultInputIndex >= 0 ? defaultInputIndex + 1 : 0);
        inputDevice->setToolTip("Selecciona la entrada física de micrófono; las salidas de audio no se modifican.");
        layout->addWidget(new QLabel("ENTRADA DE MICRÓFONO", &dialog));
        layout->addWidget(inputDevice);
        auto *enabled = new QCheckBox("MIC ON / OFF", &dialog);
        enabled->setEnabled(engine.microphoneAvailable());
        layout->addWidget(enabled);
        layout->addWidget(new QLabel("SEÑAL DE ENTRADA · MEDIDOR REAL", &dialog));
        auto *micMeter = new QProgressBar(&dialog);
        micMeter->setRange(0, 1000);
        micMeter->setValue(0);
        micMeter->setTextVisible(false);
        micMeter->setEnabled(engine.microphoneAvailable());
        micMeter->setFixedHeight(14);
        layout->addWidget(micMeter);
        auto *micMeterTimer = new QTimer(&dialog);
        micMeterTimer->setInterval(40);
        connect(micMeterTimer, &QTimer::timeout, &dialog, [this, micMeter] {
            micMeter->setValue(qRound(std::clamp(engine.microphonePeak(), 0.0f, 1.0f) * 1000.0f));
        });
        micMeterTimer->start();
        auto *gainLabel = new QLabel("VOLUMEN DE VOZ", &dialog);
        layout->addWidget(gainLabel);
        auto *gain = new QSlider(Qt::Horizontal, &dialog);
        gain->setRange(0, 200);
        gain->setValue(80);
        gain->setEnabled(engine.microphoneAvailable());
        layout->addWidget(gain);
        auto *echoLabel = new QLabel("ECHO / DELAY", &dialog);
        layout->addWidget(echoLabel);
        auto *echo = new QSlider(Qt::Horizontal, &dialog);
        echo->setRange(0, 85);
        echo->setValue(0);
        echo->setEnabled(engine.microphoneAvailable());
        layout->addWidget(echo);
        auto *reverbLabel = new QLabel("REVERB · AMBIENTE", &dialog);
        layout->addWidget(reverbLabel);
        auto *reverb = new QSlider(Qt::Horizontal, &dialog);
        reverb->setRange(0, 90);
        reverb->setValue(0);
        reverb->setEnabled(engine.microphoneAvailable());
        layout->addWidget(reverb);
        auto *effectLabel = new QLabel("VOICE FX · PROCESAMIENTO EN TIEMPO REAL", &dialog);
        layout->addWidget(effectLabel);
        auto *effect = new QComboBox(&dialog);
        effect->addItems({"CLEAN", "RADIO", "DISTORTION", "ROBOT"});
        effect->setCurrentIndex(0);
        effect->setEnabled(engine.microphoneAvailable());
        layout->addWidget(effect);
        auto *monitorLabel = new QLabel("MONITORIZACIÓN: MICRÓFONO → SALIDA MASTER", &dialog);
        monitorLabel->setStyleSheet("color:#66d9c8;font-weight:800;");
        layout->addWidget(monitorLabel);
        auto *hint = new QLabel("MIC ON activa la escucha del micrófono por la salida principal. El eco se mezcla después del efecto; evita orientar el micrófono hacia los altavoces para prevenir acoples.", &dialog);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto *recordTitle = new QLabel("VOICE RECORDER · GRABAR VOZ + MASTER", &dialog);
        recordTitle->setStyleSheet("color:#66d9c8;font-weight:900;font-size:15px;margin-top:8px;");
        layout->addWidget(recordTitle);
        auto *recordStatus = new QLabel("Listo para grabar. WAV con voz y efectos aplicados en tiempo real.", &dialog);
        recordStatus->setWordWrap(true);
        layout->addWidget(recordStatus);
        auto *recordButtons = new QHBoxLayout;
        auto *recordStart = new QPushButton("● GRABAR WAV", &dialog);
        auto *recordStop = new QPushButton("■ DETENER Y GUARDAR", &dialog);
        recordStop->setEnabled(false);
        recordButtons->addWidget(recordStart);
        recordButtons->addWidget(recordStop);
        layout->addLayout(recordButtons);
        auto *recordTimer = new QTimer(&dialog);
        recordTimer->setInterval(150);
        connect(recordTimer, &QTimer::timeout, &dialog, [this, recordStatus, recordStart, recordStop] {
            if (engine.isRecording()) {
                recordStatus->setText(engine.recordingFailed()
                    ? "Error al escribir la grabación."
                    : "REC · Grabando master con voz y efectos procesados…");
                recordStart->setEnabled(false);
                recordStop->setEnabled(true);
            } else if (recordStop->isEnabled()) {
                recordStatus->setText(engine.recordingFailed()
                    ? "No se pudo guardar el archivo. Comprueba permisos y espacio."
                    : "Grabación WAV finalizada y guardada.");
                recordStart->setEnabled(true);
                recordStop->setEnabled(false);
            }
        });
        recordTimer->start();
        connect(recordStart, &QPushButton::clicked, &dialog, [this, &dialog, recordStatus, recordStart, recordStop] {
            if (!engine.microphoneAvailable()) {
                QMessageBox::warning(&dialog, "VOICE RECORDER", "Selecciona primero una entrada de micrófono disponible.");
                return;
            }
            const QString folder = QStandardPaths::writableLocation(QStandardPaths::MusicLocation) + "/ARECSON Grabaciones";
            QDir().mkpath(folder);
            const QString suggested = folder + "/ARECSON_VOICE_" +
                QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".wav";
            const QString path = QFileDialog::getSaveFileName(&dialog, "Guardar grabación de voz", suggested, "Audio WAV (*.wav)");
            if (path.isEmpty()) return;
            if (!engine.startRecording(path.toStdString())) {
                recordStatus->setText("No se pudo iniciar. Comprueba si ya hay otra grabación activa.");
                return;
            }
            engine.setMicrophoneEnabled(true);
            recordStatus->setText("Preparando grabación…");
            recordStart->setEnabled(false);
            recordStop->setEnabled(true);
        });
        connect(recordStop, &QPushButton::clicked, &dialog, [this, recordStatus] {
            engine.stopRecording();
            recordStatus->setText("Finalizando WAV y guardando los últimos datos…");
        });
        auto *close = new QPushButton("CERRAR", &dialog);
        layout->addWidget(close);
        connect(inputDevice, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
                [this, inputDevice, status, enabled, gain, echo, reverb, effect, micMeter](int index) {
            const bool wasEnabled = enabled->isChecked();
            const bool opened = engine.startMicrophone(index == 0 ? -1 : index - 1);
            if (opened && wasEnabled) engine.setMicrophoneEnabled(true);
            status->setText(opened
                ? QString("Micrófono activo: %1").arg(inputDevice->currentText())
                : QString("No se pudo abrir %1. Comprueba permisos o conexión.")
                    .arg(inputDevice->currentText()));
            enabled->setEnabled(opened);
            micMeter->setEnabled(opened);
            gain->setEnabled(opened);
            echo->setEnabled(opened);
            reverb->setEnabled(opened);
            effect->setEnabled(opened);
            if (!opened) enabled->setChecked(false);
        });
        connect(enabled, &QCheckBox::toggled, this, [this](bool on) { engine.setMicrophoneEnabled(on); });
        connect(gain, &QSlider::valueChanged, this, [this](int value) { engine.setMicrophoneGain(value / 100.0f); });
        connect(echo, &QSlider::valueChanged, this, [this](int value) { engine.setMicrophoneEcho(value / 100.0f); });
        connect(reverb, &QSlider::valueChanged, this, [this](int value) { engine.setMicrophoneReverb(value / 100.0f); });
        connect(effect, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int index) { engine.setMicrophoneEffect(index); });
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        dialog.exec();
        engine.setMicrophoneEnabled(false);
    });
    auto *creditsAction = menuBar()->addAction("CRÉDITOS");
    connect(creditsAction, &QAction::triggered, this, [this] {
        auto *dialog = new QDialog(this);
        dialog->setWindowTitle("ARECSON PROJECT — Créditos");
        dialog->setMinimumSize(520, 430);
        auto *creditsLayout = new QVBoxLayout(dialog);
        auto *creditsLogo = new QLabel(dialog);
        QPixmap creditsSource(":/branding/arecson-logo.jpg");
        if (!creditsSource.isNull()) {
            const QPixmap logoCrop = creditsSource.copy(0, 320, creditsSource.width(), 380);
            creditsLogo->setPixmap(logoCrop.scaled(310, 116, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
        creditsLogo->setAlignment(Qt::AlignCenter);
        creditsLayout->addWidget(creditsLogo);
        auto *credits = new QTextBrowser(dialog);
        credits->setOpenExternalLinks(true);
        credits->setHtml(R"(
            <html><body style="background:#10131b;color:#edf0fa;font-family:Segoe UI, sans-serif;padding:18px;">
            <div style="text-align:center;">
              <div style="font-size:13px;letter-spacing:5px;color:#a99bff;font-weight:bold;">ARECSON PROJECT · EDICIÓN PRO</div>
              <div style="font-size:22px;letter-spacing:3px;color:#ff946e;font-weight:bold;margin-top:8px;">VERSIÓN PRO</div>
              <div style="font-size:13px;color:#d7dced;font-weight:bold;">ARECSON DJ STUDIO PRO · EDICIÓN PROFESIONAL</div>
              <div style="font-size:12px;color:#aeb6ca;">Versión de producto: 1.0 · 2027</div>
              <hr style="border:0;border-top:1px solid #414968;margin:24px 0;">
            </div>
            <h3 style="color:#c3b9ff;">Un proyecto creado para disfrutar aprendiendo.</h3>
            <p>Software DJ de dos decks desarrollado bajo el proyecto independiente ARECSON, con especial atención a la integración MIDI y a la Numark Party Mix Live.</p>
            <h3 style="color:#c3b9ff;">Créditos</h3>
            <p><b>Proyecto:</b> ARECSON PROJECT<br>
            <b>Aplicación:</b> ARECSON DJ STUDIO PRO<br>
            <b>Edición:</b> PRO · Edición profesional<br>
            <b>Versión:</b> 1.0 · 2027<br>
            <b>Desarrollo:</b> Proyecto independiente ARECSON<br>
            <b>Identificación:</b> Esta aplicación corresponde a la edición PRO de ARECSON DJ STUDIO.</p>
            <hr style="border:0;border-top:1px solid #414968;margin:22px 0;">
<h3 style="color:#c3b9ff;">Requisitos del ordenador</h3>
<p><b>Sistema operativo:</b> Windows de 64 bits o una distribución Linux de 64 bits compatible con Qt 6.</p>
<p><b>Procesador:</b> CPU x86-64 de doble núcleo como mínimo; se recomienda un procesador de cuatro núcleos o superior para trabajar con varias pistas y análisis de audio.</p>
<p><b>Memoria RAM:</b> 4 GB como referencia mínima; 8 GB o más recomendados.</p>
<p><b>Pantalla:</b> resolución mínima recomendada de 1366 × 768. La ventana principal necesita un área útil aproximada de 1100 × 680 píxeles.</p>
<p><b>Audio:</b> tarjeta o dispositivo de sonido compatible con el sistema operativo. Para preescucha independiente se necesita una interfaz con salidas separadas compatibles.</p>
<p><b>Almacenamiento:</b> espacio libre para instalar la aplicación y espacio adicional para la música, grabaciones y sesiones.</p>
<p><b>Gráficos:</b> no se exige una tarjeta gráfica dedicada; el rendimiento visual dependerá del equipo y de sus controladores.</p>
<p><b>Internet:</b> no es necesario para reproducir música local; sí para consultar y descargar actualizaciones.</p>
<p style="color:#ffbd91;font-size:11px;"><b>Importante:</b> estos requisitos son orientativos para la versión inicial. La compatibilidad y el rendimiento pueden variar según los controladores de audio, el sistema operativo y los dispositivos conectados. La Numark Party Mix Live es opcional.</p>
<p style="color:#aeb6ca;font-size:12px;">© 2026 ARECSON PROJECT. Todos los derechos reservados sobre la identidad y los elementos originales del proyecto.</p>
            <p style="color:#8992aa;font-size:11px;">Numark y Party Mix Live son marcas de sus respectivos propietarios. Este proyecto es independiente y no está afiliado ni respaldado por Numark.</p>
            </body></html>
        )");
        creditsLayout->addWidget(credits);
        auto *close = new QPushButton("CERRAR");
        creditsLayout->addWidget(close);
        connect(close, &QPushButton::clicked, dialog, &QDialog::accept);
        dialog->exec();
        dialog->deleteLater();
    });
    resize(1366, 768);
    setMinimumSize(1024, 600);
    setAcceptDrops(true);
    setStyleSheet(R"(
        QMainWindow, QWidget { background:#0E1015; color:#E7EAF0; font-family:"Inter","DejaVu Sans"; font-size:10px; }
        QMainWindow { background:#0E1015; }
        QGroupBox { background:#161922; border:1px solid #262B38; border-radius:7px; margin-top:10px; padding:7px; font-size:9px; font-weight:600; }
        QGroupBox::title { subcontrol-origin:margin; left:10px; padding:0 6px; color:#AAB2C2; font-size:9px; letter-spacing:1px; }
        QGroupBox#deckA, QGroupBox#deckB { background:#161922; border:1px solid #262B38; }
        QGroupBox#deckA::title, QGroupBox#deckB::title { color:#E7EAF0; }
        QPushButton { background:#202633; border:1px solid #343D4E; border-radius:6px; padding:5px 9px; color:#DDE3ED; font-size:9px; font-weight:700; }
        QPushButton:hover { background:#293345; border-color:#53647D; }
        QPushButton:pressed { background:#121720; border-color:#00D2FF; color:#FFFFFF; }
        QPushButton:checked { background:#142D37; border:1px solid #00D2FF; color:#E9FBFF; }
        QPushButton#play { background:#12313A; border:1px solid #00D2FF; color:#DDFBFF; }
        QPushButton#play:checked { background:#07566A; border:1px solid #52E5FF; color:#FFFFFF; }
        QLabel#track, QLabel#activity { background:#11151D; border:1px solid #262B38; border-radius:6px; padding:8px; color:#DDE3ED; }
        QSlider::groove:horizontal { height:4px; background:#303849; border:0; border-radius:2px; }
        QSlider::handle:horizontal { background:#D7DFEA; width:12px; margin:-5px 0; border:1px solid #FFFFFF; border-radius:3px; }
        QSlider::groove:vertical { width:4px; background:#303849; border:0; border-radius:2px; }
        QSlider::handle:vertical { background:#D7DFEA; height:12px; margin:0 -5px; border:1px solid #FFFFFF; border-radius:3px; }
        QComboBox { background:#161922; border:1px solid #343D4E; padding:5px 8px; border-radius:5px; font-size:9px; color:#E7EAF0; }
        QComboBox:hover { border-color:#00D2FF; }
        QTabWidget::pane { border:1px solid #262B38; border-radius:6px; top:0; background:#11151D; }
        QTabBar::tab { background:#161922; color:#929BAD; border:1px solid #262B38; padding:7px 13px; margin-right:3px; border-top-left-radius:5px; border-top-right-radius:5px; font-size:9px; font-weight:700; }
        QTabBar::tab:selected { background:#202633; color:#F3F6FB; border-bottom:2px solid #00D2FF; }
        QTabBar::tab:hover { color:#FFFFFF; background:#252D3B; }
        QStatusBar { background:#0A0C11; color:#929BAD; border-top:1px solid #262B38; }
        QLineEdit, QListWidget, QTableWidget, QTreeWidget, QTextEdit { background:#11151D; color:#E7EAF0; border:1px solid #262B38; border-radius:5px; selection-background-color:#16495A; }
        QProgressBar { background:#11151D; border:1px solid #262B38; border-radius:3px; text-align:center; color:#E7EAF0; }
    )");

    auto *root = new QWidget;
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(3);
    auto *multiView = new QStackedWidget;
    auto *libraryDock = new QDockWidget("BIBLIOTECA DE CANCIONES", this);
    libraryDock->setObjectName("musicLibraryDock");
    libraryDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    libraryDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    libraryDock->setMinimumWidth(320);
    libraryDock->setMaximumWidth(360);
    multiView->setObjectName("multifunctionPanel");
    multiView->setMinimumHeight(100);
    multiView->setMaximumHeight(120);
    auto *header = new QHBoxLayout;
    auto *brandLogo = new QLabel;
    QPixmap logoSource(":/branding/arecson-logo.jpg");
    if (!logoSource.isNull()) {
        const QPixmap logoCrop = logoSource.copy(0, 320, logoSource.width(), 380);
        brandLogo->setPixmap(logoCrop.scaled(190, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    brandLogo->setToolTip("ARECSON");
    header->addWidget(brandLogo);
    auto *multiButtons = new QButtonGroup(this);
    multiButtons->setExclusive(true);
    const QStringList multiNames = {"DECK A", "DECK B", "MÚSICA", "BPM / COLOR"};
    for (int i = 0; i < multiNames.size(); ++i) {
        auto *button = new QPushButton(multiNames.at(i));
        button->setCheckable(true);
        button->setMinimumHeight(32);
        button->setStyleSheet("QPushButton{background:#1b2130;color:#aeb6ca;border:1px solid #414968;border-radius:5px;padding:6px 12px;font-size:10px;font-weight:900;} QPushButton:checked{background:#493d70;color:#fff;border:1px solid #b8aaff;}");
        multiButtons->addButton(button, i);
        header->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, multiView, libraryDock, i] {
            if (i == 2) {
                libraryDock->show();
                libraryDock->raise();
            } else {
                // Keep the normal deck-information strip compact, but expand
                // the BPM / COLOR workspace when that dedicated view is selected.
                const bool bpmWorkspace = i == 3;
                const bool compactLayout = height() < 850 || width() < 1500;
                multiView->setMinimumHeight(bpmWorkspace ? (compactLayout ? 190 : 250) : (compactLayout ? 76 : 100));
                multiView->setMaximumHeight(bpmWorkspace ? (compactLayout ? 260 : 380) : (compactLayout ? 94 : 120));
                multiView->setCurrentIndex(bpmWorkspace ? 2 : i);
            }
        });
        if (i == 0) button->setChecked(true);
    }
    header->addStretch();
    auto *hardware = new QLabel("DOBLE DECK  /  MIDI");
    hardware->setStyleSheet("color:#8992aa;font-size:11px;font-weight:700;letter-spacing:1px");
    header->addWidget(hardware);

    // Compact session recorder: always visible without taking space from either deck.
    auto *recordPanel = new QWidget(root);
    recordPanel->setObjectName("compactRecordPanel");
    recordPanel->setFixedHeight(34);
    recordPanel->setStyleSheet("#compactRecordPanel{background:#151b28;border:1px solid #343d55;border-radius:6px;}");
    auto *recordLayout = new QHBoxLayout(recordPanel);
    recordLayout->setContentsMargins(8, 2, 6, 2);
    recordLayout->setSpacing(7);
    auto *recordIndicator = new QLabel("●");
    recordIndicator->setStyleSheet("color:#788399;font-size:12px;border:0;background:transparent;");
    auto *recordingTime = new QLabel("00:00");
    recordingTime->setStyleSheet("color:#edf0fa;font-size:11px;font-weight:800;font-family:monospace;border:0;background:transparent;");
    auto *recordingButton = new QPushButton("REC ▾");
    recordingButton->setCursor(Qt::PointingHandCursor);
    recordingButton->setFixedSize(82, 25);
    recordingButton->setToolTip("Elegir formato de grabación: WAV o MP3");
    recordingButton->setStyleSheet("QPushButton{background:#292f43;color:#edf0fa;border:1px solid #59647b;border-radius:4px;font-size:9px;font-weight:900;padding:3px 5px;} QPushButton:hover{background:#39435b;} QPushButton::menu-indicator{image:none;}");
    auto *recordMenu = new QMenu(recordingButton);
    recordMenu->addAction(recordWavAction);
    recordMenu->addAction(recordMp3Action);
    recordMenu->addSeparator();
    auto *stopCompactRecording = recordMenu->addAction("Detener y guardar");
    connect(stopCompactRecording, &QAction::triggered, this, &MainWindow::stopSessionRecording);
    recordingButton->setMenu(recordMenu);
    recordLayout->addWidget(recordIndicator);
    recordLayout->addWidget(recordingTime);
    recordLayout->addWidget(recordingButton);

    // Live recorder feedback: elapsed time and red REC indicator follow the
    // actual audio engine state, not the menu button's visual state.
    // These are value-owned state objects captured by the panel timer.
    // Shared ownership releases them automatically when the panel is destroyed.
    auto recordClock = std::make_shared<QElapsedTimer>();
    auto recordUiWasActive = std::make_shared<bool>(false);
    auto *recordUiTimer = new QTimer(recordPanel);
    recordUiTimer->setInterval(200);
    connect(recordUiTimer, &QTimer::timeout, recordPanel,
            [this, recordClock, recordUiWasActive, recordingTime, recordIndicator] {
        const bool active = engine.isRecording();
        if (active && !*recordUiWasActive) {
            recordClock->start();
            *recordUiWasActive = true;
        } else if (!active && *recordUiWasActive) {
            *recordUiWasActive = false;
            recordingTime->setText("00:00");
        }
        if (active && recordClock->isValid()) {
            const qint64 seconds = recordClock->elapsed() / 1000;
            recordingTime->setText(QString("%1:%2")
                .arg(seconds / 60, 2, 10, QLatin1Char('0'))
                .arg(seconds % 60, 2, 10, QLatin1Char('0')));
        }
        recordIndicator->setStyleSheet(active
            ? "color:#ff4055;font-size:12px;border:0;background:transparent;"
            : "color:#788399;font-size:12px;border:0;background:transparent;");
    });
    recordUiTimer->start();

    header->addWidget(recordPanel);
    layout->addLayout(header);
    // Separate software status rail. It is deliberately OUTSIDE the physical
    // controller shell: the speaker-free Party Mix II reference has no speaker
    // cut-outs and this display must not distort the controller's face geometry.
    // The monitor shows only live deck data; BPM stays explicitly unavailable until
    // the audio engine provides a real analysis result.
    auto *diyExpansionRail = new QFrame;
    diyExpansionRail->setObjectName("diyExpansionRail");
    // This is the upper speaker-bar zone from the reference photos. It now
    // lives INSIDE the single controller shell and acts as the two-deck
    // frequency display; no speaker grilles or speaker graphics are drawn.
    diyExpansionRail->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    diyExpansionRail->setMinimumHeight(48);
    diyExpansionRail->setMaximumHeight(56);
    diyExpansionRail->setAttribute(Qt::WA_TranslucentBackground);
    diyExpansionRail->setAttribute(Qt::WA_NoSystemBackground);
    diyExpansionRail->setAutoFillBackground(false);
    diyExpansionRail->setStyleSheet("background:transparent;border:0;border-radius:0;");
    auto *diyRailLayout = new QHBoxLayout(diyExpansionRail);
    diyRailLayout->setContentsMargins(8, 5, 8, 5);
    diyRailLayout->setSpacing(4);
    QLabel *railTrackA = nullptr, *railTimeA = nullptr, *railBpmA = nullptr;
    QLabel *railTrackB = nullptr, *railTimeB = nullptr, *railBpmB = nullptr;
    auto makeDeckMonitor = [this, diyExpansionRail](const QString &deckName,
            QLabel **trackOut, QLabel **timeOut, QLabel **bpmOut) {
        auto *panel = new QFrame(diyExpansionRail);
        panel->setObjectName(deckName == "DECK A" ? "deckMonitorA" : "deckMonitorB");
        panel->setAttribute(Qt::WA_TranslucentBackground);
        panel->setAttribute(Qt::WA_NoSystemBackground);
        panel->setAutoFillBackground(false);
        panel->setMinimumWidth(180);
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        panel->setStyleSheet("background:transparent;border:0;border-radius:0;");
        auto *v = new QVBoxLayout(panel);
        v->setContentsMargins(10, 5, 10, 5);
        v->setSpacing(3);
        auto *heading = new QLabel(deckName);
        heading->setStyleSheet("color:#a99aff;font-size:10px;font-weight:900;letter-spacing:2px;border:0;");
        auto *track = new QLabel("SIN CANCIÓN CARGADA");
        track->setMinimumWidth(0);
        track->setWordWrap(false);
        track->setTextInteractionFlags(Qt::NoTextInteraction);
        track->setStyleSheet("color:#f2f4fb;font-size:13px;font-weight:900;border:0;");
        auto *time = new QLabel("00:00 / 00:00  ·  EN ESPERA");
        time->setStyleSheet("color:#ffb18f;font-size:10px;font-weight:800;border:0;");
        auto *bpm = new QLabel("BPM  —  ·  SIN ANÁLISIS");
        bpm->setStyleSheet("color:#91d8ff;font-size:10px;font-weight:900;border:0;");
        // The printed face is the artwork; keep metadata in the software
        // status area and reserve this strip for the live spectrum only.
        heading->hide();
        track->hide();
        time->hide();
        bpm->hide();
        const int analyzerDeck = deckName == "DECK A" ? 0 : 1;
        auto *frequencyLines = new FrequencyLinesWidget([this, analyzerDeck](int band) {
            return engine.frequencyLevel(analyzerDeck, band);
        }, panel);
        frequencyLines->setMinimumHeight(60);
        frequencyLines->setMaximumHeight(68);
        frequencyLines->setToolTip("Espectro de frecuencias en directo del audio de este deck.");
        frequencyLines->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        v->addWidget(frequencyLines);
        *trackOut = track;
        *timeOut = time;
        *bpmOut = bpm;
        return panel;
    };
    auto *leftMonitor = makeDeckMonitor("DECK A", &railTrackA, &railTimeA, &railBpmA);
    auto *rightMonitor = makeDeckMonitor("DECK B", &railTrackB, &railTimeB, &railBpmB);
    auto *diyRailLabel = new QLabel("ARECSON");
    diyRailLabel->hide();
    diyRailLabel->setAlignment(Qt::AlignCenter);
    diyRailLabel->setMinimumWidth(112);
    diyRailLabel->setMaximumWidth(150);
    diyRailLabel->setStyleSheet(
        "color:#d5d9e4;font-size:20px;font-weight:1000;letter-spacing:4px;"
        "background:transparent;border:0;padding:4px;");
    diyRailLayout->addWidget(leftMonitor, 1);
    diyRailLayout->addWidget(diyRailLabel, 0, Qt::AlignCenter);
    diyRailLayout->addWidget(rightMonitor, 1);
    // The upper rail is inserted into the same controller shell below.

    // Three-column console: left player, physical-style centre mixer, right player.
    // The arrangement mirrors the Party Mix Live's two-deck / central-mixer layout.
    auto *console = new QHBoxLayout;
    console->setContentsMargins(4, 3, 4, 3);
    console->setSpacing(2);
    auto *deckA = buildDeck("DECK A", &leftDeck, &leftTrack, &leftVolume, &leftSeek, &leftTime);
    auto *deckB = buildDeck("DECK B", &rightDeck, &rightTrack, &rightVolume, &rightSeek, &rightTime);
    // Remove software-card captions: the surrounding shell represents one physical surface.
    deckA->setStyleSheet("QGroupBox#deckA{background:transparent;border:0;margin:0;padding:0;}");
    deckB->setStyleSheet("QGroupBox#deckB{background:transparent;border:0;margin:0;padding:0;}");
    // Symmetric broad decks flank a compact centre strip.
    console->addWidget(deckA, 38);
    auto *mixer = new QGroupBox("MEZCLADOR CENTRAL");
    auto *mixLayout = new QVBoxLayout(mixer);
    mixLayout->setContentsMargins(4, 4, 4, 4);
    mixLayout->setSpacing(3);

    // Physical centre section: browser/load controls above the two channel strips.
    // These are working shortcuts to the same deck loaders, not decorative buttons.
    auto *browseRow = new QHBoxLayout;
    browseRow->setSpacing(3);
    auto *loadDeckAButton = new QPushButton("LOAD A");
    auto *browseControl = new QWidget(mixer);
    browseControl->setAttribute(Qt::WA_TranslucentBackground);
    browseControl->setAttribute(Qt::WA_NoSystemBackground);
    browseControl->setAutoFillBackground(false);
    browseControl->setStyleSheet("background:transparent;border:0;");
    auto *browseControlLayout = new QVBoxLayout(browseControl);
    browseControlLayout->setContentsMargins(0, 0, 0, 0);
    browseControlLayout->setSpacing(2);
    auto *browseCaption = new QLabel("BROWSE");
    browseCaption->setAlignment(Qt::AlignCenter);
    // Show the physical BROWSE legend above the centre encoder.
    browseCaption->setStyleSheet("color:#d7dce8;font-size:9px;font-weight:1000;letter-spacing:1px;background:transparent;border:0;");
    auto *browseDial = new PhotoDial;
    browseDial->setObjectName("physicalBrowseDial");
    browseDial->setRange(0, 0);
    browseDial->setNotchesVisible(false);
    browseDial->setStyleSheet("QDial{background:transparent;border:0;}");
    browseDial->setWrapping(false);
    browseDial->setMinimumSize(0, 0);
    browseDial->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    browseDial->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    browseDial->setToolTip("Girar para seleccionar una canción de la biblioteca");
    browseControlLayout->addWidget(browseCaption);
    browseControlLayout->addWidget(browseDial, 0, Qt::AlignHCenter);
    auto *loadDeckBButton = new QPushButton("LOAD B");
    loadDeckAButton->setObjectName("physicalLoadDeck1");
    loadDeckBButton->setObjectName("physicalLoadDeck2");
    loadDeckAButton->setToolTip("Cargar una pista en el deck izquierdo");
    loadDeckBButton->setToolTip("Cargar una pista en el deck derecho");
    for (auto *button : {loadDeckAButton, loadDeckBButton}) {
        // Visible, tactile-looking LOAD keys on the central decal beside the
        // browse/potentiometer area. These are real controls, not painted labels.
        button->setMinimumSize(54, 28);
        button->setMaximumHeight(30);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(
            "QPushButton{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #35445a,stop:0.48 #202c3d,stop:1 #111a28);"
            "color:#eaf3ff;border:1px solid #71839b;border-radius:5px;padding:3px 8px;"
            "font-size:9px;font-weight:900;letter-spacing:1px;}"
            "QPushButton:hover{background:#40536d;border-color:#8de5d8;color:white;}"
            "QPushButton:pressed{background:#152a35;border:2px solid #62d9c8;color:#8fffee;}");
    }
    browseRow->addStretch(1);
    browseRow->addWidget(browseControl, 0, Qt::AlignHCenter);
    browseRow->addStretch(1);
    mixLayout->addLayout(browseRow);

    // LOAD keys sit directly below the centred BROWSE dial, as on the
    // physical top panel, instead of flanking the dial.
    auto *loadRow = new QHBoxLayout;
    loadRow->setSpacing(3);
    loadRow->addWidget(loadDeckAButton, 1);
    loadRow->addWidget(loadDeckBButton, 1);
    mixLayout->addLayout(loadRow);
    connect(loadDeckAButton, &QPushButton::clicked, this, [this] {
        if (leftWaveform) loadTrackIntoDeck(&leftDeck, leftWaveform);
    });
    connect(loadDeckBButton, &QPushButton::clicked, this, [this] {
        if (rightWaveform) loadTrackIntoDeck(&rightDeck, rightWaveform);
    });

    // Main and headphone gain dials belong in the upper centre mixer area.
    auto *gainRow = new QHBoxLayout;
    gainRow->setSpacing(3);
    auto *mainGainColumn = new QVBoxLayout;
    auto *cueGainColumn = new QVBoxLayout;
    mainGainColumn->setSpacing(2);
    cueGainColumn->setSpacing(2);
    auto *masterLabel = new QLabel("MAIN GAIN");
    masterLabel->setAlignment(Qt::AlignHCenter);
    masterLabel->hide();
    masterLabel->setStyleSheet("color:#ffb18f;font-weight:900;letter-spacing:1px");
    mainGainColumn->addWidget(masterLabel);
    masterVolume = new PhotoDial;
    masterVolume->setObjectName("physicalMasterGain");
    masterVolume->setRange(0,100);
    masterVolume->setValue(85);
    masterVolume->setNotchesVisible(false);
    masterVolume->setStyleSheet("QDial{background:transparent;border:0;}");
    masterVolume->setWrapping(false);
    masterVolume->setMinimumSize(24, 24);
    masterVolume->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    masterVolume->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    masterVolume->setToolTip("Ganancia general de salida · MAIN GAIN");
    mainGainColumn->addWidget(masterVolume, 0, Qt::AlignHCenter);

    auto *cueVolLabel = new QLabel("CUE GAIN");
    cueVolLabel->setAlignment(Qt::AlignHCenter);
    cueVolLabel->hide();
    cueVolLabel->setStyleSheet("color:#aeb6ca;font-size:9px;font-weight:800");
    cueGainColumn->addWidget(cueVolLabel);
    cueVolume = new PhotoDial;
    cueVolume->setObjectName("physicalCueGain");
    cueVolume->setRange(0,100);
    cueVolume->setValue(85);
    cueVolume->setNotchesVisible(false);
    cueVolume->setStyleSheet("QDial{background:transparent;border:0;}");
    cueVolume->setWrapping(false);
    cueVolume->setMinimumSize(24, 24);
    cueVolume->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    cueVolume->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    cueVolume->setToolTip("Ganancia de auriculares · CUE GAIN");
    cueGainColumn->addWidget(cueVolume, 0, Qt::AlignHCenter);

    gainRow->addLayout(mainGainColumn, 1);
    gainRow->addLayout(cueGainColumn, 1);
    mixLayout->addLayout(gainRow);

    auto *channelRow = new QHBoxLayout;
    auto *pflRow = new QHBoxLayout;
    pflRow->setSpacing(3);
    auto buildChannelStrip = [this, channelRow, pflRow](const QString &title, Deck *deck,
                                                const QString &suffix, QSlider **channelVolume,
                                                QProgressBar **meterOut) {
        auto *strip = new QGroupBox;
        strip->setObjectName(suffix == "_A" ? "flatChannelA" : "flatChannelB");
        strip->setTitle(QString());
        strip->setStyleSheet(QString("QGroupBox#%1{background:transparent;border:0;margin:0;padding:0;}")
                             .arg(strip->objectName()));
        auto *stripLayout = new QVBoxLayout(strip);
        stripLayout->setContentsMargins(3, 2, 3, 2);
        stripLayout->setSpacing(3);
        auto *stripCaption = new QLabel(title);
        stripCaption->setAlignment(Qt::AlignHCenter);
        stripCaption->setStyleSheet("color:#aeb6ca;font-size:9px;font-weight:900;letter-spacing:1px;background:transparent;border:0;");
        // Deck names are software metadata, not printed labels on the physical mixer.
        stripCaption->hide();
        stripLayout->addWidget(stripCaption);

        // The headphone/PFL monitor belongs to each physical mixer channel,
        // not to the deck transport bank. Reuse the existing connected button
        // so mouse, MIDI input and monitor state remain synchronized.
        auto *pflButton = midiButtons.value(suffix == "_A" ? "CUE_MONITOR_A" : "CUE_MONITOR_B", nullptr);
        if (pflButton) {
            pflButton->setText("");
            pflButton->setIcon(QIcon());
            pflButton->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:checked,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
            pflButton->setToolTip("Preescucha (PFL) del canal en auriculares");
            pflButton->setMinimumSize(24, 24);
            pflButton->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
            pflButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
            pflButton->setStyleSheet(
                "QPushButton{background:#241522;color:#ff8cbd;border:1px solid #8e3b68;border-radius:15px;font-size:8px;font-weight:900;}"
                "QPushButton:checked{background:#ed4b91;color:#190711;border:2px solid #ffb5d5;border-radius:15px;}");
            // Keep the two PFL keys together in the centre of the mixer,
            // below the channel strips, rather than at the top of each strip.
            pflRow->addWidget(pflButton, 1);
            pflButton->show();
        }

        // Four rotary controls, stacked in the channel strip:
        // LEVEL, HIGH EQ, LOW EQ and FILTER. No MID control is present.
        auto *eqRow = new QVBoxLayout;
        eqRow->setSpacing(2);
        auto makeKnob = [eqRow, suffix, this](const QString &label, const QString &key) {
            auto *cell = new QVBoxLayout;
            cell->setSpacing(1);
            auto *caption = new QLabel(label);
            caption->setAlignment(Qt::AlignHCenter);
            // Keep each physical channel-knob legend visible above its dial.
            caption->setStyleSheet("font-size:10px;font-weight:900;color:#c3b9ff");
            auto *dial = new PhotoDial;
            // Zero is a real endpoint for LEVEL and both EQ bands; 5 is unity/flat.
            dial->setObjectName(QString("physical_%1%2").arg(key, suffix));
            dial->setStyleSheet("QDial{background:transparent;border:0;}");
            dial->setRange(0,10);
            dial->setValue(5);
            dial->setNotchesVisible(false);
            dial->setWrapping(false);
            // Keep each rotary control legible while allowing the physical
            // mixer strip to scale down with the complete controller shell.
            dial->setMinimumSize(24, 24);
            dial->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
            dial->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
            dial->setToolTip(label);
            auto *value = new QLabel("5");
            value->setAlignment(Qt::AlignHCenter);
            value->setStyleSheet("font-size:10px;color:#edf0fa;font-weight:800");
            value->hide(); // Numeric readout is not printed on the physical decal.
            caption->setMinimumHeight(0);
            caption->setMaximumHeight(18);
            caption->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            cell->addWidget(caption, 1);
            cell->addWidget(dial, 3, Qt::AlignHCenter);
            cell->addWidget(value, 0);
            eqRow->addLayout(cell, 1);
            midiDials.insert(key + suffix, dial);
            connect(dial, &QDial::valueChanged, value, [value](int v) {
                value->setText(QString::number(v));
            });
            return dial;
        };

        auto *level = makeKnob("GAIN", "LEVEL");
        // Match the physical panel legends: HIGH EQ and LOW EQ.
        // There is no MID knob on the Party Mix Live surface.
        auto *high = makeKnob("TREBLE", "HIGH");
        auto *low = makeKnob("BASS", "LOW");
        // FILTER is a rotary control on the physical channel strip, not a
        // long vertical fader. Keep it in the same four-knob column.
        auto *filter = makeKnob("FILTER", "FILTER");
        filter->setToolTip("Filtro: centro neutro; extremos paso bajo / paso alto");
        for (int knobIndex = 0; knobIndex < 4; ++knobIndex)
            eqRow->setStretch(knobIndex, 1);
        connect(level, &QDial::valueChanged, this, [this, deck](int v) {
            if (deck == &leftDeck) leftTrim = static_cast<float>(v) / 5.0f;
            else rightTrim = static_cast<float>(v) / 5.0f;
            updateMix();
        });
        auto applyEq = [deck, low, high] {
            const auto gain = [](int v) { return v <= 5 ? (v - 5) * 6 : int((v - 5) * 2.4f); };
            deck->setEq(gain(low->value()), 0, gain(high->value()));
        };
        connect(low, &QDial::valueChanged, this, [applyEq](int) { applyEq(); });
        connect(high, &QDial::valueChanged, this, [applyEq](int) { applyEq(); });
        connect(filter, &QDial::valueChanged, deck, [deck](int v) {
            // Centre (5) is neutral; the two ends sweep low-pass / high-pass.
            deck->setFilter(static_cast<float>(v - 5) / 5.0f);
        });

        // Channel VU meters are useful software diagnostics, but they are not
        // physical controls on the Party Mix Live. Keep the meter data target
        // hidden so audio metering remains available without drawing fake hardware.
        auto *meter = new QProgressBar(strip);
        meter->setOrientation(Qt::Vertical);
        meter->setRange(0,1000);
        meter->setTextVisible(false);
        meter->setFixedWidth(11);
        meter->setMinimumHeight(120);
        meter->setMaximumWidth(16);
        meter->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        meter->hide();

        auto *faderColumn = new QVBoxLayout;
        faderColumn->setSpacing(3);
        auto *faderLabel = new QLabel("CHANNEL");
        faderLabel->hide();
        faderLabel->setAlignment(Qt::AlignHCenter);
        faderLabel->setStyleSheet("font-size:9px;font-weight:800;color:#ffb18f");
        faderColumn->addWidget(faderLabel);
        auto *fader = new QSlider(Qt::Vertical);
        fader->setObjectName(deck == &leftDeck ? "physicalChannelFaderA" : "physicalChannelFaderB");
        fader->setStyleSheet("QSlider{background:transparent;} QSlider::groove:vertical{background:transparent;border:0;width:12px;} QSlider::handle:vertical{background:transparent;border:0;width:20px;height:24px;margin:0 -4px;}");
        fader->setRange(0,100);
        fader->setValue(85);
        fader->setMinimumHeight(120);
        fader->setMinimumWidth(18);
        fader->setMaximumWidth(28);
        fader->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        faderColumn->addWidget(fader, 1, Qt::AlignHCenter | Qt::AlignVCenter);
        *channelVolume = fader;
        connect(fader, &QSlider::valueChanged, this, [this](int) { updateMix(); });

        auto *controlsRow = new QHBoxLayout;
        controlsRow->setSpacing(5);
        // Channel faders face inward toward the mixer centre on both decks.
        if (deck == &leftDeck) {
            controlsRow->addLayout(eqRow, 2);
            controlsRow->addLayout(faderColumn, 1);
        } else {
            controlsRow->addLayout(faderColumn, 1);
            controlsRow->addLayout(eqRow, 2);
        }
        stripLayout->addLayout(controlsRow, 1);
        *meterOut = meter;
        channelRow->addWidget(strip, 1);
    };

    buildChannelStrip("DECK A", &leftDeck, "_A", &leftVolume, &leftMeter);
    buildChannelStrip("DECK B", &rightDeck, "_B", &rightVolume, &rightMeter);
    mixLayout->addLayout(channelRow, 1);
    mixLayout->addLayout(pflRow, 0);

    auto *crossTitle = new QLabel("CROSSFADER");
    crossTitle->setAlignment(Qt::AlignHCenter);
    crossTitle->setStyleSheet("color:#aebbd0;background:transparent;border:0;font-size:9px;font-weight:900;letter-spacing:1.4px;padding-top:2px;");
    mixLayout->addWidget(crossTitle);
    crossfader = new QSlider(Qt::Horizontal);
    crossfader->setObjectName("physicalCrossfader");
    crossfader->setStyleSheet("QSlider{background:transparent;padding:3px 4px;} QSlider::groove:horizontal{height:6px;background:#293448;border:1px solid #46536a;border-radius:3px;} QSlider::sub-page:horizontal{background:#00D2FF;border-radius:3px;} QSlider::handle:horizontal{width:22px;height:20px;margin:-8px 0;background:#e8f4ff;border:2px solid #00D2FF;border-radius:5px;} QSlider::handle:horizontal:hover{background:#ffffff;border-color:#72e8ff;}");
    crossfader->setRange(0,100);
    crossfader->setValue(50);
    crossfader->setMinimumHeight(18);
    crossfader->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    mixLayout->addWidget(crossfader);

    // Keep software-only cue blend controls out of the physical decal.
    // The engine control remains available to the software layer and retains
    // its signal connection, but it must not occupy space on the hardware face.
    cueMix = new QSlider(Qt::Horizontal, mixer);
    cueMix->setRange(0,100);
    cueMix->setValue(0);
    cueMix->setToolTip("Izquierda: solo CUE; derecha: MASTER");
    cueMix->hide();

    // The master meter is diagnostic software feedback, not a physical
    // control or indicator on the Party Mix Live face.
    masterMeter = new QProgressBar(mixer);
    masterMeter->setOrientation(Qt::Vertical);
    masterMeter->setRange(0,1000);
    masterMeter->setTextVisible(false);
    masterMeter->setFixedWidth(11);
    masterMeter->setMinimumHeight(64);
    masterMeter->setMaximumHeight(92);
    masterMeter->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    masterMeter->hide();
    connect(cueMix, &QSlider::valueChanged, this, [this](int value) {
        engine.setCueMix(value / 100.0f);
    });
    connect(cueVolume, &QDial::valueChanged, this, [this](int value) {
        engine.setCueGain(value / 100.0f);
    });
    engine.setCueGain(cueVolume->value() / 100.0f);

    // Keep the mixer narrow and physically central, like the Party Mix Live.
    // The two decks occupy the broad left/right wings; channel strips stay side by side.
    // Let the central mixer scale with the full physical surface instead of
    // forcing a fixed-width software panel.
    mixer->setMinimumWidth(0);
    mixer->setMaximumWidth(QWIDGETSIZE_MAX);
    mixer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    mixer->setTitle(QString());
    mixer->setObjectName("centralMixerSurface");
    mixer->setStyleSheet("QGroupBox#centralMixerSurface{background:transparent;border:0;margin:0;padding:0;}");
    console->addWidget(mixer, 24);
    console->addWidget(deckB, 38);
    // Keep the performance surface uncluttered; MIDI setup lives on its own tab.
    auto *workspace = new QTabWidget;
    workspace->setDocumentMode(true);
    workspace->setTabPosition(QTabWidget::North);
    auto *performancePage = new QWidget;
    controllerShell = new ControllerFaceplate(performancePage);
    controllerShell->setObjectName("arecsonControllerShell");
    controllerShell->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    controllerShell->setMinimumSize(0, 0);
    controllerShell->setMaximumHeight(QWIDGETSIZE_MAX);
    controllerShell->setStyleSheet("background:transparent;border:0;border-radius:12px;");
    auto *shellLayout = new QVBoxLayout(controllerShell);
    shellLayout->setContentsMargins(8, 8, 8, 8);
    shellLayout->setSpacing(0);
    // Match the physical top strip: analyzer windows occupy the former
    // integrated-speaker area, followed immediately by the control surface.
    shellLayout->addWidget(diyExpansionRail, 0);
    shellLayout->addLayout(console, 1);
    // The vector artwork is painted by the shell, so refresh it whenever a
    // transparent control changes value or LED state.
    const auto refreshFaceplate = [this] {
        if (controllerShell) controllerShell->update();
    };
    const auto pulseOverlay = [refreshFaceplate](QWidget *control) {
        if (!control) return;
        control->setProperty("neonActive", true);
        refreshFaceplate();
        QTimer::singleShot(180, control, [control, refreshFaceplate] {
            control->setProperty("neonActive", false);
            refreshFaceplate();
        });
    };
    for (QDial *control : controllerShell->findChildren<QDial*>())
        connect(control, &QDial::valueChanged, this,
                [pulseOverlay, control](int) { pulseOverlay(control); });
    for (QSlider *control : controllerShell->findChildren<QSlider*>())
        connect(control, &QSlider::valueChanged, this,
                [pulseOverlay, control](int) { pulseOverlay(control); });
    for (QPushButton *control : controllerShell->findChildren<QPushButton*>()) {
        connect(control, &QPushButton::toggled, this,
                [pulseOverlay, control](bool) { pulseOverlay(control); });
        connect(control, &QPushButton::clicked, this,
                [pulseOverlay, control](bool) { pulseOverlay(control); });
    }
    connect(&leftDeck, &Deck::playbackChanged, this, [this](bool playing) {
        if (controllerShell) controllerShell->setProperty("jogPlayingA", playing);
    });
    connect(&rightDeck, &Deck::playbackChanged, this, [this](bool playing) {
        if (controllerShell) controllerShell->setProperty("jogPlayingB", playing);
    });
    auto *jogRotationTimer = new QTimer(this);
    connect(jogRotationTimer, &QTimer::timeout, this, [this] {
        if (!controllerShell) return;
        bool spinning = false;
        // The decoder can reach end-of-file without a user pause event. Stop
        // the artwork there too, so a finished track never leaves a spinning logo.
        if (leftDeck.duration() > 0 && leftDeck.position() >= leftDeck.duration() - 35)
            controllerShell->setProperty("jogPlayingA", false);
        if (rightDeck.duration() > 0 && rightDeck.position() >= rightDeck.duration() - 35)
            controllerShell->setProperty("jogPlayingB", false);
        for (const auto &deck : {QString("A"), QString("B")}) {
            const QString playingKey = "jogPlaying" + deck;
            const QString rotationKey = "jogRotation" + deck;
            const QString touchedKey = "jogTouched" + deck;
            if (!controllerShell->property(playingKey.toLatin1().constData()).toBool() ||
                controllerShell->property(touchedKey.toLatin1().constData()).toBool()) continue;
            const qreal angle = std::fmod(
                controllerShell->property(rotationKey.toLatin1().constData()).toDouble() + 6.6, 360.0);
            controllerShell->setProperty(rotationKey.toLatin1().constData(), angle);
            spinning = true;
        }
        if (spinning) controllerShell->update();
    });
    jogRotationTimer->start(33);
    auto *pageLayout = new QVBoxLayout(performancePage);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(6);
    // Fill the performance workspace with a readable desktop controller surface.
    auto *shellHost = new QWidget(performancePage);
    shellHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *shellHostLayout = new QHBoxLayout(shellHost);
    shellHostLayout->setContentsMargins(0, 0, 0, 0);
    shellHostLayout->setSpacing(0);
    shellHostLayout->addWidget(controllerShell, 1);
    auto *partyModeRow = new QHBoxLayout;
    partyModeRow->setContentsMargins(10, 4, 10, 2);
    auto *partyModeHint = new QLabel("¿Solo escuchar? Convierte la pantalla en una pista de luces sincronizadas.");
    partyModeHint->setStyleSheet("color:#8997ad;font-size:10px;");
    partyModeRow->addWidget(partyModeHint, 1);
    auto *partyModeButton = new QPushButton("✦  PARTY MODE");
    partyModeButton->setCursor(Qt::PointingHandCursor);
    partyModeButton->setMinimumHeight(36);
    partyModeButton->setStyleSheet(
        "QPushButton{background:#24133c;color:#f5eaff;border:1px solid #a56cff;"
        "border-bottom:3px solid #e24acb;border-radius:8px;padding:7px 22px;"
        "font-size:11px;font-weight:900;letter-spacing:1px;}"
        "QPushButton:hover{background:#482064;border-color:#e2a4ff;}"
        "QPushButton:pressed{background:#160c28;}");
    partyModeRow->addWidget(partyModeButton, 0);
    pageLayout->addLayout(partyModeRow, 0);
    connect(partyModeButton, &QPushButton::clicked, this, [this] {
        auto *partyWindow = new QDialog(this);
        partyWindow->setAttribute(Qt::WA_DeleteOnClose);
        partyWindow->setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        partyWindow->setStyleSheet("QDialog{background:#02030a;}");
        auto *partyLayout = new QVBoxLayout(partyWindow);
        partyLayout->setContentsMargins(0, 0, 0, 0);
        partyLayout->setSpacing(0);
        auto *topBar = new QHBoxLayout;
        topBar->setContentsMargins(18, 12, 18, 8);
        auto *partyTitle = new QLabel("ARECSON  ·  PARTY MODE");
        partyTitle->setStyleSheet("color:#e8d8ff;font-size:11px;font-weight:900;letter-spacing:3px;");
        topBar->addWidget(partyTitle);
        topBar->addStretch(1);
        auto *visualizer = new PartyModeVisualizer(&engine, partyWindow);
        auto *modeGroup = new QButtonGroup(partyWindow);
        modeGroup->setExclusive(true);
        const std::array<QString, 3> modeNames{{"CLUB", "AMBIENT", "STROBE"}};
        for (int mode = 0; mode < 3; ++mode) {
            auto *modeButton = new QPushButton(modeNames[static_cast<std::size_t>(mode)]);
            modeButton->setCheckable(true);
            modeButton->setChecked(mode == 0);
            modeButton->setCursor(Qt::PointingHandCursor);
            modeButton->setStyleSheet(
                "QPushButton{background:#111522;color:#aab5ca;border:1px solid #3c4560;"
                "border-radius:6px;padding:7px 12px;font-size:9px;font-weight:900;}"
                "QPushButton:checked{background:#49275e;color:#fff;border-color:#cf7dff;}"
                "QPushButton:hover{border-color:#cf7dff;}");
            modeGroup->addButton(modeButton, mode);
            topBar->addWidget(modeButton);
        }
        QObject::connect(modeGroup, &QButtonGroup::idClicked, visualizer,
                         [visualizer](int mode) { visualizer->setMode(mode); });
        auto *exitParty = new QPushButton("SALIR  ✕");
        exitParty->setCursor(Qt::PointingHandCursor);
        exitParty->setStyleSheet("QPushButton{background:#21162e;color:#f3eaff;border:1px solid #77529b;border-radius:7px;padding:8px 18px;font-weight:800;} QPushButton:hover{background:#59366f;}");
        topBar->addWidget(exitParty);
        partyLayout->addLayout(topBar);
        partyLayout->addWidget(visualizer, 1);
        connect(exitParty, &QPushButton::clicked, partyWindow, &QDialog::accept);
        partyWindow->showFullScreen();
    });
    // Physical connection side panels. Device presence is read from the
    // operating system/MIDI backend; the RGB switch below is a visual preview
    // only and never claims to drive an external LED strip.
    auto makePortPanel = [](const QString &heading) {
        auto *panel = new QFrame;
        panel->setObjectName("portPanel");
        panel->setFixedWidth(142);
        panel->setStyleSheet(
            "QFrame#portPanel{background:#0b111c;border:1px solid #334258;border-radius:12px;}"
            "QLabel{border:0;background:transparent;}");
        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(10, 14, 10, 12);
        layout->setSpacing(10);
        auto *title = new QLabel(heading);
        title->setStyleSheet("color:#b8c8dc;font-size:10px;font-weight:900;letter-spacing:1px;");
        title->setAlignment(Qt::AlignCenter);
        layout->addWidget(title);
        return std::pair<QFrame*, QVBoxLayout*>(panel, layout);
    };
    auto [leftPortsPanel, leftPortsLayout] = makePortPanel("CONEXIONES");
    auto makePortStatus = [](QVBoxLayout *layout, const QString &name, const QString &detail) {
        auto *entry = new QWidget;
        auto *v = new QVBoxLayout(entry);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(2);
        auto *label = new QLabel(name);
        label->setStyleSheet("color:#e0e8f4;font-size:9px;font-weight:800;");
        auto *state = new QLabel(detail);
        state->setObjectName("portState");
        state->setStyleSheet("color:#8290a4;font-size:8px;");
        state->setWordWrap(true);
        v->addWidget(label);
        v->addWidget(state);
        layout->addWidget(entry);
        return state;
    };
    auto *phonesState = makePortStatus(leftPortsLayout, "PHONES", "Comprobando…");
    auto *usbState = makePortStatus(leftPortsLayout, "USB", "Comprobando…");
    auto *midiState = makePortStatus(leftPortsLayout, "MIDI", "Comprobando…");
    auto *audioInState = makePortStatus(leftPortsLayout, "AUDIO IN", "Comprobando…");
    auto *audioOutState = makePortStatus(leftPortsLayout, "AUDIO OUT", "Comprobando…");
    leftPortsLayout->addStretch(1);

    auto [rightPortsPanel, rightPortsLayout] = makePortPanel("ARECSON FX STUDIO");
    auto *fxPanelHint = new QLabel("RACK DE EFECTOS");
    fxPanelHint->setAlignment(Qt::AlignCenter);
    fxPanelHint->setStyleSheet("color:#bda7ed;font-size:9px;font-weight:900;border:0;");
    rightPortsLayout->addWidget(fxPanelHint);
    auto makeFxLaunchButton = [rightPortsPanel, rightPortsLayout](const QString &caption,
                                                                  const QString &objectName) {
        auto *button = new QPushButton(caption, rightPortsPanel);
        button->setObjectName(objectName);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(34);
        button->setStyleSheet(
            "QPushButton{background:#211b32;color:#e3d7ff;border:1px solid #8068b5;"
            "border-radius:6px;font-size:10px;font-weight:900;}"
            "QPushButton:hover{background:#49346c;border-color:#c5a5ff;}"
            "QPushButton:pressed{background:#8c62d5;color:white;}");
        rightPortsLayout->addWidget(button);
        return button;
    };
    auto *fxDeckAButton = makeFxLaunchButton("FX  ·  DECK A", "rightFxDeckA");
    auto *fxDeckBButton = makeFxLaunchButton("FX  ·  DECK B", "rightFxDeckB");
    auto *fxPanelDivider = new QFrame(rightPortsPanel);
    fxPanelDivider->setFrameShape(QFrame::HLine);
    fxPanelDivider->setStyleSheet("color:#334258;background:#334258;max-height:1px;");
    rightPortsLayout->addWidget(fxPanelDivider);
    auto *rgbHeading = new QLabel("ARECSON RGB");
    rgbHeading->setAlignment(Qt::AlignCenter);
    rgbHeading->setStyleSheet("color:#b8c8dc;font-size:9px;font-weight:900;letter-spacing:1px;");
    rightPortsLayout->addWidget(rgbHeading);
    auto *rgbPreview = new QLabel("●  RGB PREVIEW");
    rgbPreview->setAlignment(Qt::AlignCenter);
    rgbPreview->setStyleSheet("color:#8e9bb0;font-size:9px;font-weight:900;border:0;");
    rightPortsLayout->addWidget(rgbPreview);
    auto *rgbToggle = new QPushButton("RGB  OFF");
    rgbToggle->setObjectName("arecsonRgbToggle");
    rgbToggle->setCheckable(true);
    rgbToggle->setCursor(Qt::PointingHandCursor);
    rgbToggle->setMinimumHeight(36);
    rgbToggle->setStyleSheet("QPushButton{background:#151c29;color:#aab7ca;border:1px solid #46546b;border-radius:7px;font-size:9px;font-weight:900;} QPushButton:checked{background:#3a1c50;color:#fff;border:1px solid #e16cff;}");
    rightPortsLayout->addWidget(rgbToggle);
    auto *rgbColorBar = new QFrame;
    rgbColorBar->setFixedHeight(7);
    rgbColorBar->setStyleSheet("background:#222a38;border:0;border-radius:3px;");
    rightPortsLayout->addWidget(rgbColorBar);
    auto *rgbNote = new QLabel("Vista previa en pantalla. El RGB físico requiere controlador compatible.");
    rgbNote->setWordWrap(true);
    rgbNote->setStyleSheet("color:#77859a;font-size:8px;border:0;");
    rightPortsLayout->addWidget(rgbNote);
    rightPortsLayout->addStretch(1);
    // Launch the existing per-deck FX rack so PAD MODE and this side panel
    // always operate on the same live effect state.
    connect(fxDeckAButton, &QPushButton::clicked, this, [this] {
        if (auto *button = findChild<QPushButton*>("fxStudioA")) button->click();
    });
    connect(fxDeckBButton, &QPushButton::clicked, this, [this] {
        if (auto *button = findChild<QPushButton*>("fxStudioB")) button->click();
    });
    auto *rgbTimer = new QTimer(this);
    auto rgbHue = std::make_shared<int>(0);
    connect(rgbToggle, &QPushButton::toggled, this, [rgbToggle, rgbPreview, rgbColorBar, rgbTimer](bool on) {
        rgbToggle->setText(on ? "RGB  ON" : "RGB  OFF");
        rgbPreview->setText(on ? "●  RGB ACTIVO" : "●  RGB APAGADO");
        if (on) rgbTimer->start(45);
        else {
            rgbTimer->stop();
            rgbColorBar->setStyleSheet("background:#222a38;border:0;border-radius:3px;");
            rgbPreview->setStyleSheet("color:#8e9bb0;font-size:9px;font-weight:900;border:0;");
        }
    });
    connect(rgbTimer, &QTimer::timeout, this, [rgbColorBar, rgbPreview, rgbHue] {
        *rgbHue = (*rgbHue + 2) % 360;
        const QColor c = QColor::fromHsv(*rgbHue, 230, 255);
        rgbColorBar->setStyleSheet(QString("background:%1;border:0;border-radius:3px;").arg(c.name()));
        rgbPreview->setStyleSheet(QString("color:%1;font-size:9px;font-weight:900;border:0;").arg(c.name()));
    });

    // RGB ON also becomes a full-screen, three-column audio-reactive light
    // scene. It reads the real post-mix master spectrum through the same
    // visualizer as PARTY MODE; it is not a free-running colour animation.
    auto rgbLightWindow = std::make_shared<QPointer<QDialog>>();
    connect(rgbToggle, &QPushButton::toggled, this,
            [this, rgbToggle, rgbLightWindow](bool on) {
        if (!on) {
            if (*rgbLightWindow) (*rgbLightWindow)->close();
            return;
        }
        if (*rgbLightWindow) {
            (*rgbLightWindow)->raise();
            (*rgbLightWindow)->activateWindow();
            return;
        }

        auto *window = new QDialog(this);
        *rgbLightWindow = window;
        window->setAttribute(Qt::WA_DeleteOnClose);
        window->setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        window->setStyleSheet("QDialog{background:#02030a;}");
        auto *layout = new QVBoxLayout(window);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);

        auto *header = new QHBoxLayout;
        header->setContentsMargins(18, 10, 18, 8);
        auto *caption = new QLabel("ARECSON RGB  ·  3 LUCES AUDIOREACTIVAS");
        caption->setStyleSheet("color:#d8dff2;font-size:10px;font-weight:900;letter-spacing:2px;background:transparent;");
        header->addWidget(caption);
        header->addStretch(1);
        auto *off = new QPushButton("APAGAR RGB  ✕");
        off->setCursor(Qt::PointingHandCursor);
        off->setStyleSheet("QPushButton{background:#21162e;color:#f3eaff;border:1px solid #77529b;border-radius:7px;padding:8px 16px;font-weight:800;} QPushButton:hover{background:#59366f;}");
        header->addWidget(off);
        layout->addLayout(header);

        auto *lights = new PartyModeVisualizer(&engine, window);
        lights->setMode(0);
        layout->addWidget(lights, 1);
        connect(off, &QPushButton::clicked, rgbToggle, [rgbToggle] {
            rgbToggle->setChecked(false);
        });
        connect(window, &QDialog::finished, this, [rgbToggle](int) {
            if (rgbToggle->isChecked()) rgbToggle->setChecked(false);
        });
        window->showFullScreen();
    });

    auto *controllerStage = new QHBoxLayout;
    controllerStage->setContentsMargins(8, 2, 8, 2);
    controllerStage->setSpacing(10);
    // Keep the controller at its natural aspect ratio. Connection and RGB
    // panels live in the right-side tools tabs, not beside the controller.
    controllerStage->addWidget(shellHost, 1);
    pageLayout->addLayout(controllerStage, 1);

    auto *portDetectionTimer = new QTimer(this);
    connect(portDetectionTimer, &QTimer::timeout, this,
            [this, phonesState, usbState, midiState, audioInState, audioOutState] {
        const QStringList midiInputs = midi.availableInputs();
        const QStringList midiOutputs = midi.availableOutputs();
        const auto audioInputs = QMediaDevices::audioInputs();
        const auto audioOutputsNow = QMediaDevices::audioOutputs();
        auto setState = [](QLabel *label, bool connected, const QString &text) {
            label->setText(QString("%1  %2").arg(connected ? "●" : "○", text));
            label->setStyleSheet(QString("color:%1;font-size:8px;")
                .arg(connected ? "#61e0b0" : "#8995a8"));
        };
        QStringList controllerNames = midiInputs;
        for (const QString &name : midiOutputs)
            if (!controllerNames.contains(name)) controllerNames.push_back(name);
        const bool usbMidiConnected = !controllerNames.isEmpty();
        setState(usbState, usbMidiConnected,
                 usbMidiConnected ? "USB MIDI detectada: " + controllerNames.join(" / ")
                                  : "Sin dispositivo USB MIDI");
        const bool midiConnected = !midiInputs.isEmpty();
        setState(midiState, midiConnected,
                 midiConnected ? "Controladora MIDI detectada: " + midiInputs.join(" / ")
                               : "Sin entrada de controladora MIDI");
        const bool phonesConnected = std::any_of(audioOutputsNow.begin(), audioOutputsNow.end(),
            [](const QAudioDevice &device) {
                const QString n = device.description().toLower();
                return n.contains("headphone") || n.contains("headset") ||
                       n.contains("auricular") || n.contains("phones");
            });
        setState(phonesState, phonesConnected,
                 phonesConnected ? "Salida de auriculares detectada" : "Jack no identificable por el sistema");
        setState(audioInState, !audioInputs.isEmpty(),
                 audioInputs.isEmpty() ? "Sin entrada de audio" : QString("%1 entrada(s)").arg(audioInputs.size()));
        QStringList outputNames;
        for (const QAudioDevice &device : audioOutputsNow)
            outputNames.push_back(device.description());
        setState(audioOutState, !outputNames.isEmpty(),
                 outputNames.isEmpty() ? "Sin salida de audio" : outputNames.join(" · "));
    });
    portDetectionTimer->start(1800);

    workspace->addTab(performancePage, "  MEZCLA  ");
    auto *midiBox = new QGroupBox("PARTY MIX LIVE — ASIGNACIÓN MIDI / MONITOR DE EVENTOS");
    auto *midiLayout = new QVBoxLayout(midiBox);
    auto *audioRow = new QHBoxLayout;
    audioOutputs = new QComboBox;
    audioRow->addWidget(new QLabel("Salida de audio:"));
    audioRow->addWidget(audioOutputs, 1);
    midiLayout->addLayout(audioRow);
    connect(audioOutputs, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0) return;
        const bool ok = engine.start(index - 1);
        statusBar()->showMessage(ok
            ? (engine.hasIndependentCueOutput() ? "Audio preparado — preescucha CUE independiente disponible (4 canales)." : "Audio preparado — salida estéreo; este dispositivo no ofrece CUE independiente.")
            : "No se pudo abrir la salida de audio seleccionada. Prueba otro dispositivo.");
    });
    auto *deviceRow = new QHBoxLayout;
    midiDevices = new QComboBox;
    deviceRow->addWidget(new QLabel("Entrada MIDI:"));
    deviceRow->addWidget(midiDevices, 1);
    auto *refresh = new QPushButton("Actualizar");
    deviceRow->addWidget(refresh);
    midiLayout->addLayout(deviceRow);
    auto *outputRow = new QHBoxLayout;
    midiOutputDevices = new QComboBox;
    outputRow->addWidget(new QLabel("Salida MIDI / LED:"));
    outputRow->addWidget(midiOutputDevices, 1);
    midiLayout->addLayout(outputRow);
    connect(midiOutputDevices, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0) return;
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.setValue("midi/selectedOutputName", midiOutputDevices->itemText(index));
        const bool ok = midi.openOutput(index);
        midiActivity->setText(ok
            ? "Salida MIDI abierta: " + midiOutputDevices->currentText() + ". LED físicos pendientes de confirmar el protocolo."
            : "No se pudo abrir la salida MIDI: " + midi.lastError());
    });
    midiActivity = new QLabel("Conecta la Numark por USB y selecciona sus entradas y salidas MIDI.");
    midiActivity->setObjectName("activity");
    midiLayout->addWidget(midiActivity);

    auto *monitorTitle = new QLabel("MONITOR MIDI EN TIEMPO REAL");
    monitorTitle->setStyleSheet("color:#dbe8ff;font-size:10px;font-weight:900;letter-spacing:1px;");
    midiLayout->addWidget(monitorTitle);
    midiMonitor = new QPlainTextEdit;
    midiMonitor->setObjectName("midiMonitor");
    midiMonitor->setReadOnly(true);
    // Keep the complete capture for this session; the export button copies every received event.
    midiMonitor->setMaximumBlockCount(0);
    midiMonitor->setPlaceholderText("Los mensajes MIDI de la controladora aparecerán aquí: canal, tipo, nota/CC y valor…");
    midiMonitor->setMinimumHeight(150);
    midiMonitor->setStyleSheet("QPlainTextEdit#midiMonitor{background:#090d14;color:#8ee7ff;border:1px solid #344158;border-radius:6px;padding:7px;font-family:monospace;font-size:10px;}");
    midiLayout->addWidget(midiMonitor, 1);
    auto *monitorActions = new QHBoxLayout;
    auto *copyMidiMonitor = new QPushButton("COPIAR LOG MIDI");
    copyMidiMonitor->setToolTip("Copia todos los mensajes MIDI recibidos desde la última limpieza del monitor.");
    auto *clearMidiMonitor = new QPushButton("LIMPIAR MONITOR");
    monitorActions->addWidget(copyMidiMonitor);
    monitorActions->addWidget(clearMidiMonitor);
    monitorActions->addStretch(1);
    midiLayout->addLayout(monitorActions);
    connect(copyMidiMonitor, &QPushButton::clicked, this, [this] {
        if (!midiMonitor) return;
        const QString log = midiMonitor->toPlainText();
        if (log.isEmpty()) {
            statusBar()->showMessage("El monitor MIDI está vacío; conecta la Numark y mueve sus controles.", 3500);
            return;
        }
        QApplication::clipboard()->setText(log);
        statusBar()->showMessage(QString("Log MIDI copiado: %1 líneas.").arg(log.count('\n') + 1), 4000);
    });
    connect(clearMidiMonitor, &QPushButton::clicked, midiMonitor, &QPlainTextEdit::clear);

    auto *learnRow = new QGridLayout;
    const QList<QPair<QString, QString>> learnItems = {
        {"PLAY_A", "Aprender PLAY A"}, {"CUE_A", "Aprender CUE A"}, {"CUE_MONITOR_A", "Aprender PFL A"}, {"SYNC_A", "Aprender SYNC A"},
        {"PLAY_B", "Aprender PLAY B"}, {"CUE_B", "Aprender CUE B"}, {"CUE_MONITOR_B", "Aprender PFL B"}, {"SYNC_B", "Aprender SYNC B"},
        {"CROSSFADER", "Aprender CROSSFADER"},
        {"VOLUME_A", "Aprender VOLUMEN A"}, {"VOLUME_B", "Aprender VOLUMEN B"},
        {"PITCH_A", "Aprender PITCH A"}, {"PITCH_B", "Aprender PITCH B"},
        {"JOG_A", "Aprender JOG A"}, {"JOG_B", "Aprender JOG B"},
        {"JOG_TOUCH_A", "Aprender TOQUE JOG A"}, {"JOG_TOUCH_B", "Aprender TOQUE JOG B"},
        {"HOTCUE_A1", "Aprender PAD A 1"}, {"HOTCUE_A2", "Aprender PAD A 2"},
        {"HOTCUE_A3", "Aprender PAD A 3"}, {"HOTCUE_A4", "Aprender PAD A 4"},
        {"HOTCUE_B1", "Aprender PAD B 1"}, {"HOTCUE_B2", "Aprender PAD B 2"},
        {"HOTCUE_B3", "Aprender PAD B 3"}, {"HOTCUE_B4", "Aprender PAD B 4"},
        {"PAD_MODE_A", "Aprender PAD MODE A"}, {"PAD_MODE_B", "Aprender PAD MODE B"},
        {"LEVEL_A", "Aprender NIVEL A"}, {"LEVEL_B", "Aprender NIVEL B"},
        {"LOW_A", "Aprender GRAVES A"}, {"HIGH_A", "Aprender AGUDOS A"}, {"FILTER_A", "Aprender FILTRO A"},
        {"LOW_B", "Aprender GRAVES B"}, {"HIGH_B", "Aprender AGUDOS B"}, {"FILTER_B", "Aprender FILTRO B"},
        {"MASTER", "Aprender MASTER"},
        {"CUE_MIX", "Aprender MEZCLA CUE"}, {"CUE_VOLUME", "Aprender VOLUMEN CUE"}
    };
    for (int i = 0; i < learnItems.size(); ++i) {
        const auto item = learnItems.at(i);
        auto *learn = new QPushButton(item.second);
        learnRow->addWidget(learn, i / 4, i % 4);
        connect(learn, &QPushButton::clicked, this, [this, item] {
            beginMidiLearn(item.first, item.second);
        });
    }
    midiLayout->addLayout(learnRow);
    auto *midiPage = new QWidget;
    auto *midiPageLayout = new QVBoxLayout(midiPage);
    midiPageLayout->addWidget(midiBox);
    midiPageLayout->addStretch(1);
    workspace->addTab(midiPage, "  AJUSTES MIDI Y AUDIO  ");
    // Multifunction display sits above the controller surface; the speaker-grille footprint is reserved separately for DIY modules.
    auto makeInfoPage = [this](const QString &heading, QLabel **trackOut, QLabel **timeOut) {
        auto *page = new QWidget;
        auto *pageLayout = new QVBoxLayout(page);
        pageLayout->setContentsMargins(14, 8, 14, 8);
        auto *title = new QLabel(heading);
        title->setStyleSheet("color:#c3b9ff;font-size:11px;font-weight:900;letter-spacing:1px;");
        auto *track = new QLabel("SIN CANCIÓN CARGADA");
        track->setStyleSheet("background:#0b0e16;border:1px solid #343b52;border-radius:6px;padding:9px;color:#edf0fa;font-size:13px;font-weight:800;");
        auto *time = new QLabel("00:00 / 00:00  ·  EN ESPERA");
        time->setStyleSheet("color:#ffb18f;font-size:11px;font-weight:800;");
        pageLayout->addWidget(title);
        pageLayout->addWidget(track);
        pageLayout->addWidget(time);
        pageLayout->addStretch(1);
        *trackOut = track;
        *timeOut = time;
        return page;
    };
    QLabel *multiTrackA = nullptr, *multiTimeA = nullptr;
    QLabel *multiTrackB = nullptr, *multiTimeB = nullptr;
    multiView->addWidget(makeInfoPage("INFORMACIÓN DE REPRODUCCIÓN · DECK A", &multiTrackA, &multiTimeA));
    multiView->addWidget(makeInfoPage("INFORMACIÓN DE REPRODUCCIÓN · DECK B", &multiTrackB, &multiTimeB));

    auto *acidPage = new QWidget;
    auto *acidLayout = new QVBoxLayout(acidPage);
    acidLayout->setContentsMargins(8,6,8,5); acidLayout->setSpacing(4);
    auto *acidTitle = new QLabel("ACID SEQUENCER · 303");
    acidTitle->setStyleSheet("color:#ffc06b;font-size:11px;font-weight:1000;letter-spacing:1px;");
    auto *acidTempoLabel = new QLabel("SYNC · DECK A · 120.0 BPM");
    acidTempoLabel->setStyleSheet("color:#a7bacf;background:#101a28;border:1px solid #34445a;border-radius:4px;padding:4px;font-size:9px;font-weight:900;");
    acidLayout->addWidget(acidTitle); acidLayout->addWidget(acidTempoLabel);
    auto *acidPattern = new AcidPatternWidget(acidPage);
    acidPattern->setToolTip("16 pasos · clic para crear · arrastra para mover tono/tiempo · arrastra el borde derecho para alargar y activar Slide.");
    acidLayout->addWidget(acidPattern);
    acidPattern->setChangeCallback([this](int i,const AcidPatternWidget::Step &v){engine.setAcidStep(i,v.enabled,v.note,v.length);});
    const std::array<AcidPatternWidget::Step,16> initialAcid{{
        {48,1,true},{48,1,false},{48,1,false},{48,1,true},{48,1,false},{55,2,true},{48,1,false},{53,1,true},
        {48,1,false},{48,1,false},{50,1,true},{48,1,false},{55,2,true},{48,1,false},{48,1,false},{43,1,true}
    }};
    for(int i=0;i<16;++i) engine.setAcidStep(i,initialAcid[static_cast<std::size_t>(i)].enabled,initialAcid[static_cast<std::size_t>(i)].note,initialAcid[static_cast<std::size_t>(i)].length);
    auto *acidTransport=new QHBoxLayout;
    auto *acidPlay=new QPushButton("▶ PLAY ACID"); acidPlay->setCheckable(true);
    acidPlay->setStyleSheet("QPushButton{background:#5b351d;color:#ffe0b0;border:1px solid #d88a3d;border-radius:5px;padding:6px;font-size:9px;font-weight:900;} QPushButton:checked{background:#9b4e21;color:white;}");
    acidTransport->addWidget(acidPlay,1);
    auto *acidWaveform=new QComboBox(acidPage);acidWaveform->addItems({"SAWTOOTH","SQUARE"});acidTransport->addWidget(acidWaveform,1);
    acidLayout->addLayout(acidTransport);
    connect(acidPlay,&QPushButton::toggled,this,[this,acidPlay](bool on){engine.setAcidRunning(on);acidPlay->setText(on?"■ STOP ACID":"▶ PLAY ACID");});
    connect(acidWaveform,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){engine.setAcidWaveform(i);});
    auto makeAcidSlider=[acidPage,acidLayout](const QString &name,int initial){
        auto *row=new QWidget(acidPage);auto *h=new QHBoxLayout(row);h->setContentsMargins(0,0,0,0);h->setSpacing(5);
        auto *label=new QLabel(name,row);label->setFixedWidth(82);label->setStyleSheet("color:#b8c5d8;font-size:8px;font-weight:900;");
        auto *slider=new QSlider(Qt::Horizontal,row);slider->setRange(0,100);slider->setValue(initial);slider->setMinimumHeight(15);
        h->addWidget(label);h->addWidget(slider,1);acidLayout->addWidget(row);return slider;
    };
    auto *acidCutoff=makeAcidSlider("CUTOFF",58),*acidResonance=makeAcidSlider("RESONANCE",68),
         *acidEnv=makeAcidSlider("ENV MOD",62),*acidDecay=makeAcidSlider("DECAY",38),
         *acidDrive=makeAcidSlider("DRIVE",48),*acidVolume=makeAcidSlider("MASTER LEVEL",55);
    auto applyAcidParams=[this,acidCutoff,acidResonance,acidEnv,acidDecay,acidDrive,acidVolume]{
        engine.setAcidParameters(acidCutoff->value()/100.0f,acidResonance->value()/100.0f,acidEnv->value()/100.0f,
            std::max(0.03f,acidDecay->value()/100.0f),acidDrive->value()/100.0f,acidVolume->value()/100.0f);
    };
    for(auto *slider:{acidCutoff,acidResonance,acidEnv,acidDecay,acidDrive,acidVolume})
        connect(slider,&QSlider::valueChanged,this,[applyAcidParams](int){applyAcidParams();});
    applyAcidParams();engine.setAcidWaveform(0);engine.setAcidTempo(120.0f);
    auto *acidRollRow=new QHBoxLayout;auto *rollSubdivisionLabel=new QLabel("ROLL / STUTTER:");
    rollSubdivisionLabel->setStyleSheet("color:#cbd5e4;font-size:8px;font-weight:800;");
    auto *rollSubdivision=new QComboBox(acidPage);rollSubdivision->addItems({"1/8","1/4","1/2","1 BEAT"});rollSubdivision->setCurrentIndex(1);
    acidRollRow->addWidget(rollSubdivisionLabel);acidRollRow->addWidget(rollSubdivision,1);acidLayout->addLayout(acidRollRow);
    connect(rollSubdivision,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){engine.setRollSubdivision(i);});
    engine.setRollSubdivision(1);
    auto *acidSyncTimer=new QTimer(acidPage);acidSyncTimer->setInterval(100);
    connect(acidSyncTimer,&QTimer::timeout,acidPage,[this,acidTempoLabel]{
        const int deck=engine.activeDeckIndex();const float bpm=engine.activeDeckBpm();
        acidTempoLabel->setText(QString("SYNC · DECK %1 · %2 BPM").arg(deck==0?"A":"B").arg(bpm,0,'f',1));
    });acidSyncTimer->start();

    // Local music library: scanning, analysis and Internet Archive work never run on the audio callback.
    auto *libraryPanel = new QWidget;
    auto *libraryLayout = new QVBoxLayout(libraryPanel);
    libraryLayout->setContentsMargins(6, 6, 6, 6);
    libraryLayout->setSpacing(5);
    auto *librarySearch = new QLineEdit(libraryPanel);
    librarySearch->setObjectName("musicLibrarySearch");
    librarySearch->setPlaceholderText("FILTRAR BIBLIOTECA...");
    librarySearch->setClearButtonEnabled(true);
    librarySearch->setStyleSheet("QLineEdit{background:#0b0e16;color:#edf0fa;border:1px solid #414968;border-radius:5px;padding:6px;font-size:10px;}");
    libraryLayout->addWidget(librarySearch);

    auto *archiveSearch = new QLineEdit(libraryPanel);
    archiveSearch->setObjectName("archiveMusicSearch");
    archiveSearch->setPlaceholderText("BUSCAR Y DESCARGAR · INTERNET ARCHIVE");
    archiveSearch->setClearButtonEnabled(true);
    archiveSearch->setStyleSheet("QLineEdit{background:#101b2a;color:#edf0fa;border:1px solid #54718c;border-radius:5px;padding:6px;font-size:9px;}");
    libraryLayout->addWidget(archiveSearch);
    auto *archiveSearchRow = new QHBoxLayout;
    auto *archiveSearchButton = new QPushButton("BUSCAR");
    auto *archiveResults = new QComboBox(libraryPanel);
    archiveResults->setMinimumWidth(0);
    archiveResults->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    auto *archiveDownloadButton = new QPushButton("DESCARGAR");
    archiveSearchRow->addWidget(archiveSearchButton);
    archiveSearchRow->addWidget(archiveResults,1);
    archiveSearchRow->addWidget(archiveDownloadButton);
    libraryLayout->addLayout(archiveSearchRow);

    auto *libraryToolbar = new QGridLayout;
    libraryToolbar->setHorizontalSpacing(4); libraryToolbar->setVerticalSpacing(4);
    auto *addTracks = new QPushButton("AÑADIR CARPETA");
    addTracks->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    auto *addFiles = new QPushButton("ARCHIVOS");
    auto *removeTracks = new QPushButton("QUITAR");
    auto *clearTracks = new QPushButton("VACIAR");
    auto *sortMode = new QComboBox(libraryPanel);
    sortMode->addItems({"ORDENAR · BPM","ORDENAR · COLOR","ORDENAR · NOMBRE"});
    auto *sectionFilter = new QComboBox(libraryPanel);
    sectionFilter->addItem("TODAS LAS SECCIONES");
    auto *targetDeck = new QComboBox(libraryPanel);
    targetDeck->addItems({"DECK A","DECK B"});
    auto *loadSelected = new QPushButton("CARGAR SELECCIÓN");
    const QList<QWidget*> libraryControls{addTracks,addFiles,removeTracks,clearTracks,sortMode,sectionFilter,targetDeck,loadSelected};
    for (QWidget *w : libraryControls) {
        w->setMinimumWidth(0);
        if (auto *button=qobject_cast<QPushButton*>(w)) button->setMinimumHeight(28);
    }
    libraryToolbar->addWidget(addTracks,0,0,1,2);
    libraryToolbar->addWidget(addFiles,0,2);
    libraryToolbar->addWidget(removeTracks,0,3);
    libraryToolbar->addWidget(clearTracks,1,0);
    libraryToolbar->addWidget(sortMode,1,1,1,3);
    libraryToolbar->addWidget(sectionFilter,2,0,1,4);
    libraryToolbar->addWidget(targetDeck,3,0,1,1);
    libraryToolbar->addWidget(loadSelected,3,1,1,3);
    libraryLayout->addLayout(libraryToolbar);

    auto *libraryEmptyState = new QLabel(
        "BIBLIOTECA VACÍA\n\nAÑADIR CARPETA para escanear subcarpetas.\nLos BPM se calculan sobre el audio real.",
        libraryPanel);
    libraryEmptyState->setObjectName("libraryEmptyState");
    libraryEmptyState->setAlignment(Qt::AlignCenter);
    libraryEmptyState->setWordWrap(true);
    libraryEmptyState->setMinimumHeight(100);
    libraryEmptyState->setStyleSheet("QLabel#libraryEmptyState{color:#9eacc2;background:#101827;border:1px dashed #465873;border-radius:8px;padding:12px;font-size:10px;font-weight:800;}");
    auto *trackLibrary = new TrackLibraryWidget(libraryPanel);
    auto *libraryContent = new QStackedWidget(libraryPanel);
    libraryContent->setObjectName("musicLibraryContent");
    libraryContent->addWidget(libraryEmptyState);
    libraryContent->addWidget(trackLibrary);
    libraryLayout->addWidget(libraryContent,1);

    auto *leftTabs = new QTabWidget(libraryDock);
    leftTabs->setObjectName("arecsonLeftWorkspaceTabs");
    leftTabs->setDocumentMode(true);
    leftTabs->setMovable(false);
    leftTabs->setStyleSheet("QTabWidget::pane{border:1px solid #344158;background:#111925;} QTabBar::tab{background:#1b2636;color:#9eafc6;padding:8px 9px;font-size:9px;font-weight:900;border:1px solid #344158;} QTabBar::tab:selected{background:#354866;color:#ffffff;border-bottom:2px solid #59d8cb;}");
    libraryDock->setWidget(libraryPanel);

    auto *archiveNetwork = new QNetworkAccessManager(this);
    auto loadLibraryPathIntoDeck = [this](const QString &path,bool deckA) {
        if(!QFileInfo::exists(path)){statusBar()->showMessage("El archivo ya no existe o no se ha descargado correctamente.",4500);return;}
        Deck *deck=deckA?&leftDeck:&rightDeck;
        WaveformWidget *waveform=deckA?leftWaveform:rightWaveform;
        if(waveform) waveform->loadFile(path);
        deck->load(QUrl::fromLocalFile(path));
        statusBar()->showMessage(QString("Cargado en DECK %1: %2").arg(deckA?"A":"B",QFileInfo(path).fileName()),3500);
    };

    const QString appDataPath=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(appDataPath);
    const QString libraryCachePath=QDir(appDataPath).filePath("biblioteca_cache.json");
    auto *libraryCacheWriter=new QThreadPool(this);
    libraryCacheWriter->setMaxThreadCount(1);
    QHash<QString,QJsonObject> libraryCache;
    {
        QFile cacheFile(libraryCachePath);
        if(cacheFile.open(QIODevice::ReadOnly)){
            const QJsonDocument doc=QJsonDocument::fromJson(cacheFile.readAll());
            if(doc.isObject()){
                const QJsonArray rows=doc.object().value("tracks").toArray();
                for(const QJsonValue &v:rows){const QJsonObject o=v.toObject();const QString p=o.value("path").toString();if(!p.isEmpty())libraryCache.insert(p,o);}
            }
        }
    }
    auto saveLibraryCache=[trackLibrary,libraryCachePath,libraryCacheWriter] {
        QJsonArray rows;
        for(int i=0;i<trackLibrary->count();++i){
            auto *item=trackLibrary->item(i);const QString path=item->data(Qt::UserRole).toString();if(path.isEmpty())continue;
            const QFileInfo info(path);QJsonObject o;
            o.insert("path",path);o.insert("section",item->data(Qt::UserRole+2).toString());
            o.insert("bpm",item->data(Qt::UserRole+1).toFloat());
            o.insert("size",static_cast<double>(info.size()));o.insert("modified",static_cast<double>(info.lastModified().toMSecsSinceEpoch()));
            rows.append(o);
        }
        QJsonObject cacheRoot;cacheRoot.insert("version",1);cacheRoot.insert("tracks",rows);
        const QByteArray json=QJsonDocument(cacheRoot).toJson(QJsonDocument::Indented);
        libraryCacheWriter->start([libraryCachePath,json]{
            QSaveFile file(libraryCachePath);
            if(file.open(QIODevice::WriteOnly)){file.write(json);file.commit();}
        });
    };
    auto renderLibraryRow=[trackLibrary,loadLibraryPathIntoDeck](QListWidgetItem *item) {
        if(!item)return;
        const QString path=item->data(Qt::UserRole).toString();
        const QString title=QFileInfo(path).completeBaseName();
        const float bpm=item->data(Qt::UserRole+1).toFloat();
        const QString state=item->data(Qt::UserRole+3).toString();
        QColor bpmColor("#6f7d92");
        QString bpmText="SIN BPM";
        if(state=="ANALYZING") bpmText="ANALIZANDO…";
        else if(bpm>=60.0f&&bpm<=200.0f){
            bpmText=QString::number(bpm,'f',1)+" BPM";
            if(bpm<120.0f)bpmColor=QColor("#5d9dff");
            else if(bpm<128.0f)bpmColor=QColor("#55d58a");
            else if(bpm<135.0f)bpmColor=QColor("#ffad50");
            else bpmColor=QColor("#ff626b");
        }
        auto *row=new QWidget(trackLibrary);
        auto *h=new QHBoxLayout(row);h->setContentsMargins(2,1,2,1);h->setSpacing(4);
        auto *stripe=new QFrame(row);stripe->setFixedWidth(4);stripe->setStyleSheet("background:"+bpmColor.name()+";border-radius:2px;");
        auto *name=new QLabel(title,row);name->setMinimumWidth(0);name->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        name->setText(QFontMetrics(name->font()).elidedText(title,Qt::ElideRight,125));
        name->setToolTip(path+"\nSección: "+item->data(Qt::UserRole+2).toString());
        name->setStyleSheet("color:#e4eaf5;font-size:9px;font-weight:700;border:0;");
        auto *tempo=new QLabel(bpmText,row);tempo->setAlignment(Qt::AlignCenter);tempo->setMinimumWidth(74);
        tempo->setStyleSheet("color:"+bpmColor.name()+";font-size:12px;font-weight:1000;border:0;");
        auto *a=new QPushButton("A",row);auto *b=new QPushButton("B",row);
        for(auto *button:{a,b}){button->setFixedSize(23,24);button->setCursor(Qt::PointingHandCursor);button->setStyleSheet("QPushButton{background:#202d42;color:#eaf1ff;border:1px solid #536987;border-radius:4px;font-size:9px;font-weight:900;} QPushButton:hover{background:#365b83;}");}
        QObject::connect(a,&QPushButton::clicked,row,[loadLibraryPathIntoDeck,path]{loadLibraryPathIntoDeck(path,true);});
        QObject::connect(b,&QPushButton::clicked,row,[loadLibraryPathIntoDeck,path]{loadLibraryPathIntoDeck(path,false);});
        h->addWidget(stripe);h->addWidget(name,1);h->addWidget(tempo);h->addWidget(a);h->addWidget(b);
        item->setSizeHint(QSize(0,34));trackLibrary->setItemWidget(item,row);
        item->setText(title+" "+bpmText);
        item->setToolTip(path+"\nSección: "+item->data(Qt::UserRole+2).toString());
    };
    auto updateLibraryContent=[trackLibrary,libraryContent]{libraryContent->setCurrentWidget(trackLibrary->count()==0?libraryContent->widget(0):trackLibrary);};
    auto applyLibraryFilter=[trackLibrary,librarySearch,sectionFilter,updateLibraryContent] {
        const QString needle=librarySearch->text().trimmed();
        const QString section=sectionFilter->currentData().toString();
        for(int i=0;i<trackLibrary->count();++i){
            auto *item=trackLibrary->item(i);
            const bool sectionOk=section.isEmpty()||item->data(Qt::UserRole+2).toString()==section;
            const bool textOk=needle.isEmpty()||item->text().contains(needle,Qt::CaseInsensitive)||item->data(Qt::UserRole).toString().contains(needle,Qt::CaseInsensitive);
            item->setHidden(!(sectionOk&&textOk));
        }
        updateLibraryContent();
    };
    auto syncBrowseRange=[browseDial,trackLibrary] {
        const int maximum=qMax(0,trackLibrary->count()-1);const QSignalBlocker blocker(browseDial);browseDial->setRange(0,maximum);
        if(trackLibrary->currentRow()>=0)browseDial->setValue(trackLibrary->currentRow());
    };
    connect(browseDial,&QDial::valueChanged,this,[libraryDock,trackLibrary](int row){if(row<0||row>=trackLibrary->count())return;trackLibrary->setCurrentRow(row);libraryDock->show();libraryDock->raise();});
    trackLibrary->setMinimumHeight(0);trackLibrary->setMaximumHeight(410);trackLibrary->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    trackLibrary->setUniformItemSizes(true);trackLibrary->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);trackLibrary->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    trackLibrary->setStyleSheet("QListWidget{background:#0b0e16;border:1px solid #343b52;border-radius:7px;color:#edf0fa;padding:3px;} QListWidget::item{padding:1px;border-bottom:1px solid #202638;min-height:32px;} QListWidget::item:selected{background:#293c59;color:white;}");
    connect(trackLibrary->model(),&QAbstractItemModel::rowsInserted,libraryContent,[updateLibraryContent](const QModelIndex&,int,int){updateLibraryContent();});
    connect(trackLibrary->model(),&QAbstractItemModel::rowsRemoved,libraryContent,[updateLibraryContent](const QModelIndex&,int,int){updateLibraryContent();});
    connect(trackLibrary->model(),&QAbstractItemModel::modelReset,libraryContent,updateLibraryContent);
    connect(librarySearch,&QLineEdit::textChanged,this,[applyLibraryFilter](const QString&){applyLibraryFilter();});
    connect(sectionFilter,qOverload<int>(&QComboBox::currentIndexChanged),this,[applyLibraryFilter](int){applyLibraryFilter();});

    // BPM colour-matching workspace: compares the two loaded tracks using
    // the audio engine's measured tempo, never fabricated/demo values.
    auto *bpmMatchPage = new QWidget;
    auto *bpmMatchLayout = new QVBoxLayout(bpmMatchPage);
    bpmMatchLayout->setContentsMargins(14, 12, 14, 12);
    bpmMatchLayout->setSpacing(10);
    auto *bpmMatchTitle = new QLabel("BPM MATCH  ·  COMPATIBILIDAD DE TEMPO Y COLORES");
    bpmMatchTitle->setStyleSheet("color:#f0eaff;font-size:14px;font-weight:900;letter-spacing:1px;padding:3px 0;");
    bpmMatchLayout->addWidget(bpmMatchTitle);
    auto *bpmDeckRow = new QHBoxLayout;
    bpmDeckRow->setSpacing(14);
    auto makeBpmCard = [bpmMatchPage](const QString &deckName, QLabel **tempoOut, QLabel **trackOut) {
        auto *card = new QFrame(bpmMatchPage);
        card->setMinimumSize(300, 128);
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        card->setStyleSheet("QFrame{background:#080e1b;border:2px solid #53627f;border-radius:10px;}");
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(12, 9, 12, 9);
        v->setSpacing(6);
        auto *name = new QLabel(deckName);
        name->setStyleSheet("color:#e2e9f8;font-size:11px;font-weight:900;border:0;");
        auto *tempo = new QLabel("— BPM");
        tempo->setAlignment(Qt::AlignCenter);
        tempo->setMinimumHeight(48);
        tempo->setStyleSheet("color:#ffffff;background:#293449;font-size:32px;font-weight:1000;border:1px solid #71809b;border-radius:7px;padding:3px 8px;");
        auto *track = new QLabel("SIN PISTA");
        track->setAlignment(Qt::AlignCenter);
        track->setWordWrap(true);
        track->setMinimumHeight(42);
        track->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        track->setStyleSheet("color:#d5deef;font-size:10px;font-weight:800;border:0;padding:3px 6px;");
        track->setTextInteractionFlags(Qt::NoTextInteraction);
        track->setToolTip("Nombre completo de la pista cargada en este deck.");
        v->addWidget(name);
        v->addWidget(tempo);
        v->addWidget(track);
        *tempoOut = tempo;
        *trackOut = track;
        return card;
    };
    QLabel *bpmAValue = nullptr, *bpmATrack = nullptr;
    QLabel *bpmBValue = nullptr, *bpmBTrack = nullptr;
    bpmDeckRow->addWidget(makeBpmCard("DECK A", &bpmAValue, &bpmATrack));
    bpmDeckRow->addWidget(makeBpmCard("DECK B", &bpmBValue, &bpmBTrack));
    bpmMatchLayout->addLayout(bpmDeckRow);
    auto *bpmCompatibility = new QLabel("CARGA DOS CANCIONES PARA COMPARAR");
    bpmCompatibility->setAlignment(Qt::AlignCenter);
    bpmCompatibility->setMinimumHeight(38);
    bpmCompatibility->setStyleSheet("color:#f0f4ff;background:#202b40;font-size:13px;font-weight:900;padding:8px;border:1px solid #53627f;border-radius:7px;");
    bpmMatchLayout->addWidget(bpmCompatibility);
    auto *bpmLegend = new QLabel("TEMPO:  <100 AZUL   ·   100–119 CIAN   ·   120–129 VERDE   ·   130–139 ÁMBAR   ·   ≥140 MAGENTA");
    bpmLegend->setWordWrap(true);
    bpmLegend->setAlignment(Qt::AlignCenter);
    bpmLegend->setStyleSheet("color:#d5deef;font-size:10px;font-weight:800;background:#111a2a;border:1px solid #34425c;border-radius:6px;padding:6px;");
    bpmMatchLayout->addWidget(bpmLegend);

    auto *bpmLibraryHeading = new QLabel("BIBLIOTECA · SELECCIONA UNA CANCIÓN Y CÁRGALA EN UN DECK");
    bpmLibraryHeading->setStyleSheet("color:#aeb8cc;font-size:9px;font-weight:900;border:0;");
    bpmMatchLayout->addWidget(bpmLibraryHeading);
    auto *bpmTrackList = new QListWidget(bpmMatchPage);
    bpmTrackList->setObjectName("bpmTrackPicker");
    bpmTrackList->setMinimumHeight(54);
    bpmTrackList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    bpmTrackList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    bpmTrackList->setStyleSheet("QListWidget{background:#0b0e16;border:1px solid #343b52;border-radius:6px;color:#edf0fa;padding:2px;} QListWidget::item{padding:5px;border-bottom:1px solid #202638;} QListWidget::item:selected{background:#493d70;color:white;} QScrollBar:vertical{background:#111827;width:13px;margin:2px;border-radius:5px;} QScrollBar::handle:vertical{background:#697896;min-height:22px;border-radius:5px;} QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}");
    bpmMatchLayout->addWidget(bpmTrackList, 1);
    auto syncBpmPicker = [trackLibrary, bpmTrackList] {
        const QString selectedPath = bpmTrackList->currentItem()
            ? bpmTrackList->currentItem()->data(Qt::UserRole).toString() : QString();
        bpmTrackList->clear();
        for (int i = 0; i < trackLibrary->count(); ++i) {
            const auto *source = trackLibrary->item(i);
            auto *item = new QListWidgetItem(source->text(), bpmTrackList);
            item->setData(Qt::UserRole, source->data(Qt::UserRole));
            item->setForeground(source->foreground());
            item->setToolTip(source->toolTip());
            if (!selectedPath.isEmpty() && item->data(Qt::UserRole).toString() == selectedPath)
                bpmTrackList->setCurrentItem(item);
        }
        if (bpmTrackList->count() > 0 && !bpmTrackList->currentItem())
            bpmTrackList->setCurrentRow(0);
    };
    syncBpmPicker();
    connect(trackLibrary->model(), &QAbstractItemModel::rowsInserted, bpmTrackList,
            [syncBpmPicker](const QModelIndex &, int, int) { syncBpmPicker(); });
    connect(trackLibrary->model(), &QAbstractItemModel::rowsRemoved, bpmTrackList,
            [syncBpmPicker](const QModelIndex &, int, int) { syncBpmPicker(); });
    connect(trackLibrary->model(), &QAbstractItemModel::modelReset, bpmTrackList, syncBpmPicker);
    // BPM analysis changes item data/text without inserting or removing rows.
    // Refresh the picker on those updates too, preserving the selected file.
    connect(trackLibrary->model(), &QAbstractItemModel::dataChanged, bpmTrackList,
            [syncBpmPicker](const QModelIndex &, const QModelIndex &, const QList<int> &) {
                syncBpmPicker();
            });
    auto *bpmLoadButtons = new QHBoxLayout;
    auto *bpmLoadA = new QPushButton("CARGAR EN DECK A");
    auto *bpmLoadB = new QPushButton("CARGAR EN DECK B");
    bpmLoadA->setObjectName("bpmLoadDeckA");
    bpmLoadB->setObjectName("bpmLoadDeckB");
    bpmLoadA->setStyleSheet("QPushButton{background:#17334a;color:#a8ddff;border:1px solid #397da5;border-radius:5px;padding:6px;font-size:9px;font-weight:900;} QPushButton:hover{background:#225273;}");
    bpmLoadB->setStyleSheet("QPushButton{background:#34234b;color:#e0c3ff;border:1px solid #7953a0;border-radius:5px;padding:6px;font-size:9px;font-weight:900;} QPushButton:hover{background:#50336f;}");
    bpmLoadButtons->addWidget(bpmLoadA);
    bpmLoadButtons->addWidget(bpmLoadB);
    bpmMatchLayout->addLayout(bpmLoadButtons);
    auto loadBpmPickerTrack = [this, bpmTrackList](bool deckA) {
        auto *item = bpmTrackList->currentItem();
        if (!item) {
            statusBar()->showMessage("Selecciona primero una canción de la lista.", 3000);
            return;
        }
        const QString path = item->data(Qt::UserRole).toString();
        if (!QFileInfo::exists(path)) {
            statusBar()->showMessage("El archivo ya no existe en la biblioteca.", 4000);
            return;
        }
        Deck *deck = deckA ? &leftDeck : &rightDeck;
        WaveformWidget *waveform = deckA ? leftWaveform : rightWaveform;
        if (waveform) waveform->loadFile(path);
        deck->load(QUrl::fromLocalFile(path));
        statusBar()->showMessage(QString("Cargando %1 en DECK %2 · análisis BPM en curso")
            .arg(QFileInfo(path).fileName(), deckA ? "A" : "B"), 4000);
    };
    connect(bpmLoadA, &QPushButton::clicked, this, [loadBpmPickerTrack] { loadBpmPickerTrack(true); });
    connect(bpmLoadB, &QPushButton::clicked, this, [loadBpmPickerTrack] { loadBpmPickerTrack(false); });
    bpmTrackList->setToolTip("Lista desplazable: usa la rueda del ratón o la barra vertical para recorrer las canciones.");

    multiView->addWidget(bpmMatchPage);
    auto bpmColour = [](float bpm) {
        if (bpm < 100.0f) return QString("#69a9ff");
        if (bpm < 120.0f) return QString("#55d8e8");
        if (bpm < 130.0f) return QString("#65df9a");
        if (bpm < 140.0f) return QString("#ffc36b");
        return QString("#e58aff");
    };
    auto bpmMatchTimer = new QTimer(this);
    connect(bpmMatchTimer, &QTimer::timeout, this,
            [this, bpmAValue, bpmATrack, bpmBValue, bpmBTrack, bpmCompatibility, bpmColour] {
        const float a = leftDeck.bpm();
        const float b = rightDeck.bpm();
        const bool validA = a >= 60.0f && a <= 200.0f;
        const bool validB = b >= 60.0f && b <= 200.0f;
        bpmAValue->setText(validA ? QString("%1 BPM").arg(a, 0, 'f', 1) : "ANALIZANDO");
        bpmBValue->setText(validB ? QString("%1 BPM").arg(b, 0, 'f', 1) : "ANALIZANDO");
        bpmAValue->setStyleSheet(QString("color:#ffffff;background:%1;font-size:32px;font-weight:1000;border:1px solid #ffffff;border-radius:7px;padding:3px 8px;").arg(validA ? bpmColour(a) : "#354158"));
        bpmBValue->setStyleSheet(QString("color:#ffffff;background:%1;font-size:32px;font-weight:1000;border:1px solid #ffffff;border-radius:7px;padding:3px 8px;").arg(validB ? bpmColour(b) : "#354158"));
        const QString trackA = leftDeck.isLoaded() && leftTrack ? leftTrack->text() : "SIN PISTA";
        const QString trackB = rightDeck.isLoaded() && rightTrack ? rightTrack->text() : "SIN PISTA";
        bpmATrack->setText(trackA);
        bpmBTrack->setText(trackB);
        bpmATrack->setToolTip(trackA);
        bpmBTrack->setToolTip(trackB);
        if (!validA || !validB) {
            bpmCompatibility->setText("CARGA DOS CANCIONES Y ESPERA AL ANÁLISIS BPM");
            bpmCompatibility->setStyleSheet("color:#f0f4ff;background:#202b40;font-size:13px;font-weight:900;padding:8px;border:1px solid #53627f;border-radius:7px;");
            return;
        }
        const float difference = std::abs(a - b);
        const QString status = difference <= 2.0f ? "MUY COMPATIBLES" :
                               difference <= 5.0f ? "COMPATIBLES CON AJUSTE" : "TEMPOS ALEJADOS";
        const QString colour = difference <= 2.0f ? "#65df9a" :
                               difference <= 5.0f ? "#ffc36b" : "#ff777f";
        bpmCompatibility->setText(QString("%1  ·  DIFERENCIA %2 BPM").arg(status).arg(difference, 0, 'f', 1));
        bpmCompatibility->setStyleSheet(QString("color:#101522;background:%1;font-size:13px;font-weight:1000;padding:8px;border:1px solid #ffffff;border-radius:7px;").arg(colour));
    });
    bpmMatchTimer->start(500);
    // The upper information/library display must sit above the physical-style decks.
    // Professional dual-deck waveform rail: move the existing analyzed waveforms
    // out of the compact hardware drawing and give them the full-width top lane.
    auto *waveformRail = new QWidget(root);
    waveformRail->setObjectName("professionalWaveformRail");
    auto *waveformRailLayout = new QVBoxLayout(waveformRail);
    waveformRailLayout->setContentsMargins(0, 2, 0, 2);
    // Reserve enough vertical room for the brand and both waveform lanes; avoid clipping Deck A at the top edge.
    waveformRail->setMinimumHeight(0);
    waveformRailLayout->setSpacing(2);
    auto *waveformBrand = new QLabel("ARECSON");
    waveformBrand->setObjectName("waveformBrand");
    waveformBrand->setAlignment(Qt::AlignCenter);
    waveformBrand->setMinimumHeight(0);
    waveformBrand->setMaximumHeight(20);
    waveformBrand->setStyleSheet(
        "QLabel#waveformBrand{color:#e8edf7;background:#111925;border:1px solid #344158;"
        "border-radius:5px;font-size:13px;font-weight:1000;letter-spacing:4px;padding:1px 8px;}");
    waveformRailLayout->addWidget(waveformBrand, 0);
    auto makeWaveformLane = [waveformRail](const QString &deckName, WaveformWidget *waveform,
                                            QLabel *trackLabel, const QString &accent) {
        auto *lane = new QFrame(waveformRail);
        lane->setObjectName(deckName == "DECK A" ? "waveformLaneA" : "waveformLaneB");
        lane->setStyleSheet(QString("QFrame#waveformLane%1{background:#0d1421;border:1px solid %2;border-radius:8px;}")
                            .arg(deckName == "DECK A" ? "A" : "B", accent));
        auto *laneLayout = new QVBoxLayout(lane);
        laneLayout->setContentsMargins(8, 3, 8, 3);
        laneLayout->setSpacing(2);
        auto *meta = new QHBoxLayout;
        auto *name = new QLabel(deckName);
        name->setStyleSheet(QString("color:%1;font-size:10px;font-weight:900;letter-spacing:1px;border:0;").arg(accent));
        auto *track = new QLabel(trackLabel ? trackLabel->text() : "SIN CANCIÓN CARGADA");
        track->setObjectName(deckName == "DECK A" ? "waveformTrackA" : "waveformTrackB");
        track->setMinimumWidth(0);
        track->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        track->setStyleSheet("color:#e7edf8;font-size:10px;font-weight:800;border:0;");
        track->setToolTip("Canción cargada en este deck");
        meta->addWidget(name);
        meta->addWidget(track, 1);
        laneLayout->addLayout(meta);
        if (waveform) {
            if (QWidget *oldParent = waveform->parentWidget()) {
                if (QLayout *oldLayout = oldParent->layout())
                    oldLayout->removeWidget(waveform);
            }
            waveform->setParent(lane);
            waveform->setMinimumHeight(30);
            waveform->setMaximumHeight(48);
            waveform->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            waveform->setToolTip("Forma de onda completa · posición de reproducción en tiempo real");
            waveform->show();
            laneLayout->addWidget(waveform);
        }
        return lane;
    };
    waveformRailLayout->addWidget(makeWaveformLane("DECK A", leftWaveform, leftTrack, "#62d9c8"), 1);
    waveformRailLayout->addWidget(makeWaveformLane("DECK B", rightWaveform, rightTrack, "#ff9b72"), 1);
    auto *waveformMetaTimer = new QTimer(waveformRail);
    waveformMetaTimer->setInterval(300);
    connect(waveformMetaTimer, &QTimer::timeout, waveformRail, [this, waveformRail] {
        if (auto *label = waveformRail->findChild<QLabel*>("waveformTrackA"))
            label->setText(leftDeck.isLoaded() && leftTrack ? leftTrack->text() : "SIN CANCIÓN CARGADA");
        if (auto *label = waveformRail->findChild<QLabel*>("waveformTrackB"))
            label->setText(rightDeck.isLoaded() && rightTrack ? rightTrack->text() : "SIN CANCIÓN CARGADA");
        if (leftWaveform) {
            leftWaveform->setBpm(leftDeck.bpm());
            std::array<qint64, 4> cuesA{};
            for (int i = 0; i < 4; ++i) cuesA[static_cast<std::size_t>(i)] = leftDeck.hotCuePosition(i);
            leftWaveform->setHotCues(cuesA);
            leftWaveform->setLoop(leftDeck.loopStart(), leftDeck.loopEnd(), leftDeck.loopActive());
        }
        if (rightWaveform) {
            rightWaveform->setBpm(rightDeck.bpm());
            std::array<qint64, 4> cuesB{};
            for (int i = 0; i < 4; ++i) cuesB[static_cast<std::size_t>(i)] = rightDeck.hotCuePosition(i);
            rightWaveform->setHotCues(cuesB);
            rightWaveform->setLoop(rightDeck.loopStart(), rightDeck.loopEnd(), rightDeck.loopActive());
        }
    });
    waveformMetaTimer->start();

    auto *visualizerArea = new QWidget(root);
    visualizerArea->setObjectName("responsiveVisualizerArea");
    visualizerArea->setMinimumSize(0, 0);
    visualizerArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *visualizerLayout = new QVBoxLayout(visualizerArea);
    visualizerLayout->setContentsMargins(0, 0, 0, 0);
    visualizerLayout->setSpacing(2);
    multiView->setParent(visualizerArea);
    waveformRail->setParent(visualizerArea);
    visualizerLayout->addWidget(multiView, 3);
    visualizerLayout->addWidget(waveformRail, 7);

    layout->addWidget(visualizerArea);
    layout->addWidget(workspace);
    // Exact vertical proportions: header 8%, visualizers 22%, DJ cabin 70%.
    layout->setStretch(0, 8);
    layout->setStretch(1, 22);
    layout->setStretch(2, 70);

    setCentralWidget(root);
    // Keep the left library/tools dock deliberately narrow so the controller
    // receives most of the horizontal workspace.
    addDockWidget(Qt::LeftDockWidgetArea, libraryDock);
    resizeDocks({libraryDock}, {340}, Qt::Horizontal);
    // Unified right-side performance workspace: the Numark controller itself
    // remains untouched. The dock only adds software tools around it.
    // All performance tools share the library's left-hand tab column.
    leftTabs->addTab(leftPortsPanel, "PUERTOS");

    auto *fxToolsPage = new QWidget(leftTabs);
    auto *fxToolsLayout = new QVBoxLayout(fxToolsPage);
    fxToolsLayout->setContentsMargins(12, 12, 12, 12);
    fxToolsLayout->setSpacing(10);
    auto *fxToolsTitle = new QLabel("RACK DE EFECTOS");
    fxToolsTitle->setStyleSheet("color:#d9c8ff;font-size:12px;font-weight:900;");
    fxToolsLayout->addWidget(fxToolsTitle);
    auto *fxToolsHint = new QLabel("Abre el rack independiente de cada deck. Los cambios se aplican al audio en tiempo real.");
    fxToolsHint->setWordWrap(true);
    fxToolsHint->setStyleSheet("color:#91a0b6;font-size:9px;");
    fxToolsLayout->addWidget(fxToolsHint);
    for (const auto &entry : {qMakePair(QString("ABRIR FX · DECK A"), QString("rightFxDeckA")),
                              qMakePair(QString("ABRIR FX · DECK B"), QString("rightFxDeckB"))}) {
        auto *launch = new QPushButton(entry.first, fxToolsPage);
        launch->setMinimumHeight(42);
        launch->setCursor(Qt::PointingHandCursor);
        launch->setStyleSheet("QPushButton{background:#28203c;color:#e3d7ff;border:1px solid #8068b5;border-radius:6px;font-size:10px;font-weight:900;} QPushButton:hover{background:#49346c;}");
        const QString targetName = entry.second;
        connect(launch, &QPushButton::clicked, this, [this, targetName] {
            if (auto *rack = findChild<QPushButton*>(targetName)) rack->click();
            else statusBar()->showMessage("El rack FX todavía no está disponible para este deck.", 3500);
        });
        fxToolsLayout->addWidget(launch);
    }
    fxToolsLayout->addStretch(1);
    leftTabs->addTab(fxToolsPage, "FX");

    auto *voiceFxPage = new QWidget(leftTabs);
    auto *voiceFxLayout = new QVBoxLayout(voiceFxPage);
    voiceFxLayout->setContentsMargins(10, 10, 10, 10); voiceFxLayout->setSpacing(6);
    auto *voiceTitle = new QLabel("VOICE FX · MICRÓFONO"); voiceTitle->setStyleSheet("color:#9fe9df;font-size:11px;font-weight:900;"); voiceFxLayout->addWidget(voiceTitle);
    auto *voiceInput = new QComboBox(voiceFxPage); voiceInput->setObjectName("voiceFxDockInput"); voiceInput->addItem("Entrada predeterminada");
    const auto voiceInputs = engine.inputDevices();
    for (const auto &device : voiceInputs) voiceInput->addItem(QString::fromStdString(device.name));
    voiceFxLayout->addWidget(new QLabel("ENTRADA DE AUDIO INDEPENDIENTE", voiceFxPage)); voiceFxLayout->addWidget(voiceInput);
    auto *voiceChannel = new QComboBox(voiceFxPage);
    voiceChannel->addItems({"CANAL 1 · IN 1", "CANAL 2 · IN 2", "MIX 1+2 · MONO"});
    voiceChannel->setCurrentIndex(2);
    voiceFxLayout->addWidget(new QLabel("CANAL DE CAPTURA", voiceFxPage)); voiceFxLayout->addWidget(voiceChannel);
    engine.setMicrophoneChannel(2);
    auto *voiceStatus = new QLabel(engine.microphoneAvailable() ? "Micrófono disponible" : "Micrófono sin abrir", voiceFxPage); voiceStatus->setWordWrap(true); voiceFxLayout->addWidget(voiceStatus);
    auto *voiceMeter = new QProgressBar(voiceFxPage); voiceMeter->setRange(0, 1000); voiceMeter->setTextVisible(false); voiceMeter->setFixedHeight(12); voiceFxLayout->addWidget(voiceMeter);
    auto *voiceOn = new QCheckBox("MIC ON / MONITORIZAR", voiceFxPage); voiceOn->setEnabled(engine.microphoneAvailable()); voiceFxLayout->addWidget(voiceOn);
    auto addVoiceSlider = [voiceFxPage, voiceFxLayout](const QString &caption, int maximum, int initial) {
        auto *label = new QLabel(caption, voiceFxPage); label->setStyleSheet("color:#cbd5e4;font-size:9px;font-weight:800;");
        auto *slider = new QSlider(Qt::Horizontal, voiceFxPage); slider->setRange(0, maximum); slider->setValue(initial); slider->setEnabled(false);
        voiceFxLayout->addWidget(label); voiceFxLayout->addWidget(slider); return slider;
    };
    auto *voiceGain = addVoiceSlider("NIVEL DE VOZ", 200, 80);
    auto *voiceEcho = addVoiceSlider("ECHO / DELAY", 85, 0);
    auto *voiceReverb = addVoiceSlider("REVERB", 90, 0);
    auto *voiceCharacter = new QComboBox(voiceFxPage); voiceCharacter->addItems({"CLEAN", "RADIO", "DISTORTION", "ROBOT"}); voiceCharacter->setEnabled(false);
    voiceFxLayout->addWidget(new QLabel("CARÁCTER DE VOZ", voiceFxPage)); voiceFxLayout->addWidget(voiceCharacter);
    auto *voiceFilter = new QComboBox(voiceFxPage); voiceFilter->addItems({"FILTER OFF", "HIGH-PASS · 120 Hz", "BAND-PASS · VOZ", "LOW-PASS · 1.2 kHz"}); voiceFilter->setEnabled(false);
    voiceFxLayout->addWidget(new QLabel("FILTRO VOCAL", voiceFxPage)); voiceFxLayout->addWidget(voiceFilter);
    auto *voiceNote = new QLabel("Pitch/Formant independiente requiere un procesador de cambio de tono con preservación de envolvente espectral; no se simula con un simple filtro.", voiceFxPage); voiceNote->setWordWrap(true); voiceNote->setStyleSheet("color:#91a0b6;font-size:8px;"); voiceFxLayout->addWidget(voiceNote);
    auto *voiceMeterTimer = new QTimer(voiceFxPage); voiceMeterTimer->setInterval(40);
    connect(voiceMeterTimer, &QTimer::timeout, voiceFxPage, [this, voiceMeter] { voiceMeter->setValue(qRound(std::clamp(engine.microphonePeak(), 0.0f, 1.0f) * 1000.0f)); }); voiceMeterTimer->start();
    connect(voiceChannel, qOverload<int>(&QComboBox::currentIndexChanged), voiceFxPage, [this](int index) { engine.setMicrophoneChannel(index); });
    connect(voiceInput, qOverload<int>(&QComboBox::currentIndexChanged), voiceFxPage, [this, voiceInput, voiceChannel, voiceStatus, voiceOn, voiceGain, voiceEcho, voiceReverb, voiceCharacter, voiceFilter](int index) {
        engine.setMicrophoneChannel(voiceChannel->currentIndex());
        const bool opened = engine.startMicrophone(index == 0 ? -1 : index - 1);
        voiceStatus->setText(opened ? QString("Captura independiente activa: %1 · %2").arg(voiceInput->currentText(), voiceChannel->currentText()) : "No se pudo abrir la entrada seleccionada.");
        voiceOn->setEnabled(opened); voiceGain->setEnabled(opened); voiceEcho->setEnabled(opened); voiceReverb->setEnabled(opened); voiceCharacter->setEnabled(opened); voiceFilter->setEnabled(opened); if (!opened) voiceOn->setChecked(false);
    });
    connect(voiceOn, &QCheckBox::toggled, this, [this](bool on) { engine.setMicrophoneEnabled(on); });
    connect(voiceGain, &QSlider::valueChanged, this, [this](int value) { engine.setMicrophoneGain(value / 100.0f); });
    connect(voiceEcho, &QSlider::valueChanged, this, [this](int value) { engine.setMicrophoneEcho(value / 100.0f); });
    connect(voiceReverb, &QSlider::valueChanged, this, [this](int value) { engine.setMicrophoneReverb(value / 100.0f); });
    connect(voiceCharacter, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) { engine.setMicrophoneEffect(index); });
    connect(voiceFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) { engine.setMicrophoneFilter(index); });
    voiceFxPage->setMinimumHeight(300);
    auto *performanceToolsPage=new QWidget(leftTabs);
    auto *performanceLayout=new QVBoxLayout(performanceToolsPage);performanceLayout->setContentsMargins(0,0,0,0);
    auto *performanceSplit=new QSplitter(Qt::Vertical,performanceToolsPage);
    performanceSplit->setChildrenCollapsible(false);performanceSplit->setHandleWidth(5);
    performanceSplit->addWidget(acidPage);performanceSplit->addWidget(voiceFxPage);
    performanceSplit->setStretchFactor(0,3);performanceSplit->setStretchFactor(1,2);
    performanceSplit->setSizes({430,360});performanceLayout->addWidget(performanceSplit);
    leftTabs->addTab(performanceToolsPage,"ACID / MIC");
    auto *samplesPage = new QWidget(leftTabs);
    auto *samplesLayout = new QVBoxLayout(samplesPage);
    samplesLayout->setContentsMargins(12, 12, 12, 12);
    samplesLayout->setSpacing(8);
    auto *samplesTitle = new QLabel("SAMPLE BANK · 8 SLOTS");
    samplesTitle->setStyleSheet("color:#9fe9df;font-size:11px;font-weight:900;");
    samplesLayout->addWidget(samplesTitle);
    auto *samplesHint = new QLabel("8 slots · hasta 30 s por muestra. Pulsa para disparar; si está vacío, carga un archivo. Las rutas se guardan para la próxima sesión.");
    samplesHint->setWordWrap(true);
    samplesHint->setStyleSheet("color:#91a0b6;font-size:9px;");
    samplesLayout->addWidget(samplesHint);
    auto *sampleGrid = new QGridLayout;
    sampleGrid->setSpacing(7);
    // Restore the eight sample slots across application restarts.
    QSettings sampleSettings("ARECSON", "DJ STUDIO");
    const QStringList savedSamplePaths = sampleSettings.value("samples/paths").toStringList();
    for (int slot = 0; slot < 8 && slot < savedSamplePaths.size(); ++slot) {
        const QString path = savedSamplePaths.at(slot);
        if (!path.isEmpty() && QFileInfo::exists(path))
            engine.loadSample(slot, path.toStdString());
    }
    for (int slot = 0; slot < 8; ++slot) {
        auto *sampleButton = new QPushButton(
            QString("SAMPLE %1%2").arg(slot + 1).arg(engine.sampleLoaded(slot) ? "  ✓" : "  +"),
            samplesPage);
        sampleButton->setMinimumHeight(42);
        sampleButton->setCursor(Qt::PointingHandCursor);
        sampleButton->setStyleSheet("QPushButton{background:#172d35;color:#a9eee4;border:1px solid #39766f;border-radius:6px;font-size:9px;font-weight:900;} QPushButton:hover{background:#24514e;color:white;}");
        connect(sampleButton, &QPushButton::clicked, this, [this, slot, sampleButton] {
            if (!engine.sampleLoaded(slot)) {
                const QString path = QFileDialog::getOpenFileName(
                    this, QString("Cargar SAMPLE %1").arg(slot + 1), QDir::homePath(),
                    "Audio compatible (*.wav *.mp3 *.flac *.aiff);;Todos los archivos (*)");
                if (path.isEmpty()) return;
                if (!engine.loadSample(slot, path.toStdString())) {
                    QMessageBox::warning(this, "ARECSON SAMPLE", "No se pudo cargar el archivo de audio.");
                    return;
                }
                QSettings settings("ARECSON", "DJ STUDIO");
                QStringList paths = settings.value("samples/paths").toStringList();
                while (paths.size() < 8) paths.push_back(QString());
                paths[slot] = path;
                settings.setValue("samples/paths", paths);
                sampleButton->setText(QString("SAMPLE %1  ✓").arg(slot + 1));
            }
            engine.triggerSample(slot);
            statusBar()->showMessage(QString("SAMPLE %1 disparado").arg(slot + 1), 1800);
        });
        sampleGrid->addWidget(sampleButton, slot / 2, slot % 2);
    }
    samplesLayout->addLayout(sampleGrid);
    samplesLayout->addStretch(1);
    leftTabs->addTab(samplesPage, "SAMPLES");

    auto *lightsPage = new QWidget(leftTabs);
    auto *lightsLayout = new QVBoxLayout(lightsPage);
    lightsLayout->setContentsMargins(12, 12, 12, 12);
    auto *lightsTitle = new QLabel("ARECSON LIGHTS");
    lightsTitle->setStyleSheet("color:#e4b7ff;font-size:12px;font-weight:900;");
    lightsLayout->addWidget(lightsTitle);
    auto *lightsInfo = new QLabel("Control de la iluminación visual del software. La iluminación RGB física solo se podrá controlar con hardware compatible.");
    lightsInfo->setWordWrap(true);
    lightsInfo->setStyleSheet("color:#91a0b6;font-size:9px;");
    lightsLayout->addWidget(lightsInfo);
    auto *lightsToggle = new QPushButton("ACTIVAR / DESACTIVAR RGB");
    lightsToggle->setMinimumHeight(42);
    lightsToggle->setCursor(Qt::PointingHandCursor);
    lightsToggle->setStyleSheet("QPushButton{background:#292039;color:#e8caff;border:1px solid #8e63b8;border-radius:6px;font-size:9px;font-weight:900;} QPushButton:hover{background:#49346c;}");
    connect(lightsToggle, &QPushButton::clicked, this, [this] {
        if (auto *toggle = findChild<QPushButton*>("arecsonRgbToggle")) toggle->click();
        else statusBar()->showMessage("Control RGB visual no disponible.", 2500);
    });
    lightsLayout->addWidget(lightsToggle);
    lightsLayout->addStretch(1);
    leftTabs->addTab(lightsPage, "LUCES");    auto *rightDock = new QDockWidget("LOOPS / VOICE FX", this);
    rightDock->setObjectName("arecsonRightToolsDock");
    rightDock->setAllowedAreas(Qt::RightDockWidgetArea | Qt::LeftDockWidgetArea);
    rightDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    rightDock->setMinimumWidth(320); rightDock->setMaximumWidth(360);
    rightDock->setWidget(leftTabs);
    addDockWidget(Qt::RightDockWidgetArea, rightDock);
    resizeDocks({rightDock}, {340}, Qt::Horizontal);

    libraryDock->setWindowTitle("ARECSON · BIBLIOTECA Y PERFORMANCE");
    resizeDocks({libraryDock}, {340}, Qt::Horizontal);
    auto persistLibrary=[trackLibrary,saveLibraryCache] {
        QStringList paths;
        for(int i=0;i<trackLibrary->count();++i){const QString p=trackLibrary->item(i)->data(Qt::UserRole).toString();if(!p.isEmpty())paths<<p;}
        QSettings settings("ARECSON","DJ STUDIO");settings.setValue("musicLibrary/paths",paths);
        saveLibraryCache();
    };
    QPointer<MainWindow> libraryWindowGuard(this);
    QPointer<QListWidget> libraryListGuard(trackLibrary);
    auto analyzeLibraryPath=[this,trackLibrary,renderLibraryRow,saveLibraryCache](const QString &path) {
        if(!QFileInfo::exists(path))return;
        for(int i=0;i<trackLibrary->count();++i)if(trackLibrary->item(i)->data(Qt::UserRole).toString()==path&&trackLibrary->item(i)->data(Qt::UserRole+1).toFloat()>0.0f)return;
        QPointer<MainWindow> guard(this);QPointer<QListWidget> list(trackLibrary);
        QThreadPool::globalInstance()->start([guard,list,path,renderLibraryRow,saveLibraryCache]{
            const TrackBpmAnalysis analysis=AudioEngine::analyzeTrackBpmFile(path.toStdString());
            if(!guard||!list)return;
            QMetaObject::invokeMethod(guard,[guard,list,path,bpm=analysis.bpm,renderLibraryRow,saveLibraryCache]{
                if(!guard||!list)return;
                for(int i=0;i<list->count();++i){
                    auto *item=list->item(i);if(item->data(Qt::UserRole).toString()!=path)continue;
                    const float valid=(std::isfinite(bpm)&&bpm>=60.0f&&bpm<=200.0f)?bpm:0.0f;
                    item->setData(Qt::UserRole+1,valid);item->setData(Qt::UserRole+3,valid>0.0f?"READY":"NO_BPM");
                    renderLibraryRow(item);saveLibraryCache();break;
                }
            },Qt::QueuedConnection);
        });
    };
    auto addLibraryPath=[trackLibrary,libraryCache,renderLibraryRow,analyzeLibraryPath](const QString &rawPath,const QString &section) {
        const QString path=QFileInfo(rawPath).canonicalFilePath().isEmpty()?QFileInfo(rawPath).absoluteFilePath():QFileInfo(rawPath).canonicalFilePath();
        if(path.isEmpty()||!QFileInfo::exists(path))return;
        for(int i=0;i<trackLibrary->count();++i)if(trackLibrary->item(i)->data(Qt::UserRole).toString()==path)return;
        auto *item=new QListWidgetItem;
        item->setData(Qt::UserRole,path);item->setData(Qt::UserRole+2,section);
        const QFileInfo info(path);const QJsonObject cached=libraryCache.value(path);
        const bool cacheValid=!cached.isEmpty()&&cached.value("size").toDouble(-1)==static_cast<double>(info.size())&&cached.value("modified").toDouble(-1)==static_cast<double>(info.lastModified().toMSecsSinceEpoch());
        const float bpm=cacheValid?static_cast<float>(cached.value("bpm").toDouble()):0.0f;
        const bool valid=std::isfinite(bpm)&&bpm>=60.0f&&bpm<=200.0f;
        item->setData(Qt::UserRole+1,valid?bpm:0.0f);
        item->setData(Qt::UserRole+3,cacheValid?(valid?"READY":"NO_BPM"):"ANALYZING");
        trackLibrary->addItem(item);renderLibraryRow(item);
        if(!cacheValid)analyzeLibraryPath(path);
    };
    auto refreshSectionFilter=[trackLibrary,sectionFilter] {
        const QString selected=sectionFilter->currentData().toString();
        QSet<QString> sections;
        for(int i=0;i<trackLibrary->count();++i){const QString section=trackLibrary->item(i)->data(Qt::UserRole+2).toString();if(!section.isEmpty())sections.insert(section);}
        const QSignalBlocker blocker(sectionFilter);sectionFilter->clear();sectionFilter->addItem("TODAS LAS SECCIONES","");
        QStringList sorted=sections.values();sorted.sort(Qt::CaseInsensitive);
        for(const QString &section:sorted)sectionFilter->addItem(section,section);
        const int index=sectionFilter->findData(selected);sectionFilter->setCurrentIndex(index>=0?index:0);
    };
    auto scanFolder=[this,trackLibrary,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter](const QString &root) {
        QPointer<MainWindow> guard(this);QPointer<QListWidget> list(trackLibrary);
        statusBar()->showMessage("Escaneando subcarpetas en segundo plano…",3000);
        QThreadPool::globalInstance()->start([guard,list,root,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
            QStringList files;QDirIterator it(root,QDir::Files,QDirIterator::Subdirectories);
            const QSet<QString> supportedAudio{"mp3","wav","flac","ogg"};
            while(it.hasNext()){const QString candidate=it.next();if(supportedAudio.contains(QFileInfo(candidate).suffix().toLower()))files<<candidate;}
            if(!guard||!list)return;
            QMetaObject::invokeMethod(guard,[guard,list,root,files,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
                if(!guard||!list)return;
                const QDir rootDir(root);
                for(const QString &path:files){
                    const QString relative=rootDir.relativeFilePath(QFileInfo(path).absolutePath());
                    const QString section=(relative=="."||relative.isEmpty())?QFileInfo(root).fileName():relative;
                    addLibraryPath(path,section);
                }
                persistLibrary();syncBrowseRange();refreshSectionFilter();applyLibraryFilter();
                guard->statusBar()->showMessage(QString("Escaneo terminado: %1 archivos de audio encontrados.").arg(files.size()),6000);
            },Qt::QueuedConnection);
        });
    };
    {
        QSettings settings("ARECSON","DJ STUDIO");
        const QStringList savedPaths=settings.value("musicLibrary/paths").toStringList();
        for(const QString &path:savedPaths)if(QFileInfo::exists(path)){
            QString section=libraryCache.value(path).value("section").toString();
            if(section.isEmpty())section=QFileInfo(QFileInfo(path).absolutePath()).fileName();
            addLibraryPath(path,section);
        }
        refreshSectionFilter();applyLibraryFilter();syncBrowseRange();
    }
    auto addLibraryFiles=[this,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter] {
        const QStringList files=QFileDialog::getOpenFileNames(this,"Añadir archivos de audio",QString(),"Audio (*.mp3 *.wav *.flac *.ogg)");
        for(const QString &path:files)addLibraryPath(path,QFileInfo(QFileInfo(path).absolutePath()).fileName());
        persistLibrary();syncBrowseRange();refreshSectionFilter();applyLibraryFilter();
    };
    connect(addTracks,&QPushButton::clicked,this,[this,scanFolder]{
        const QString folder=QFileDialog::getExistingDirectory(this,"Seleccionar carpeta de música",QDir::homePath(),QFileDialog::ShowDirsOnly);
        if(!folder.isEmpty())scanFolder(folder);
    });
    connect(addFiles,&QPushButton::clicked,this,addLibraryFiles);
    
    connect(removeTracks, &QPushButton::clicked, this, [trackLibrary, persistLibrary, syncBrowseRange, refreshSectionFilter, applyLibraryFilter] {
        const auto selected = trackLibrary->selectedItems();
        for (auto *item : selected) delete trackLibrary->takeItem(trackLibrary->row(item));
        persistLibrary();
        syncBrowseRange(); refreshSectionFilter(); applyLibraryFilter();
    });
    connect(clearTracks, &QPushButton::clicked, this, [trackLibrary, persistLibrary, syncBrowseRange, refreshSectionFilter, applyLibraryFilter] {
        trackLibrary->clear();
        persistLibrary();
        syncBrowseRange(); refreshSectionFilter(); applyLibraryFilter();
    });
    connect(sortMode,qOverload<int>(&QComboBox::currentIndexChanged),this,[trackLibrary,sortMode](int mode){
        QList<QListWidgetItem*> items;while(trackLibrary->count()>0)items.push_back(trackLibrary->takeItem(0));
        auto bpm=[](const QListWidgetItem *i){return i->data(Qt::UserRole+1).toFloat();};
        auto color=[](float v){return v<120.0f?0:v<128.0f?1:v<135.0f?2:3;};
        std::stable_sort(items.begin(),items.end(),[mode,bpm,color](const QListWidgetItem *a,const QListWidgetItem *b){
            const float av=bpm(a),bv=bpm(b);const bool va=av>=60.0f&&av<=200.0f,vb=bv>=60.0f&&bv<=200.0f;
            if(va!=vb)return va;if(!va)return a->text().compare(b->text(),Qt::CaseInsensitive)<0;
            if(mode==1&&color(av)!=color(bv))return color(av)<color(bv);
            if(mode==2)return a->text().compare(b->text(),Qt::CaseInsensitive)<0;
            return av<bv;
        });
        for(auto *item:items)trackLibrary->addItem(item);
    });
    auto loadLibraryItem=[this,trackLibrary,targetDeck,loadLibraryPathIntoDeck](QListWidgetItem *item){
        if(!item)return;loadLibraryPathIntoDeck(item->data(Qt::UserRole).toString(),targetDeck->currentIndex()==0);
    };
    connect(loadSelected,&QPushButton::clicked,this,[trackLibrary,loadLibraryItem]{loadLibraryItem(trackLibrary->currentItem());});
    // Internet Archive advanced search + metadata lookup + direct download; all HTTP requests are asynchronous.
    connect(archiveSearchButton,&QPushButton::clicked,this,[this,archiveNetwork,archiveSearch,archiveResults,archiveSearchButton]{
        const QString query=archiveSearch->text().trimmed();if(query.isEmpty())return;
        archiveSearchButton->setEnabled(false);archiveResults->clear();archiveResults->addItem("BUSCANDO…");
        QUrl url("https://archive.org/advancedsearch.php");QUrlQuery params;
        params.addQueryItem("q",query+" AND mediatype:audio");
        params.addQueryItem("fl[]","identifier");params.addQueryItem("fl[]","title");
        params.addQueryItem("rows","15");params.addQueryItem("output","json");
        url.setQuery(params);QNetworkRequest request(url);request.setTransferTimeout(20000);
        auto *reply=archiveNetwork->get(request);
        connect(reply,&QNetworkReply::finished,this,[this,reply,archiveResults,archiveSearchButton]{
            archiveSearchButton->setEnabled(true);
            if(reply->error()!=QNetworkReply::NoError){archiveResults->clear();archiveResults->addItem("ERROR DE BÚSQUEDA");statusBar()->showMessage("Internet Archive: "+reply->errorString(),5000);reply->deleteLater();return;}
            const QJsonObject response=QJsonDocument::fromJson(reply->readAll()).object().value("response").toObject();
            const QJsonArray docs=response.value("docs").toArray();archiveResults->clear();
            for(const QJsonValue &value:docs){const QJsonObject doc=value.toObject();const QString id=doc.value("identifier").toString();if(id.isEmpty())continue;archiveResults->addItem(doc.value("title").toString(id),id);}
            if(archiveResults->count()==0)archiveResults->addItem("SIN RESULTADOS");
            statusBar()->showMessage(QString("Internet Archive: %1 resultados. Selecciona uno y pulsa DESCARGAR.").arg(archiveResults->count()),6000);
            reply->deleteLater();
        });
    });
    connect(archiveDownloadButton,&QPushButton::clicked,this,[this,archiveNetwork,archiveResults,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
        const QString identifier=archiveResults->currentData().toString();if(identifier.isEmpty()){statusBar()->showMessage("Primero busca y selecciona un resultado de Internet Archive.",4000);return;}
        statusBar()->showMessage("Consultando metadatos y licencia de Internet Archive…",4000);
        auto *metadataReply=archiveNetwork->get(QNetworkRequest(QUrl("https://archive.org/metadata/"+identifier)));
        connect(metadataReply,&QNetworkReply::finished,this,[this,metadataReply,archiveNetwork,identifier,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
            if(metadataReply->error()!=QNetworkReply::NoError){statusBar()->showMessage("No se pudieron leer los metadatos del elemento.",5000);metadataReply->deleteLater();return;}
            const QJsonObject root=QJsonDocument::fromJson(metadataReply->readAll()).object();metadataReply->deleteLater();
            const QJsonObject metadata=root.value("metadata").toObject();
            const QString license=(metadata.value("licenseurl").toString()+" "+metadata.value("rights").toString()).toLower();
            const bool allowed=license.contains("creativecommons.org/publicdomain")||license.contains("creativecommons.org/licenses/by/")||license.contains("creativecommons.org/licenses/by-sa/");
            if(!allowed){statusBar()->showMessage("Descarga bloqueada: Archive.org no declara licencia CC BY, CC BY-SA o dominio público verificable.",8000);return;}
            const QJsonArray files=root.value("files").toArray();QString filename;
            for(const QJsonValue &v:files){
                const QJsonObject file=v.toObject();const QString name=file.value("name").toString();const QString format=file.value("format").toString().toLower();
                const QString ext=QFileInfo(name).suffix().toLower();
                const bool audio=ext=="mp3"||ext=="wav"||ext=="flac"||ext=="ogg"||format.contains("mp3")||format.contains("flac")||format.contains("ogg vorbis")||format=="wave";
                const QJsonValue sizeValue=file.value("size");
                const double candidateSize=sizeValue.isString()?sizeValue.toString().toDouble():sizeValue.toDouble();
                if(audio&&!name.isEmpty()&&candidateSize>0&&candidateSize<=150.0*1024.0*1024.0&&!name.endsWith("_meta.xml")&&!name.endsWith("_files.xml")){filename=name;break;}
            }
            if(filename.isEmpty()){statusBar()->showMessage("No hay una pista MP3/WAV/FLAC/OGG descargable de tamaño admitido.",6000);return;}
            const QString encoded=QString::fromLatin1(QUrl::toPercentEncoding(filename));
            const QUrl downloadUrl("https://archive.org/download/"+identifier+"/"+encoded);
            QNetworkRequest request(downloadUrl);request.setTransferTimeout(120000);
            auto *downloadReply=archiveNetwork->get(request);
            connect(downloadReply,&QNetworkReply::downloadProgress,this,[this](qint64 received,qint64 total){
                if(total>0)statusBar()->showMessage(QString("Descargando desde Archive.org: %1 / %2 MB").arg(received/1048576.0,0,'f',1).arg(total/1048576.0,0,'f',1),2000);
            });
            connect(downloadReply,&QNetworkReply::finished,this,[this,downloadReply,identifier,filename,license,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
                if(downloadReply->error()!=QNetworkReply::NoError){statusBar()->showMessage("Error de descarga: "+downloadReply->errorString(),6000);downloadReply->deleteLater();return;}
                const QByteArray payload=downloadReply->readAll();downloadReply->deleteLater();
                if(payload.isEmpty()||payload.size()>150LL*1024LL*1024LL){statusBar()->showMessage("Descarga vacía o supera el límite seguro de 150 MB.",6000);return;}
                const QString extension=QFileInfo(filename).suffix().toLower();
                const bool signatureOk =
                    (extension=="mp3" && (payload.startsWith("ID3") ||
                        (payload.size()>1 && static_cast<unsigned char>(payload[0])==0xFF &&
                         (static_cast<unsigned char>(payload[1])&0xE0)==0xE0))) ||
                    (extension=="wav" && payload.size()>12 && payload.startsWith("RIFF") && payload.mid(8,4)=="WAVE") ||
                    (extension=="flac" && payload.startsWith("fLaC")) ||
                    (extension=="ogg" && payload.startsWith("OggS"));
                if(!signatureOk){statusBar()->showMessage("El archivo descargado no coincide con su formato de audio declarado; se ha descartado.",7000);return;}
                const QString directory=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/Music/Descargas_IA";
                QDir().mkpath(directory);
                QString safeName=QFileInfo(filename).fileName();if(safeName.isEmpty())safeName=identifier+".mp3";
                const QString destination=QDir(directory).filePath(safeName);
                QPointer<MainWindow> guard(this);
                QThreadPool::globalInstance()->start([guard,payload,destination,identifier,license,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
                    QSaveFile file(destination);const bool ok=file.open(QIODevice::WriteOnly)&&file.write(payload)==payload.size()&&file.commit();
                    if(!guard)return;
                    QMetaObject::invokeMethod(guard,[guard,ok,destination,identifier,license,addLibraryPath,persistLibrary,syncBrowseRange,refreshSectionFilter,applyLibraryFilter]{
                        if(!guard)return;
                        if(!ok){guard->statusBar()->showMessage("No se pudo guardar la descarga en Descargas_IA.",6000);return;}
                        addLibraryPath(destination,"Descargas_IA");
                        persistLibrary();syncBrowseRange();refreshSectionFilter();applyLibraryFilter();
                        guard->statusBar()->showMessage("Descarga verificada y guardada · "+identifier+" · "+license,8000);
                    },Qt::QueuedConnection);
                });
            });
        });
    });

    syncBrowseRange();
    connect(trackLibrary->model(), &QAbstractItemModel::rowsInserted, this,
            [syncBrowseRange](const QModelIndex &, int, int) { syncBrowseRange(); });
    connect(trackLibrary->model(), &QAbstractItemModel::rowsRemoved, this,
            [syncBrowseRange](const QModelIndex &, int, int) { syncBrowseRange(); });
    connect(trackLibrary, &QListWidget::currentRowChanged, this, [browseDial](int row) {
        if (row < 0) return;
        const QSignalBlocker blocker(browseDial);
        browseDial->setValue(row);
    });
    connect(trackLibrary, &QListWidget::itemDoubleClicked, this, [loadLibraryItem](QListWidgetItem *item) {
        loadLibraryItem(item);
    });

    setWindowState(windowState() | Qt::WindowMaximized);
    connect(masterVolume, &QDial::valueChanged, this, [this](int v){ masterGain = v / 100.0f; updateMix(); });
    connect(crossfader, &QSlider::valueChanged, this, [this](int){ updateMix(); });
    connect(&leftDeck, &Deck::positionChanged, this, [this](qint64 p){ refreshDeck(&leftDeck,leftSeek,leftTime,p); });
    connect(&rightDeck, &Deck::positionChanged, this, [this](qint64 p){ refreshDeck(&rightDeck,rightSeek,rightTime,p); });
    connect(&leftDeck, &Deck::durationChanged, this, [this](qint64 d){ leftSeek->setRange(0, int(qMin<qint64>(d, INT_MAX))); });
    connect(&rightDeck, &Deck::durationChanged, this, [this](qint64 d){ rightSeek->setRange(0, int(qMin<qint64>(d, INT_MAX))); });
    if (leftWaveform) connect(leftWaveform, &WaveformWidget::seekRequested,
                             this, [this](qint64 position) { leftDeck.seek(position); });
    if (rightWaveform) connect(rightWaveform, &WaveformWidget::seekRequested,
                               this, [this](qint64 position) { rightDeck.seek(position); });
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshMidiDevices);
    connect(midiDevices, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0) return;
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.setValue("midi/selectedInputName", midiDevices->itemText(index));
        if (!midi.openInput(index))
            midiActivity->setText("No se pudo abrir " + midiDevices->itemText(index) + ": " + midi.lastError());
    });
    connect(&midi, &MidiManager::inputOpened, this, [this](const QString &name) {
        midiActivity->setText("ENTRADA MIDI ABIERTA: " + name +
            " · perfil provisional cargado; pulsa controles y comprueba el monitor de eventos.");
        statusBar()->showMessage("Entrada MIDI conectada: " + name);
    });
    connect(&midi, &MidiManager::inputError, this, [this](const QString &message) {
        midiActivity->setText("Error MIDI: " + message);
    });
    connect(&midi, &MidiManager::midiMessage, this, &MainWindow::handleMidiMessage);
    auto *positionTimer = new QTimer(this);
    connect(positionTimer, &QTimer::timeout, this, [this, multiTrackA, multiTrackB, multiTimeA, multiTimeB, railTrackA, railTrackB, railTimeA, railTimeB, recordingButton, recordingTime, recordIndicator] {
        static QElapsedTimer recordingClock;
        static bool recordingWasActive = false;
        static qint64 lastRecordingSeconds = 0;
        static bool recordingFailureWasPresent = false;
        static bool recordingDropWarningWasPresent = false;
        static bool recordingLimitWarningWasPresent = false;
        const bool recordingNow = engine.isRecording();
        // The record key LED follows the engine state, not the last mouse click.
        recordingButton->setChecked(recordingNow);
        const bool recordingFailureNow = engine.recordingFailed();
        const auto droppedRecordingFrames = engine.recordingDroppedFrames();
        const bool recordingLimitNow = engine.recordingLimitReached();
        if (recordingNow && !recordingWasActive) {
            recordingClock.start();
            lastRecordingSeconds = 0;
            recordingDropWarningWasPresent = false;
            recordingLimitWarningWasPresent = false;
            statusBar()->showMessage("GRABANDO SESIÓN · WAV estéreo 48 kHz / 16 bits", 3000);
        } else if (!recordingNow && recordingWasActive) {
            lastRecordingSeconds = recordingClock.elapsed() / 1000;
            if (!recordingFailureNow)
                statusBar()->showMessage("Grabación WAV finalizada y guardada.", 6000);
        }
        const qint64 shownSeconds = recordingNow ? recordingClock.elapsed() / 1000 : lastRecordingSeconds;
        recordingTime->setText(QString("%1:%2:%3")
            .arg(shownSeconds / 3600, 2, 10, QLatin1Char('0'))
            .arg((shownSeconds / 60) % 60, 2, 10, QLatin1Char('0'))
            .arg(shownSeconds % 60, 2, 10, QLatin1Char('0')));
        if (recordingNow) {
            recordingButton->setText("DETENER");
            recordingButton->setStyleSheet("QPushButton{background:#8d303b;color:#fff;border:1px solid #ed7882;border-radius:4px;font-size:9px;font-weight:900;padding:3px 7px;} QPushButton:hover{background:#a83b48;}");
            recordIndicator->setStyleSheet("color:#ff5968;font-size:12px;border:0;background:transparent;");
        } else {
            // Keep the final elapsed time visible after stopping the session.
            recordingButton->setText("GRABAR");
            recordingButton->setStyleSheet("QPushButton{background:#292f43;color:#edf0fa;border:1px solid #59647b;border-radius:4px;font-size:9px;font-weight:900;padding:3px 7px;} QPushButton:hover{background:#39435b;}");
            recordIndicator->setStyleSheet("color:#788399;font-size:12px;border:0;background:transparent;");
        }
        if (droppedRecordingFrames > 0 && !recordingDropWarningWasPresent) {
            statusBar()->showMessage("ADVERTENCIA: se han perdido muestras de audio en la grabación. La sesión puede tener cortes.", 12000);
            recordingDropWarningWasPresent = true;
        }
        if (recordingLimitNow && !recordingLimitWarningWasPresent) {
            statusBar()->showMessage("LÍMITE WAV alcanzado: la grabación se ha detenido y guardado correctamente.", 12000);
            recordingLimitWarningWasPresent = true;
        }
        if (!recordingNow && recordingFailureNow && !recordingFailureWasPresent) {
            statusBar()->showMessage("ERROR: no se pudo completar la grabación WAV. Comprueba la ruta y el espacio disponible.", 10000);
        }
        recordingWasActive = recordingNow;
        recordingFailureWasPresent = recordingFailureNow;
        leftDeck.updateLoop();
        rightDeck.updateLoop();
        const qint64 leftPosition = leftDeck.position();
        const qint64 rightPosition = rightDeck.position();
        refreshDeck(&leftDeck, leftSeek, leftTime, leftPosition);
        refreshDeck(&rightDeck, rightSeek, rightTime, rightPosition);
        multiTrackA->setText(leftDeck.isLoaded() ? leftTrack->text() : "SIN CANCIÓN CARGADA");
        multiTrackB->setText(rightDeck.isLoaded() ? rightTrack->text() : "SIN CANCIÓN CARGADA");
        const auto formatMultiTime = [](Deck *deck) {
            const auto fmt = [](qint64 ms) {
                const qint64 sec = qMax<qint64>(0, ms / 1000);
                return QString("%1:%2").arg(sec / 60, 2, 10, QLatin1Char('0')).arg(sec % 60, 2, 10, QLatin1Char('0'));
            };
            return QString("%1 / %2").arg(fmt(deck->position()), fmt(deck->duration()));
        };
        multiTimeA->setText(formatMultiTime(&leftDeck) + (leftDeck.loopActive() ? "  ·  BUCLE ACTIVO" : "  ·  SIN BUCLE"));
        multiTimeB->setText(formatMultiTime(&rightDeck) + (rightDeck.loopActive() ? "  ·  BUCLE ACTIVO" : "  ·  SIN BUCLE"));
        railTrackA->setText(leftDeck.isLoaded() ? leftTrack->text() : "SIN CANCIÓN CARGADA");
        railTrackB->setText(rightDeck.isLoaded() ? rightTrack->text() : "SIN CANCIÓN CARGADA");
        railTimeA->setText(formatMultiTime(&leftDeck));
        railTimeB->setText(formatMultiTime(&rightDeck));
        if (leftWaveform) leftWaveform->setPosition(leftPosition, leftDeck.duration());
        if (rightWaveform) rightWaveform->setPosition(rightPosition, rightDeck.duration());
        // Fast attack and smooth release keep the real signal readable without flicker.
        static float vuA = 0.0f;
        static float vuB = 0.0f;
        static float vuMaster = 0.0f;
        const float peakA = qBound(0.0f, engine.deckPeak(0), 1.0f);
        const float peakB = qBound(0.0f, engine.deckPeak(1), 1.0f);
        const float peakMaster = qBound(0.0f, engine.masterPeak(), 1.0f);
        vuA = peakA >= vuA ? peakA : vuA * 0.78f;
        vuB = peakB >= vuB ? peakB : vuB * 0.78f;
        vuMaster = peakMaster >= vuMaster ? peakMaster : vuMaster * 0.78f;
        if (leftMeter) leftMeter->setValue(qBound(0, int(vuA * 1000.0f), 1000));
        if (rightMeter) rightMeter->setValue(qBound(0, int(vuB * 1000.0f), 1000));
        if (masterMeter) masterMeter->setValue(qBound(0, int(vuMaster * 1000.0f), 1000));
        const qint64 leftDuration = leftDeck.duration();
        const qint64 rightDuration = rightDeck.duration();
        if (leftSeek->maximum() != leftDuration) leftSeek->setRange(0, int(qMin<qint64>(leftDuration, INT_MAX)));
        if (rightSeek->maximum() != rightDuration) rightSeek->setRange(0, int(qMin<qint64>(rightDuration, INT_MAX)));
    });
    positionTimer->start(40);
    QSettings settings("ARECSON", "DJ STUDIO");
    const QStringList actionKeys = {"PLAY_A","CUE_A","PLAY_B","CUE_B","CUE_MONITOR_A","CUE_MONITOR_B","SYNC_A","SYNC_B","PAD_MODE_A","PAD_MODE_B","CROSSFADER","VOLUME_A","VOLUME_B","PITCH_A","PITCH_B","JOG_A","JOG_B","JOG_TOUCH_A","JOG_TOUCH_B","HOTCUE_A1","HOTCUE_A2","HOTCUE_A3","HOTCUE_A4","HOTCUE_B1","HOTCUE_B2","HOTCUE_B3","HOTCUE_B4","LEVEL_A","LEVEL_B","LOW_A","HIGH_A","FILTER_A","LOW_B","HIGH_B","FILTER_B","MASTER","CUE_MIX","CUE_VOLUME"};
    for (const QString &key : actionKeys) midiMap.insert(key, settings.value("midi/" + key).toString());

    // One-time cleanup of the guessed Party Mix profile shipped by earlier
    // development builds. Remove only entries that still exactly match those
    // guessed values; keep any different user-learned assignments untouched.
    const QPair<QString, QString> legacyGuesses[] = {
        {"PLAY_A","144:0"},{"PLAY_B","145:0"},{"CUE_A","144:1"},{"CUE_B","145:1"},
        {"JOG_A","176:6"},{"JOG_B","177:6"},{"JOG_TOUCH_A","144:6"},{"JOG_TOUCH_B","145:6"},
        {"CROSSFADER","191:8"},{"PITCH_A","176:9"},{"PITCH_B","177:9"},{"MASTER","191:10"},
        {"VOLUME_A","176:28"},{"VOLUME_B","177:28"},
        {"LEVEL_A","176:23"},{"LEVEL_B","177:23"},{"HIGH_A","176:24"},{"HIGH_B","177:24"},
        {"LOW_A","176:25"},{"LOW_B","177:25"},
        {"HOTCUE_A1","148:20"},{"HOTCUE_A2","148:21"},{"HOTCUE_A3","148:22"},{"HOTCUE_A4","148:23"},
        {"HOTCUE_B1","149:20"},{"HOTCUE_B2","149:21"},{"HOTCUE_B3","149:22"},{"HOTCUE_B4","149:23"}
    };
    bool removedLegacyGuess = false;
    for (const auto &guess : legacyGuesses) {
        const QString key = "midi/" + guess.first;
        if (settings.value(key).toString() == guess.second) {
            settings.remove(key);
            midiMap.remove(guess.first);
            removedLegacyGuess = true;
        }
    }
    if (removedLegacyGuess) {
        settings.sync();
        if (midiActivity)
            midiActivity->setText("MAPEO MIDI ANTIGUO ELIMINADO · APRENDE LOS CONTROLES REALES");
    }

    // Do not install guessed MIDI addresses for Party Mix Live. Community
    // maps for Party Mix MKII and Live revisions are not interchangeable, and
    // incorrect defaults make the controller appear connected while controls
    // trigger the wrong actions. Preserve learned mappings; remove only the
    // exact guessed values shipped by earlier builds.
    if (settings.value("midi/partyMixLiveProfileVersion", 0).toInt() < 2) {
        const QPair<QString, QString> oldDefaults[] = {
            {"PLAY_A","144:0"},{"PLAY_B","145:0"},
            {"CUE_A","144:1"},{"CUE_B","145:1"},
            {"SYNC_A","144:2"},{"SYNC_B","145:2"},
            {"JOG_TOUCH_A","144:6"},{"JOG_TOUCH_B","145:6"},
            {"JOG_A","176:6"},{"JOG_B","177:6"},
            {"PITCH_A","176:9"},{"PITCH_B","177:9"},
            {"VOLUME_A","176:28"},{"VOLUME_B","177:28"},
            {"CROSSFADER","191:8"},{"MASTER","191:10"},
            {"CUE_VOLUME","191:12"},{"CUE_MIX","191:13"},
            {"LEVEL_A","176:23"},{"LEVEL_B","177:23"},
            {"HIGH_A","176:24"},{"HIGH_B","177:24"},
            {"LOW_A","176:25"},{"LOW_B","177:25"},
            {"FILTER_A","176:26"},{"FILTER_B","177:26"},
            {"CUE_MONITOR_A","144:27"},{"CUE_MONITOR_B","145:27"},
            {"HOTCUE_A1","148:20"},{"HOTCUE_A2","148:21"},
            {"HOTCUE_A3","148:22"},{"HOTCUE_A4","148:23"},
            {"HOTCUE_B1","149:20"},{"HOTCUE_B2","149:21"},
            {"HOTCUE_B3","149:22"},{"HOTCUE_B4","149:23"}
        };
        for (const auto &entry : oldDefaults) {
            const QString settingKey = "midi/" + entry.first;
            if (settings.value(settingKey).toString() == entry.second) {
                settings.remove(settingKey);
                midiMap.remove(entry.first);
            }
        }
        settings.setValue("midi/partyMixLiveProfileVersion", 2);
        settings.sync();
        if (midiActivity)
            midiActivity->setText("PERFIL MIDI CORREGIDO · aprende cada control de tu Party Mix Live");
    }

    // Do not seed any Party Mix Live note/CC numbers from community or MKII
    // mappings. Keep the hardware connection automatic, but require MIDI Learn
    // or a verified physical capture before assigning control addresses.
    // The JSON mapping resource is reference-only and is never auto-applied.

    refreshAudioDevices();
    refreshMidiDevices();

    // Poll MIDI port names without closing active handles. Rebuild and reopen
    // the selected controller only when the operating system reports a change.
    auto *deviceHotplugTimer = new QTimer(this);
    connect(deviceHotplugTimer, &QTimer::timeout, this, [this] {
        if (midi.checkForDeviceChanges())
            refreshMidiDevices();

        QStringList currentAudioNames;
        for (const auto &device : engine.outputDevices())
            currentAudioNames << QString::fromStdString(device.name);
        if (currentAudioNames != knownAudioOutputNames)
            refreshAudioDevices();
    });
    deviceHotplugTimer->start(1500);

    updateMix();
    statusBar()->showMessage(engine.hasIndependentCueOutput()
        ? "Listo — salida de 4 canales detectada. Selecciona la Numark como salida de audio del sistema para la preescucha."
        : "Listo — solo salida estéreo. La preescucha necesita un dispositivo USB de 4 canales; selecciona la Numark como salida del sistema.");

    // Keep the full controller visible on startup. The branded welcome remains
    // available on demand from the top menu instead of covering the decks.
    auto *welcomeAction = menuBar()->addAction("BIENVENIDA");
    connect(welcomeAction, &QAction::triggered, this, [this] {
        QDialog welcome(this);
        welcome.setWindowTitle("Bienvenido a ARECSON DJ STUDIO PRO");
        welcome.setModal(true);
        welcome.setFixedSize(540, 430);
        welcome.setWindowFlags(Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint);
        welcome.setStyleSheet(
            "QDialog{background:#0b0e16;color:#f2efff;border:1px solid #554b79;}"
            "QLabel#brand{color:#f5f1ff;font-size:27px;font-weight:900;letter-spacing:1px;}"
            "QLabel#edition{color:#ffb18f;font-size:12px;font-weight:900;letter-spacing:3px;}"
            "QLabel#intro{color:#c3c9d9;font-size:13px;}"
            "QLabel#feature{color:#e4e0f5;font-size:12px;padding:4px 0;}"
            "QPushButton{background:#6955a3;color:white;border:1px solid #a99bff;"
            "border-radius:8px;padding:13px 22px;font-size:13px;font-weight:900;}"
            "QPushButton:hover{background:#806bc0;}"
        );
        auto *layout = new QVBoxLayout(&welcome);
        layout->setContentsMargins(34, 30, 34, 28);
        layout->setSpacing(13);
        auto *edition = new QLabel("EDICIÓN PROFESIONAL · PRO");
        edition->setObjectName("edition");
        edition->setAlignment(Qt::AlignCenter);
        layout->addWidget(edition);
        auto *welcomeLogo = new QLabel;
        QPixmap welcomeSource(":/branding/arecson-logo.jpg");
        if (!welcomeSource.isNull()) {
            const QPixmap logoCrop = welcomeSource.copy(0, 320, welcomeSource.width(), 380);
            welcomeLogo->setPixmap(logoCrop.scaled(330, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
        welcomeLogo->setAlignment(Qt::AlignCenter);
        layout->addWidget(welcomeLogo);
        auto *intro = new QLabel(
            "Bienvenido a tu estudio de mezcla.\n"
            "Una experiencia DJ diseñada para mezclar, crear y controlar tu música "
            "desde un único entorno.");
        intro->setObjectName("intro");
        intro->setWordWrap(true);
        intro->setAlignment(Qt::AlignCenter);
        layout->addSpacing(5);
        layout->addWidget(intro);
        auto addFeature = [layout](const QString &line) {
            auto *label = new QLabel("◆  " + line);
            label->setObjectName("feature");
            layout->addWidget(label);
        };
        addFeature("Dos decks, mezcla y biblioteca musical integrada.");
        addFeature("Control MIDI y compatibilidad prevista con Numark Party Mix Live.");
        addFeature("Loops, Hot Cues, efectos y herramientas de actuación.");
        addFeature("Edición PRO privada de ARECSON DJ STUDIO.");
        layout->addStretch(1);
        auto *contact = new QLabel(
            "CONTACTO  ·  <a href=\"mailto:arecsondjstudio@gmail.com\">arecsondjstudio@gmail.com</a>");
        contact->setOpenExternalLinks(true);
        contact->setTextFormat(Qt::RichText);
        contact->setAlignment(Qt::AlignCenter);
        contact->setStyleSheet("color:#aeb6ca;font-size:11px;padding:3px;");
        layout->addWidget(contact);
        auto *version = new QLabel("ARECSON DJ STUDIO PRO  ·  Versión en desarrollo");
        version->setStyleSheet("color:#818aa1;font-size:10px;");
        version->setAlignment(Qt::AlignCenter);
        layout->addWidget(version);
        auto *enter = new QPushButton("ENTRAR AL ESTUDIO");
        enter->setCursor(Qt::PointingHandCursor);
        connect(enter, &QPushButton::clicked, &welcome, &QDialog::accept);
        layout->addWidget(enter);
        welcome.adjustSize();
        welcome.move(frameGeometry().center() - welcome.rect().center());
        welcome.exec();
    });
}

void MainWindow::refreshAudioDevices()
{
    const QString previousSelection = audioOutputs->currentIndex() > 0
        ? audioOutputs->currentText().remove(" (predeterminada del sistema)") : QString();
    audioOutputs->blockSignals(true);
    audioOutputs->clear();
    audioOutputs->addItem("Salida predeterminada del sistema");
    const auto devices = engine.outputDevices();
    knownAudioOutputNames.clear();
    int selectedIndex = 0;
    for (const auto &device : devices) {
        const QString name = QString::fromStdString(device.name);
        knownAudioOutputNames << name;
        QString label = name;
        if (device.isDefault) label += " (predeterminada del sistema)";
        audioOutputs->addItem(label);
        if (!previousSelection.isEmpty() && name == previousSelection)
            selectedIndex = audioOutputs->count() - 1;
        else if (previousSelection.isEmpty() &&
                 (name.contains("Party Mix", Qt::CaseInsensitive) ||
                  name.contains("Numark", Qt::CaseInsensitive)))
            selectedIndex = audioOutputs->count() - 1;
    }
    audioOutputs->blockSignals(false);
    audioOutputs->setCurrentIndex(selectedIndex);
    // CI smoke tests run on Windows runners without a physical audio device.
    // Keep the normal desktop path unchanged; skip only device startup when
    // the dedicated diagnostic environment variable is explicitly present.
    if (qEnvironmentVariableIsSet("ARECSON_SKIP_AUDIO_AUTOSTART")) {
        statusBar()->showMessage("Prueba de arranque: inicialización de audio omitida.");
        return;
    }
    const bool ok = engine.start(selectedIndex - 1);
    statusBar()->showMessage(ok
        ? (engine.hasIndependentCueOutput() ? "Audio preparado — salida de 4 canales detectada." : "Audio preparado — salida estéreo. Para CUE en auriculares necesitas un dispositivo de 4 canales.")
        : "No se pudo abrir ninguna salida de audio.");
}

void MainWindow::refreshMidiDevices()
{
    midi.refresh();

    // Refresh MIDI feedback ports independently from controller input.
    midiOutputDevices->blockSignals(true);
    midiOutputDevices->clear();
    const QStringList outputPorts = midi.availableOutputs();
    midiOutputDevices->addItems(outputPorts);
    QSettings midiSettings("ARECSON", "DJ STUDIO");
    const QString savedOutputName = midiSettings.value("midi/selectedOutputName").toString();
    int preferredOutput = savedOutputName.isEmpty() ? -1 : outputPorts.indexOf(savedOutputName);
    for (int i = 0; preferredOutput < 0 && i < outputPorts.size(); ++i) {
        const QString candidate = outputPorts.at(i);
        if (candidate.contains("Party Mix", Qt::CaseInsensitive) ||
            candidate.contains("Numark", Qt::CaseInsensitive)) {
            preferredOutput = i;
            break;
        }
    }
    if (preferredOutput < 0 && outputPorts.size() == 1) preferredOutput = 0;
    midiOutputDevices->setCurrentIndex(preferredOutput);
    midiOutputDevices->blockSignals(false);
    if (preferredOutput >= 0) {
        midiSettings.setValue("midi/selectedOutputName", outputPorts.at(preferredOutput));
        if (!midi.openOutput(preferredOutput))
            midiActivity->setText("No se pudo abrir la salida MIDI: " + midi.lastError());
    }

    midiDevices->blockSignals(true);
    midiDevices->clear();
    const QStringList devices = midi.availableInputs();
    midiDevices->addItems(devices);
    if (devices.isEmpty()) {
        midiDevices->addItem("No se detecta entrada MIDI");
        midiActivity->setText(midi.isAvailable()
            ? "No hay entradas MIDI disponibles. Comprueba el USB de la Numark."
            : "El backend MIDI no está disponible en esta compilación.");
        midiDevices->blockSignals(false);
        return;
    }

    // Prefer the named Party Mix/Numark input. If Windows/Linux exposes
    // only one generic MIDI port, opening it is unambiguous. With multiple
    // unnamed ports, never connect an arbitrary device silently: that can
    // leave the real controller selected in the OS but ignored by the app.
    const QString savedInputName = midiSettings.value("midi/selectedInputName").toString();
    int preferredIndex = savedInputName.isEmpty() ? -1 : devices.indexOf(savedInputName);
    for (int i = 0; preferredIndex < 0 && i < devices.size(); ++i) {
        const QString candidate = devices.at(i);
        if (candidate.contains("Party Mix", Qt::CaseInsensitive) ||
            candidate.contains("Numark", Qt::CaseInsensitive)) {
            preferredIndex = i;
            break;
        }
    }
    if (preferredIndex < 0 && devices.size() == 1)
        preferredIndex = 0;
    if (preferredIndex >= 0)
        midiSettings.setValue("midi/selectedInputName", devices.at(preferredIndex));

    midiDevices->setCurrentIndex(preferredIndex);
    midiDevices->blockSignals(false);

    if (preferredIndex < 0) {
        midiActivity->setText(
            "Hay varias entradas MIDI. Selecciona la Numark Party Mix Live en la lista.");
        return;
    }

    // Never auto-install the old MK2/II community map on a Party Mix Live.
    // Hardware revisions can emit different MIDI addresses; only user-learned
    // assignments are safe until the exact controller has been measured.
    const QString selectedPort = devices.at(preferredIndex);
    const bool partyMixLive = selectedPort.contains("Party Mix Live", Qt::CaseInsensitive) ||
                              selectedPort.contains("Party Mix II", Qt::CaseInsensitive);
    if (partyMixLive && midiSettings.value("midi/partyMixLiveCommunityMapVersion", 0).toInt() < 2) {
        midiSettings.setValue("midi/partyMixLiveCommunityMapVersion", 2);
        midiSettings.sync();
        midiActivity->setText("PARTY MIX LIVE DETECTADA · perfil automático desactivado; usa APRENDER MIDI para verificar cada control.");
    }

    if (!midi.openInput(preferredIndex)) {
        midiActivity->setText("No se pudo abrir " + devices.at(preferredIndex) +
                              ": " + midi.lastError());
    }
}

QWidget *MainWindow::buildDeck(const QString &name, Deck *deck, QLabel **trackLabel,
                               QSlider **volume, QSlider **seek, QLabel **timeLabel)
{
    auto *box = new QGroupBox(name == "DECK A" ? "PLATO A  /  DECK IZQUIERDO" : "PLATO B  /  DECK DERECHO");
    box->setObjectName(name == "DECK A" ? "deckA" : "deckB");
    // The two decks are zones on one continuous physical face, not separate
    // software cards. The outer controller shell owns the only perimeter.
    box->setTitle(QString());
    box->setStyleSheet(QString("QGroupBox#%1{background:transparent;border:0;margin:0;padding:0;}")
                       .arg(box->objectName()));
    // Width is governed by the complete controller shell, not a standalone deck card.
    box->setMinimumWidth(0);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(5, 6, 5, 5);
    v->setSpacing(4);
    auto *deckTopBar = new QHBoxLayout;
    auto *deckIdentity = new QLabel(name == "DECK A" ? "A  /  REPRODUCTOR" : "B  /  REPRODUCTOR");
    deckIdentity->setStyleSheet("font-size:10px;font-weight:800;color:#c3b9ff;letter-spacing:1px");
    auto *bpmDisplay = new QLabel("BPM  —  |  ANÁLISIS PENDIENTE");
    bpmDisplay->setStyleSheet("font-size:10px;font-weight:800;color:#ffb18f;background:#0b0e16;border:1px solid #343b52;border-radius:5px;padding:5px 8px;");
    bpmDisplay->setToolTip("BPM estimado automáticamente a partir de transitorios de audio.");
    auto *bpmPoll = new QTimer(this);
    bpmPoll->setInterval(250);
    auto bpmPollCount = std::make_shared<int>(0);
    connect(deck, &Deck::trackLoaded, this, [bpmPoll, bpmPollCount] {
        *bpmPollCount = 0;
        bpmPoll->start();
    });
    connect(bpmPoll, &QTimer::timeout, this, [this, deck, bpmDisplay, bpmPoll, bpmPollCount, name] {
        const float tempo = deck->bpm();
        if (tempo >= 60.0f && tempo <= 200.0f) {
            bpmDisplay->setText(QString("BPM  %1").arg(tempo, 0, 'f', 1));
            bpmDisplay->setToolTip("Estimación automática de tempo mediante análisis de transitorios; puede requerir ajuste manual.");
            statusBar()->showMessage(QString("%1 · BPM estimado: %2")
                .arg(name).arg(tempo, 0, 'f', 1), 4500);
            bpmPoll->stop();
        } else if (++(*bpmPollCount) >= 400) {
            bpmDisplay->setText("BPM  —");
            bpmPoll->stop();
        }
    });
    auto *quickLoad = new QPushButton("CARGAR PISTA");
    quickLoad->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    quickLoad->setIconSize(QSize(17,17));
    quickLoad->setObjectName("load");
    quickLoad->setToolTip("Cargar una canción en este deck (MP3, WAV, FLAC, OGG, M4A o AAC)");
    deckTopBar->addWidget(deckIdentity);
    deckTopBar->addStretch(1);
    deckTopBar->addWidget(bpmDisplay);
    deckTopBar->addWidget(quickLoad);
    // These are software display widgets, not printed controls on the physical decal.
    // Keep their objects and signal wiring alive for the information panel, but
    // do not let them distort the dimensions of the controller surface.
    deckIdentity->hide();
    bpmDisplay->hide();
    quickLoad->hide();
    v->addLayout(deckTopBar);
    *trackLabel = new QLabel("Suelta una canción aquí o pulsa ABRIR");
    (*trackLabel)->setObjectName("track");
    (*trackLabel)->setMinimumHeight(34);
    (*trackLabel)->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    (*trackLabel)->setMargin(8);
    (*trackLabel)->setToolTip("Nombre de la canción cargada en este deck");
    (*trackLabel)->setWordWrap(true);
    (*trackLabel)->hide();
    v->addWidget(*trackLabel);
    auto *waveform = new WaveformWidget;
    waveform->setMinimumHeight(66);
    waveform->setMaximumHeight(78);
    waveform->hide();
    v->addWidget(waveform);
    if (deck == &leftDeck) leftWaveform = waveform; else rightWaveform = waveform;
    const int analyzerDeck = deck == &leftDeck ? 0 : 1;
    auto *frequencyLines = new FrequencyLinesWidget([this, analyzerDeck](int band) {
        return engine.frequencyLevel(analyzerDeck, band);
    });
    frequencyLines->setToolTip("Analizador de frecuencias en directo: 55 Hz – 7 kHz");
    frequencyLines->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    frequencyLines->hide();
    v->addWidget(frequencyLines);

    // Platter zone: dominant centered jog, kept completely free of labels.
    // Transport controls occupy their own horizontal bank below the platter.
    auto *jog = new JogPlatterWidget;
    jog->setObjectName(deck == &leftDeck ? "jogPlatterA" : "jogPlatterB");
    if (deck == &leftDeck) leftJogWidget = jog; else rightJogWidget = jog;
    // The platter is placed beside its physical performance controls below,
    // rather than floating alone above them. The decks receive the width
    // reclaimed from the compact centre mixer, allowing larger jog wheels.

    // The hardware has no printed TRANSPORTE heading here; keep the
    // physical-style buttons visually grouped without an extra software label.
    auto *transportRow = new QHBoxLayout;
    transportRow->setSpacing(7);
    auto *play = new QPushButton("PLAY/PAUSE"); play->setObjectName("play"); play->setMinimumHeight(32); play->setCheckable(true); play->setIcon(style()->standardIcon(QStyle::SP_MediaPlay)); play->setIconSize(QSize(19,19));
    play->setIcon(QIcon());
    play->setStyleSheet("QPushButton{background:#17372f;color:#a6f5d2;border:1px solid #3caa82;border-radius:6px;padding:4px 5px;font-size:8px;font-weight:900;letter-spacing:.4px;} QPushButton:checked{background:#1d9a6d;color:#071b13;border:2px solid #8affc7;} QPushButton:hover{border-color:#8affc7;} QPushButton:pressed{background:#0d5940;}");
    auto *pause = new QPushButton("PAUSA"); pause->setIcon(style()->standardIcon(QStyle::SP_MediaPause)); pause->setIconSize(QSize(17,17));
    auto *cue = new QPushButton("CUE AURICULARES");
    cue->setObjectName(deck == &leftDeck ? "physicalCueMonitorA" : "physicalCueMonitorB");
    cue->setCheckable(true);
    cue->setIcon(style()->standardIcon(QStyle::SP_MediaSeekBackward));
    cue->setIconSize(QSize(17,17));
    cue->setToolTip("Activa o desactiva la preescucha de este deck en auriculares");
    cue->setStyleSheet("QPushButton{background:#241522;color:#ff8cbd;border:1px solid #8e3b68;border-radius:5px;font-weight:900;} QPushButton:checked{background:#ed4b91;color:#190711;border:2px solid #ffb5d5;} QPushButton:pressed{background:#f0448a;color:#180711;}");
    auto *returnCue = new QPushButton("CUE");
    returnCue->setObjectName("physicalCueReturn");
    returnCue->setStyleSheet("QPushButton{background:#182d42;color:#9bdcff;border:1px solid #3c83ad;border-radius:6px;padding:4px 5px;font-size:9px;font-weight:900;letter-spacing:1px;} QPushButton:hover{background:#214666;border-color:#8adfff;} QPushButton:pressed{background:#0d2438;}");
    returnCue->setToolTip("Detiene el deck y vuelve al punto CUE guardado");
    auto *sync = new QPushButton("SYNC");
    sync->setObjectName("physicalSync");
    sync->setEnabled(true);
    sync->setToolTip("SYNC: iguala el tempo y alinea la fase de los golpes detectados con el otro deck.");
    sync->setMinimumSize(66, 48);
    sync->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sync->setStyleSheet("QPushButton{background:#20283a;color:#d9e3f5;border:1px solid #586783;border-radius:6px;padding:4px 5px;font-size:9px;font-weight:900;letter-spacing:1px;} QPushButton:hover{background:#303e58;border-color:#9bb4dc;} QPushButton:pressed{background:#151d2b;} QPushButton:disabled{color:#667085;border-color:#343d4d;}");
    auto *stop = new QPushButton("DETENER"); stop->setIcon(style()->standardIcon(QStyle::SP_MediaStop)); stop->setIconSize(QSize(17,17));
    auto *cueSet = new QPushButton("FIJAR CUE");
    cueSet->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    cueSet->setIconSize(QSize(15,15));
    // Match the three physical transport buttons; SYNC analyzes and matches both decks.
    auto *physicalTransport = new QHBoxLayout;
    physicalTransport->setSpacing(7);
    // Keep the three physical transport keys compact instead of stretching
    // them across the full deck width. Their spacing mirrors real hardware keys.
    const QList<QPushButton*> transportOrder{sync, returnCue, play};
    for (auto *control : transportOrder) {
        control->setFixedSize(72, 34);
        control->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        physicalTransport->addWidget(control, 0, Qt::AlignHCenter);
    }
    physicalTransport->addStretch(1);
    physicalTransport->insertStretch(0, 1);
    cueSet->setText("SET CUE");
    // Software-only transport shortcuts are retained for their signal wiring,
    // but hidden from the physical decal: the hardware has no separate PAUSE,
    // STOP, SET CUE or headphone-monitor button in this deck position.
    for (auto *control : {pause, cueSet, cue, stop}) {
        control->setMinimumWidth(0);
        control->setMinimumHeight(26);
        control->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        control->hide();
        transportRow->addWidget(control, 1);
    }
    jog->setTouchCallback([this, deck](bool touched) {
        if (!touched) deck->setJogRate(0.0f);
        deck->setJogTouch(touched);
        if (controllerShell) {
            const char *key = deck == &leftDeck ? "jogTouchedA" : "jogTouchedB";
            controllerShell->setProperty(key, touched);
            controllerShell->update();
        }
    });
    jog->setMoveCallback([deck](float rate) { deck->setJogRate(rate); });

    connect(quickLoad, &QPushButton::clicked, this, [this,deck,waveform]() { loadTrackIntoDeck(deck, waveform); });
    connect(deck, &Deck::trackLoaded, *trackLabel, &QLabel::setText);
    // The physical green key is PLAY/PAUSE on the Party Mix Live.
    // Its checked state follows the real deck playback state below.
    connect(play, &QPushButton::clicked, deck, [deck](bool checked) {
        if (checked) deck->play();
        else deck->pause();
    });
    connect(pause,&QPushButton::clicked,deck,&Deck::pause);
    connect(cue,&QPushButton::toggled,deck,[deck](bool enabled){ deck->setCueMonitor(enabled); });
    connect(returnCue,&QPushButton::clicked,deck,&Deck::returnToCue);
    connect(sync, &QPushButton::clicked, this, [this, deck] {
        Deck *reference = deck == &leftDeck ? &rightDeck : &leftDeck;
        if (!deck->isLoaded() || !reference->isLoaded()) {
            statusBar()->showMessage("SYNC: carga una pista en ambos decks.", 4000);
            return;
        }
        const double referenceBpm = reference->bpm();
        const double targetBpm = deck->bpm();
        if (referenceBpm < 60.0 || referenceBpm > 200.0 ||
            targetBpm < 60.0 || targetBpm > 200.0) {
            statusBar()->showMessage("SYNC: espera a que termine el análisis BPM de ambas pistas.", 5000);
            return;
        }
        const double referenceOffset = reference->beatOffsetMs();
        const double targetOffset = deck->beatOffsetMs();
        if (referenceOffset < 0.0 || targetOffset < 0.0) {
            statusBar()->showMessage("SYNC: espera a que termine el análisis de tempo y fase de ambas pistas.", 5500);
            return;
        }
        const double referenceTempo = referenceBpm * (1.0 + reference->pitch() / 100.0);
        const double requiredPitch = (referenceTempo / targetBpm - 1.0) * 100.0;
        if (requiredPitch < -8.0 || requiredPitch > 8.0) {
            statusBar()->showMessage("SYNC: diferencia superior al rango de pitch ±8%. Ajusta el pitch manualmente.", 5500);
            return;
        }
        // Beat phase is measured in each track's media timeline. Pitch changes
        // the wall-clock tempo, but it does not change where beats sit in the
        // decoded source file; using referenceTempo here would skew phase whenever
        // the reference deck already has pitch applied.
        const double referenceBeatMs = 60000.0 / referenceBpm;
        const double targetBeatMs = 60000.0 / targetBpm;
        const double referencePosition = std::max(0.0, static_cast<double>(reference->position()));
        const double targetPosition = std::max(0.0, static_cast<double>(deck->position()));
        double referencePhaseMs = std::fmod(referencePosition - referenceOffset, referenceBeatMs);
        if (referencePhaseMs < 0.0) referencePhaseMs += referenceBeatMs;
        const double referencePhase = referencePhaseMs / referenceBeatMs;
        const double targetBeatNumber = std::round(
            (targetPosition - targetOffset) / targetBeatMs - referencePhase);
        const double alignedMediaPosition = targetOffset +
            (targetBeatNumber + referencePhase) * targetBeatMs;
        const qint64 alignedPosition = qBound<qint64>(
            0, qRound64(alignedMediaPosition), deck->duration());
        // Pitch faders use hundredths of a percent so SYNC is not rounded
        // to whole percentages when the target tempo needs a fine correction.
        QSlider *pitchControl = deck == &leftDeck ? leftPitch : rightPitch;
        if (pitchControl) pitchControl->setValue(qRound(requiredPitch * 100.0));
        deck->setPitch(static_cast<float>(requiredPitch));
        deck->seek(alignedPosition);
        statusBar()->showMessage(QString("SYNC aplicado · %1 → %2 BPM · pitch %3% · fase detectada")
            .arg(targetBpm, 0, 'f', 1).arg(referenceTempo, 0, 'f', 1)
            .arg(requiredPitch, 0, 'f', 1), 5500);
    });
    midiButtons.insert(deck == &leftDeck ? "SYNC_A" : "SYNC_B", sync);
    midiButtons.insert(deck == &leftDeck ? "PLAY_A" : "PLAY_B", play);
    // The lower transport CUE key returns to the stored cue point. The
    // separate mixer PFL key controls headphone monitoring.
    midiButtons.insert(deck == &leftDeck ? "CUE_A" : "CUE_B", returnCue);
    midiButtons.insert(deck == &leftDeck ? "CUE_MONITOR_A" : "CUE_MONITOR_B", cue);
    connect(returnCue, &QPushButton::pressed, this, [deck, play] {
        if (!play->isChecked()) {
            deck->setCue();
            deck->setCueMonitor(true);
        }
    });
    connect(returnCue, &QPushButton::released, deck, [deck] {
        deck->setCueMonitor(false);
    });
    connect(returnCue, &QPushButton::clicked, this, [deck, play] {
        if (play->isChecked()) deck->returnToCue();
    });
    connect(stop,&QPushButton::clicked,deck,&Deck::stop);
    // Keep the software transport indicator synchronized with playback,
    // regardless of whether PLAY/PAUSE came from mouse or physical MIDI.
    connect(deck, &Deck::playbackChanged, play, [play, jog](bool playing) {
        // Keep the hardware-style PLAY key compact; playback state is shown
        // by its checked LED treatment rather than changing the button width.
        play->setChecked(playing);
        play->setText("▶  PLAY");
        jog->setPlaying(playing);
    });
    connect(cueSet,&QPushButton::clicked,deck,&Deck::setCue);

    *seek = new QSlider(Qt::Horizontal);
    (*seek)->setRange(0,0);
    (*seek)->hide();
    v->addWidget(*seek);
    *timeLabel = new QLabel("00:00 / 00:00");
    (*timeLabel)->hide();
    v->addWidget(*timeLabel);
    v->addLayout(transportRow);
    connect(*seek,&QSlider::sliderMoved,deck,&Deck::seek);

    // Pitch is drawn vertically, matching the long inner-edge pitch fader beside the mixer.
    auto *pitchRow = new QVBoxLayout;
    pitchRow->setSpacing(5);
    auto *pitchCaption = new QLabel("PITCH");
    pitchCaption->hide();
    pitchCaption->setAlignment(Qt::AlignHCenter);
    pitchCaption->setStyleSheet("color:#c3b9ff;font-size:10px;font-weight:900;letter-spacing:1px");
    pitchRow->addWidget(pitchCaption);
    QSlider *pitch = new QSlider(Qt::Vertical);
    pitch->setObjectName("pitchFader");
    pitch->setStyleSheet("QSlider{background:transparent;} QSlider::groove:vertical{background:transparent;border:0;width:12px;} QSlider::handle:vertical{background:transparent;border:0;width:20px;height:24px;margin:0 -4px;}");
    pitch->setRange(-800, 800);
    pitch->setValue(0);
    pitch->setTickPosition(QSlider::TicksBelow);
    pitch->setTickInterval(200);
    pitch->setToolTip("Ajuste de velocidad de reproducción: −8 % a +8 %");
    pitch->setMinimumHeight(150);
    pitch->setTickPosition(QSlider::TicksBothSides);
    pitchRow->addWidget(pitch, 1, Qt::AlignHCenter);
    auto *pitchReset = new QPushButton("0");
    pitchReset->setObjectName(deck == &leftDeck ? "pitchResetA" : "pitchResetB");
    pitchReset->setFixedSize(24, 20);
    pitchReset->setToolTip("Centrar el pitch exactamente en 0 %");
    pitchReset->setCursor(Qt::PointingHandCursor);
    pitchReset->setStyleSheet("QPushButton{background:#183c43;color:#8fffee;border:1px solid #55cbbb;border-radius:5px;font-size:10px;font-weight:900;padding:0;} QPushButton:hover{background:#245d62;color:#ffffff;} QPushButton:pressed{background:#0d252b;}");
    pitchRow->addWidget(pitchReset, 0, Qt::AlignHCenter);
    connect(pitchReset, &QPushButton::clicked, pitch, [pitch] { pitch->setValue(0); });
    auto *pitchValue = new QLabel("0 %");
    pitchValue->setMinimumWidth(42);
    pitchValue->setAlignment(Qt::AlignHCenter);
    pitchValue->setStyleSheet("color:#ffb18f;font-size:10px;font-weight:900");
    pitchRow->addWidget(pitchValue);
    // Numeric pitch readout is software feedback, not a separate printed
    // element on the controller face. Keep its updates wired but hide it.
    pitchValue->hide();
    if (deck == &leftDeck) leftPitch = pitch; else rightPitch = pitch;
    connect(pitch, &QSlider::valueChanged, deck, [deck](int value){ deck->setPitch(value / 100.0f); });
    connect(pitch, &QSlider::valueChanged, pitchValue, [pitchValue](int value) {
        const double percent = value / 100.0;
        pitchValue->setText(QString("%1%2 %").arg(percent > 0 ? "+" : "")
                            .arg(percent, 0, 'f', 2));
    });
    // The hardware has one PAD MODE key with an indicator, not three
    // separate mode buttons. Each press advances the active pad mode.
    auto *padModeRow = new QHBoxLayout;
    padModeRow->setContentsMargins(0, 0, 0, 0);
    padModeRow->setSpacing(3);
    auto *padModeButton = new QPushButton("▦");
    padModeButton->setObjectName("physicalPadMode");
    padModeButton->setCheckable(false);
    // The real control is a small horizontal rectangular key with a four-square
    // symbol; PAD MODE is printed beside it, not inside a tall two-line key.
    padModeButton->setText("▦ PAD MODE");
    padModeButton->setFixedSize(76, 32);
    padModeButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto *padModeLegend = new QLabel("PAD\nMODE");
    padModeLegend->setAlignment(Qt::AlignCenter);
    // Keep the printed legend compact beside the physical mode key; an
    // expanding QLabel was stretching into a long white strip across the deck.
    padModeLegend->setFixedSize(48, 32);
    // The legend is printed on the supplied photo; keep only its invisible hit target.
    padModeLegend->hide();
    padModeLegend->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    padModeLegend->setStyleSheet("QLabel{background:#e8e8e8;color:#292929;font-size:8px;font-weight:700;padding:2px 3px;}");
    padModeRow->addWidget(padModeButton, 0, Qt::AlignVCenter);
    padModeRow->addWidget(padModeLegend, 0, Qt::AlignVCenter);
    // Shared per-deck FX state is also used by the four EFFECT-mode pads.
    auto fxSelected = std::make_shared<int>(0);
    auto fxWet = std::make_shared<float>(0.58f);
    auto fxParameter = std::make_shared<float>(0.5f);
    // Per-deck FX Studio: four selectable DSP effects with wet and character controls.
    // FX4 remains available as a dedicated quick toggle on the right deck.
    {
        auto *fxStudioButton = new QPushButton("FX STUDIO");
        fxStudioButton->setObjectName(deck == &leftDeck ? "fxStudioA" : "fxStudioB");
        fxStudioButton->setFixedSize(66, 32);
        fxStudioButton->setToolTip("Abrir rack de efectos independiente para este deck");
        fxStudioButton->setStyleSheet(
            "QPushButton{background:#242038;color:#d9c8ff;border:1px solid #8068b5;"
            "border-radius:5px;font-size:8px;font-weight:900;padding:2px;}"
            "QPushButton:pressed{background:#8c62d5;color:white;}");
        padModeRow->addWidget(fxStudioButton, 0, Qt::AlignVCenter);
        auto *fx4Button = new QPushButton("FX 4");
        fx4Button->setObjectName("softwareFx4");
        fx4Button->setCheckable(true);
        fx4Button->setFixedSize(34, 30);
        fx4Button->setToolTip("FX 4 · Phaser DSP. Pulsa para activar/desactivar.");
        fx4Button->setStyleSheet(
            "QPushButton{background:#28203c;color:#d9c8ff;border:1px solid #8e73c4;"
            "border-radius:5px;font-size:9px;font-weight:900;padding:2px;}"
            "QPushButton:checked{background:#9c65e5;color:#fff;border:1px solid #f1d8ff;}");
        if (deck == &rightDeck) padModeRow->addWidget(fx4Button, 0, Qt::AlignVCenter);
        connect(fx4Button, &QPushButton::toggled, deck, [deck, fxSelected, fxWet, fxParameter](bool enabled) {
            if (enabled) { *fxSelected = 4; deck->setFx(4, *fxWet, *fxParameter); }
            else { *fxSelected = 0; deck->setFx(0, 0.0f, *fxParameter); }
        });
        connect(fxStudioButton, &QPushButton::clicked, this, [this, deck, fxSelected, fxWet, fxParameter, fx4Button] {
            QDialog dialog(this);
            dialog.setWindowTitle("ARECSON FX STUDIO");
            dialog.setMinimumWidth(390);
            auto *layout = new QVBoxLayout(&dialog);
            auto *heading = new QLabel("RACK DE EFECTOS · " + QString(deck == &leftDeck ? "DECK A" : "DECK B"));
            heading->setStyleSheet("color:#d9c8ff;font-weight:900;font-size:15px;");
            layout->addWidget(heading);
            auto *buttonsLayout = new QGridLayout;
            auto *group = new QButtonGroup(&dialog);
            group->setExclusive(true);
            const QStringList names = {"OFF", "ECHO", "REVERB", "FLANGER", "PHASER"};
            const QStringList descriptions = {
                "Sin efecto", "Eco con realimentación", "Reverberación de varias reflexiones",
                "Flanger con retardo modulado", "Phaser con filtro all-pass"
            };
            for (int i = 0; i < names.size(); ++i) {
                auto *choice = new QPushButton(names.at(i));
                choice->setCheckable(true);
                choice->setMinimumHeight(38);
                choice->setToolTip(descriptions.at(i));
                choice->setStyleSheet(
                    "QPushButton{background:#211d30;color:#cfc4e8;border:1px solid #594c75;border-radius:5px;font-weight:800;}"
                    "QPushButton:checked{background:#8e62d5;color:white;border:1px solid #e0caff;}");
                group->addButton(choice, i);
                buttonsLayout->addWidget(choice, i / 3, i % 3);
            }
            if (auto *selected = group->button(*fxSelected)) selected->setChecked(true);
            layout->addLayout(buttonsLayout);
            auto *wetLabel = new QLabel(QString("DRY / WET · %1%").arg(qRound(*fxWet * 100.0f)));
            layout->addWidget(wetLabel);
            auto *wetSlider = new QSlider(Qt::Horizontal);
            wetSlider->setRange(0, 100);
            wetSlider->setValue(qRound(*fxWet * 100.0f));
            layout->addWidget(wetSlider);
            auto *parameterLabel = new QLabel(QString("FEEDBACK / RATE / DEPTH · %1%").arg(qRound(*fxParameter * 100.0f)));
            layout->addWidget(parameterLabel);
            auto *parameterSlider = new QSlider(Qt::Horizontal);
            parameterSlider->setRange(0, 100);
            parameterSlider->setValue(qRound(*fxParameter * 100.0f));
            layout->addWidget(parameterSlider);
            auto *close = new QPushButton("CERRAR");
            layout->addWidget(close);
            connect(group, &QButtonGroup::idClicked, &dialog, [deck, fxSelected, fxWet, fxParameter, fx4Button](int id) {
                *fxSelected = id;
                deck->setFx(id, id == 0 ? 0.0f : *fxWet, *fxParameter);
                if (fx4Button->isChecked() != (id == 4)) {
                    const QSignalBlocker blocker(fx4Button);
                    fx4Button->setChecked(id == 4);
                }
            });
            connect(wetSlider, &QSlider::valueChanged, &dialog, [deck, fxSelected, fxWet, fxParameter, wetLabel](int value) {
                *fxWet = static_cast<float>(value) / 100.0f;
                wetLabel->setText(QString("DRY / WET · %1%").arg(value));
                deck->setFx(*fxSelected, *fxSelected == 0 ? 0.0f : *fxWet, *fxParameter);
            });
            connect(parameterSlider, &QSlider::valueChanged, &dialog, [deck, fxSelected, fxWet, fxParameter, parameterLabel](int value) {
                *fxParameter = static_cast<float>(value) / 100.0f;
                parameterLabel->setText(QString("FEEDBACK / RATE / DEPTH · %1%").arg(value));
                deck->setFx(*fxSelected, *fxSelected == 0 ? 0.0f : *fxWet, *fxParameter);
            });
            connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
            dialog.exec();
        });
        connect(deck, &Deck::trackLoaded, fx4Button, [deck, fx4Button, fxSelected](const QString &) {
            fx4Button->setChecked(false);
            *fxSelected = 0;
            deck->setFx(0, 0.0f);
        });
    }
    const QStringList modes = {"HOT CUE", "LOOP", "SAMPLE", "EFFECT"};
    auto currentPadMode = std::make_shared<QString>("HOT CUE");
    auto refreshPadLabels = std::make_shared<std::function<void()>>();
    // The PAD MODE indicator changes with the active pad bank mode.
    auto refreshPadModeIndicator = [this, currentPadMode, padModeButton, modes] {
        const int activeMode = qBound(0, modes.indexOf(*currentPadMode), 3);
        padModeButton->setStyleSheet("QPushButton{background:#38202a;color:#ffd2df;border:1px solid #b65a79;border-radius:5px;padding:3px 5px;font-size:8px;font-weight:900;letter-spacing:.3px;} QPushButton:hover{background:#55283a;border-color:#ff9fbe;} QPushButton:pressed{background:#a83d63;color:#fff;}");
        padModeButton->setProperty("padMode", *currentPadMode);
        padModeButton->setProperty("padModeIndex", activeMode);
        padModeButton->setToolTip("Modo de pads activo: " + *currentPadMode + ". LED rojo " +
                                  QString::number(activeMode + 1) + " de 4. Pulsa para cambiar.");
        padModeButton->update();
        if (controllerShell) controllerShell->update();
    };
    connect(padModeButton, &QPushButton::clicked, this,
            [deck, currentPadMode, modes, refreshPadLabels, refreshPadModeIndicator] {
        if (*currentPadMode == "EFFECT") deck->setFilter(0.0f);
        const int currentIndex = modes.indexOf(*currentPadMode);
        *currentPadMode = modes.at((currentIndex + 1) % modes.size());
        refreshPadModeIndicator();
        if (*refreshPadLabels) (*refreshPadLabels)();
    });
    refreshPadModeIndicator();
    // Learn the single physical PAD MODE key from the actual controller;
    // do not guess a MIDI note/CC number.
    midiButtons.insert(deck == &leftDeck ? "PAD_MODE_A" : "PAD_MODE_B", padModeButton);

    auto *pads = new QGridLayout;
    // Four illuminated performance pads in the Party Mix Live 2x2 arrangement.
    pads->setSpacing(6);
    pads->setContentsMargins(2, 2, 2, 2);
    QList<QPushButton*> padButtons;
    for (int i=0; i<4; ++i) {
        auto *pad = new QPushButton(QString::number(i+1));
        pad->setObjectName(QString("physicalPad_%1_%2").arg(deck == &leftDeck ? "A" : "B").arg(i + 1));
        pad->setCheckable(true);
        pad->setMinimumSize(44, 34);
        pad->setMaximumSize(78, 54);
        pad->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        const QString padAccent = deck == &leftDeck ? "#00D2FF" : "#FF8A3D";
        pad->setStyleSheet(QString("QPushButton{background:#182333;color:#eaf6ff;border:1px solid %1;border-radius:7px;padding:4px;font-size:13px;font-weight:900;} QPushButton:hover{background:#26364b;border:2px solid %1;} QPushButton:checked{background:%1;color:#07121b;border:2px solid #f4fbff;} QPushButton:pressed{background:#40516a;color:white;} QPushButton:disabled{background:#171c26;color:#667085;border-color:#303849;}").arg(padAccent));
        pads->addWidget(pad, i / 2, i % 2);
        padButtons.append(pad);
        const QString padAction = QString("HOTCUE_%1%2").arg(deck == &leftDeck ? "A" : "B").arg(i + 1);
        midiButtons.insert(padAction, pad);
        connect(pad,&QPushButton::clicked,this,[this,deck,i,pad,currentPadMode,padButtons,refreshPadLabels,fxSelected,fxWet,fxParameter]{
            if (!deck->isLoaded() && *currentPadMode != "SAMPLE") {
                pad->setChecked(false);
                return;
            }
            if (*currentPadMode == "HOT CUE") {
                deck->triggerHotCue(i);
                pad->setText(QString::number(i+1));
                pad->setChecked(true);
            } else if (*currentPadMode == "LOOP") {
                static const double sizes[] = {1.0, 2.0, 4.0, 8.0};
                deck->toggleBeatLoop(sizes[i]);
                for (auto *otherPad : padButtons) otherPad->setChecked(false);
                if (deck->loopActive()) pad->setChecked(true);
            } else if (*currentPadMode == "SAMPLE") {
                const int sampleSlot = (deck == &leftDeck ? 0 : 4) + i;
                if (!engine.sampleLoaded(sampleSlot)) {
                    const QString samplePath = QFileDialog::getOpenFileName(
                        this, QString("Cargar SAMPLE %1").arg(i + 1), QDir::homePath(),
                        "Audio compatible (*.wav *.mp3 *.flac *.aiff);;Todos los archivos (*)");
                    if (samplePath.isEmpty()) { pad->setChecked(false); return; }
                    if (!engine.loadSample(sampleSlot, samplePath.toStdString())) {
                        statusBar()->showMessage("No se pudo cargar el sample. Comprueba el formato de audio.", 5000);
                        pad->setChecked(false);
                        return;
                    }
                    engine.triggerSample(sampleSlot);
                    if (*refreshPadLabels) (*refreshPadLabels)();
                    statusBar()->showMessage(QString("SAMPLE %1 cargado y disparado").arg(i + 1), 2500);
                } else {
                    engine.triggerSample(sampleSlot);
                    statusBar()->showMessage(QString("SAMPLE %1 disparado").arg(i + 1), 1800);
                }
                pad->setChecked(false);
            } else if (*currentPadMode == "EFFECT") {
                // EFFECT pads are momentary; DSP is enabled by pressed/released handlers below.
                pad->setChecked(false);
            }
        });
        connect(pad, &QPushButton::pressed, this,
                [deck, i, pad, currentPadMode, fxSelected, fxWet, fxParameter, padButtons] {
            if (*currentPadMode != "EFFECT" || !deck->isLoaded()) return;
            const int effectType = (i == 3) ? 5 : (i + 1); // Echo, Reverb, Flanger, 1/4-beat Roll
            *fxSelected = effectType;
            for (int p = 0; p < padButtons.size(); ++p)
                padButtons.at(p)->setChecked(p == i);
            deck->setFx(effectType, *fxWet, *fxParameter);
        });
        connect(pad, &QPushButton::released, this,
                [deck, i, pad, currentPadMode, fxSelected, fxParameter] {
            if (*currentPadMode != "EFFECT") return;
            deck->setFx(0, 0.0f, *fxParameter);
            if (*fxSelected == (i == 3 ? 5 : i + 1)) *fxSelected = 0;
            pad->setChecked(false);
        });
    }
    // Keep pad legends honest: no pad should say HOT CUE while it is
    // actually setting a loop point or selecting a beat loop.
    *refreshPadLabels = [padButtons, currentPadMode, this, deck, fxSelected] {
        for (int i = 0; i < padButtons.size(); ++i) {
            QString label;
            QString tip;
            bool enabled = true;
            if (*currentPadMode == "HOT CUE") {
                label = QString::number(i + 1);
                tip = QString("Guardar o disparar el punto HOT CUE %1").arg(i + 1);
            } else if (*currentPadMode == "LOOP") {
                const int beats = 1 << i;
                label = QString::number(beats);
                tip = QString("Activar o cambiar el bucle de %1 beat%2").arg(beats).arg(beats == 1 ? "" : "s");
            } else if (*currentPadMode == "SAMPLE") {
                const int sampleSlot = (deck == &leftDeck ? 0 : 4) + i;
                const bool loaded = engine.sampleLoaded(sampleSlot);
                label = loaded ? QString("S%1 ✓").arg(i + 1) : QString("S%1").arg(i + 1);
                tip = loaded
                    ? "Sample cargado. Pulsa para volver a dispararlo desde el inicio."
                    : "Sin sample asignado. Pulsa para elegir un archivo de audio.";
            } else {
                // Keep the physical red effect pads explicitly labelled FX;
                // the effect name stays in the tooltip so the short key legend
                // remains readable at the controller's real pad dimensions.
                static const QStringList effectLabels = {"ECHO", "REVERB", "FLANGER", "ROLL"};
                static const QStringList effectTips = {
                    "FX 1 · ECHO con realimentación ajustable. Pulsa de nuevo para apagar.",
                    "FX 2 · REVERB con cola ajustable. Pulsa de nuevo para apagar.",
                    "FX 3 · FLANGER con modulación DSP momentánea mientras mantienes pulsado.",
                    "FX 4 · ROLL/STUTTER de 1/4 beat mientras mantienes pulsado."
                };
                label = effectLabels.at(i);
                tip = effectTips.at(i);
            }
            padButtons.at(i)->setText(label);
            padButtons.at(i)->setToolTip(tip);
            padButtons.at(i)->setEnabled(enabled);
            // Restore the saved HOT CUE LED state whenever the user returns
            // from another pad bank; do not leave the pads visually blank.
            if (*currentPadMode == "HOT CUE")
                padButtons.at(i)->setChecked(deck->hasHotCue(i));
            else if (*currentPadMode == "EFFECT")
                padButtons.at(i)->setChecked(*fxSelected == i + 1);
            else
                padButtons.at(i)->setChecked(false);
        }
    };
    (*refreshPadLabels)();

    // A newly loaded track clears its hot-cue memory, so clear the pad LEDs too.
    connect(deck, &Deck::trackLoaded, box, [deck, padButtons, refreshPadLabels](const QString &) {
        for (int slot = 0; slot < padButtons.size(); ++slot)
            padButtons.at(slot)->setChecked(deck->hasHotCue(slot));
        if (*refreshPadLabels) (*refreshPadLabels)();
    });
    auto *loopRow = new QHBoxLayout;
    const QList<QPair<QString, double>> loopSizes = {
        {"1/4", 0.25}, {"1/2", 0.5}, {"1", 1.0}, {"2", 2.0}, {"4", 4.0}, {"8", 8.0}
    };
    auto loopButtons = std::make_shared<QList<QPushButton*>>();
    for (const auto &loop : loopSizes) {
        auto *loopButton = new QPushButton(loop.first);
        loopButton->setCheckable(true);
        loopButton->setMinimumHeight(26);
        loopButton->setToolTip(QString("Bucle automático de %1 beat%2").arg(loop.second).arg(loop.second == 1.0 ? "" : "s"));
        loopButton->setStyleSheet("QPushButton{background:#202638;color:#c3b9ff;border:1px solid #414968;border-radius:4px;font-size:9px;font-weight:900;padding:3px 2px;} QPushButton:checked{background:#5b477e;color:#fff;border-color:#c3b9ff;}");
        loopRow->addWidget(loopButton);
        // Dedicated loop shortcut buttons are software-only. The physical
        // PAD MODE key switches the four hardware pads into loop modes.
        loopButton->hide();
        loopButtons->append(loopButton);
        connect(loopButton, &QPushButton::clicked, this, [deck, loopButton, loopButtons, beats=loop.second](bool checked) {
            if (checked) {
                deck->toggleBeatLoop(beats);
                if (!deck->loopActive()) {
                    loopButton->setChecked(false);
                } else {
                    for (auto *other : *loopButtons)
                        if (other != loopButton) other->setChecked(false);
                }
            } else if (deck->loopActive()) {
                deck->toggleBeatLoop(beats);
            }
        });
    }
    connect(deck, &Deck::trackLoaded, box, [loopButtons](const QString &) {
        for (auto *button : *loopButtons) button->setChecked(false);
    });
    // The jog occupies the upper deck zone. Below it, the four pads
    // sit toward the outside and the pitch fader stays on the inner edge.
    auto *deckSurfaceLayout = new QVBoxLayout;
    deckSurfaceLayout->setContentsMargins(0, 2, 0, 2);
    deckSurfaceLayout->setSpacing(5);
    auto *padBank = new QHBoxLayout;
    padBank->setSpacing(5);
    padBank->addLayout(pads, 1);
    // PAD MODE is the small side key beside the 2×2 pad grid.
    padBank->addLayout(padModeRow, 0);
    padBank->addLayout(loopRow);
    jog->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    // Premium-sized jog wheels are the visual focal point of both decks.
    // The centre mixer stays compact; deck layouts give the platters priority.
    // Responsive limits preserve the lower performance controls on small screens.
    jog->setMinimumSize(160, 160);
    jog->setMaximumSize(280, 280);

    // Keep each platter laterally aligned with the outside edge of its own deck:
    // left deck -> left side; right deck -> right side. Do not center the jog
    // inside the full deck area or drift it toward the central mixer.
    auto *platterRow = new QHBoxLayout;
    platterRow->setContentsMargins(0, 0, 0, 0);
    platterRow->setSpacing(5);
    const int meterDeck = deck == &leftDeck ? 0 : 1;
    auto *sideMeter = new VerticalStereoMeterWidget([this, meterDeck](int channel) {
        return engine.deckChannelPeak(meterDeck, channel);
    });
    sideMeter->setObjectName(deck == &leftDeck ? "deckAVerticalMeter" : "deckBVerticalMeter");
    sideMeter->setToolTip(deck == &leftDeck ? "VU estéreo en tiempo real · DECK A" :
                                                "VU estéreo en tiempo real · DECK B");

    // Compact neutral BPM pill, grouped with the VU meter instead of floating
    // at the far edge of the platter row. The same layout is mirrored on both decks.
    auto *bpmBadge = new QLabel("—");
    bpmBadge->setObjectName(deck == &leftDeck ? "deckABpmBadge" : "deckBBpmBadge");
    bpmBadge->setAlignment(Qt::AlignCenter);
    bpmBadge->setFixedSize(58, 26);
    bpmBadge->setToolTip(deck == &leftDeck ? "BPM detectado · DECK A" : "BPM detectado · DECK B");
    bpmBadge->setStyleSheet(
        "QLabel{background:#111a29;color:#f2f6ff;border:1px solid #55c8e8;"
        "border-radius:7px;font-size:11px;font-weight:1000;"
        "font-family:monospace;padding:0px;}");
    auto *bpmBadgeTimer = new QTimer(bpmBadge);
    bpmBadgeTimer->setInterval(250);
    connect(bpmBadgeTimer, &QTimer::timeout, bpmBadge, [deck, bpmBadge, jog] {
        const float tempo = deck->bpm();
        const bool valid = tempo >= 60.0f && tempo <= 200.0f;
        bpmBadge->setText(valid ? QString::number(tempo, 'f', 1) : "—");
        jog->setProperty("bpmText", valid ? QString::number(tempo, 'f', 1) : QString("--.-"));
        const qint64 duration = deck->duration();
        const qint64 position = deck->position();
        const qint64 remaining = qMax<qint64>(0, duration-position);
        const auto formatTime = [](qint64 ms) {
            const qint64 seconds = ms/1000;
            return QString("%1:%2").arg(seconds/60,2,10,QLatin1Char('0'))
                .arg(seconds%60,2,10,QLatin1Char('0'));
        };
        jog->setProperty("timeText", formatTime(remaining));
        jog->setProperty("trackProgress", duration>0 ? double(position)/double(duration) : 0.0);
        jog->update();
    });
    bpmBadgeTimer->start();

    auto *meterBpmColumn = new QVBoxLayout;
    meterBpmColumn->setContentsMargins(0, 0, 0, 0);
    meterBpmColumn->setSpacing(5);
    meterBpmColumn->addWidget(sideMeter, 0, Qt::AlignHCenter);
    meterBpmColumn->addWidget(bpmBadge, 0, Qt::AlignHCenter);

    if (deck == &leftDeck) {
        platterRow->addWidget(jog, 1, Qt::AlignLeft | Qt::AlignVCenter);
        platterRow->addLayout(meterBpmColumn, 0);
    } else {
        platterRow->addLayout(meterBpmColumn, 0);
        platterRow->addWidget(jog, 1, Qt::AlignRight | Qt::AlignVCenter);
    }
    deckSurfaceLayout->addLayout(platterRow, 2);

    auto *padPitchRow = new QHBoxLayout;
    padPitchRow->setContentsMargins(0, 0, 0, 0);
    padPitchRow->setSpacing(5);
    if (deck == &leftDeck) {
        padPitchRow->addLayout(padBank, 3);
        padPitchRow->addLayout(pitchRow, 0);
    } else {
        padPitchRow->addLayout(pitchRow, 0);
        padPitchRow->addLayout(padBank, 3);
    }
    deckSurfaceLayout->addLayout(padPitchRow, 2);
    v->addLayout(deckSurfaceLayout, 1);
    v->addLayout(physicalTransport, 0);
    return box;
}

void MainWindow::beginMidiLearn(const QString &action, const QString &label)
{
    learningAction = action;
    midiActivity->setText("APRENDIZAJE MIDI — " + label +
        ": pulsa o mueve ahora ese control en la Numark Party Mix Live.");
    statusBar()->showMessage("Aprendizaje MIDI activo: " + label, 5000);
}
void MainWindow::handleMidiMessage(int status, int data1, int data2)
{
    // Normalize Note Off and Note On with velocity 0 to the same key as
    // Note On. This gives momentary controls (notably capacitive jog touch)
    // a reliable press/release pair across MIDI devices.
    const int messageType = status & 0xF0;
    const int channel = status & 0x0F;
    const bool noteOn = messageType == 0x90 && data2 > 0;
    const bool noteOff = messageType == 0x80 ||
                         (messageType == 0x90 && data2 == 0);
    const int normalizedStatus = (messageType == 0x80 || messageType == 0x90)
        ? (0x90 | channel) : status;
    const QString eventKey = QString("%1:%2").arg(normalizedStatus).arg(data1);

    // Live MIDI diagnostics: show raw status, channel, data and whether
    // this event currently has an action assigned. This makes first-run
    // hardware checks possible without guessing the controller's MIDI map.
    if (midiActivity) {
        const QString kind = messageType == 0xB0 ? "CC" :
                             messageType == 0x90 || messageType == 0x80 ? "NOTE" : "MIDI";
        QStringList mappedActions;
        for (auto it = midiMap.cbegin(); it != midiMap.cend(); ++it) {
            if (it.value() == eventKey) mappedActions << it.key();
        }
        const QString assignment = mappedActions.isEmpty()
            ? "SIN ASIGNAR" : "ASIGNADO: " + mappedActions.join(", ");
        midiActivity->setText(QString("MIDI 0x%1  ·  CANAL %2  ·  %3 %4  ·  VALOR %5  ·  %6")
            .arg(status, 2, 16, QLatin1Char('0')).arg(channel + 1)
            .arg(kind).arg(data1).arg(data2).arg(assignment).toUpper());
        if (midiMonitor) {
            const QString messageName = messageType == 0xB0 ? "CONTROL CHANGE" :
                messageType == 0x90 ? (data2 == 0 ? "NOTE OFF (NOTE ON 0)" : "NOTE ON") :
                messageType == 0x80 ? "NOTE OFF" :
                messageType == 0xE0 ? "PITCH BEND" :
                messageType == 0xC0 ? "PROGRAM CHANGE" : QString("STATUS 0x%1").arg(status, 2, 16, QLatin1Char('0')).toUpper();
            const QString dataLabel = messageType == 0xB0 ? "CC" :
                (messageType == 0x90 || messageType == 0x80) ? "NOTE" : "DATA1";
            midiMonitor->appendPlainText(
                QTime::currentTime().toString("HH:mm:ss.zzz") +
                QString("  CH %1  %2  %3 %4  VALUE %5  [STATUS 0x%6]")
                    .arg(channel + 1).arg(messageName).arg(dataLabel).arg(data1).arg(data2)
                    .arg(status, 2, 16, QLatin1Char('0')).toUpper());
        }
    }

    if (learningAction.isEmpty() && messageType == 0x90 && noteOn &&
        (channel == 4 || channel == 5)) {
        QString desiredMode;
        if (data1 == 0x00) desiredMode = "HOT CUE";
        else if (data1 == 0x0B) desiredMode = "LOOP";
        else if (data1 == 0x0E) desiredMode = "SAMPLE";
        else if (data1 == 0x0F) desiredMode = "EFFECT";
        if (!desiredMode.isEmpty()) {
            const QString action = channel == 4 ? "PAD_MODE_A" : "PAD_MODE_B";
            if (QPushButton *modeButton = midiButtons.value(action)) {
                for (int attempt = 0; attempt < 4 &&
                     modeButton->property("padMode").toString() != desiredMode; ++attempt)
                    modeButton->click();
                midiActivity->setText(QString("PAD MODE %1: %2").arg(channel == 4 ? "A" : "B", desiredMode));
            }
            return;
        }
    }

    if (!learningAction.isEmpty()) {
        // Do not accidentally learn the release half of a button press.
        // Continuous controllers (CC) can legitimately send a value of zero.
        const bool learnable = (messageType == 0xB0) || noteOn ||
                               (messageType != 0x80 && messageType != 0x90 && data2 > 0);
        if (!learnable) return;

        // A physical MIDI event must not drive two unrelated controls. Reject
        // collisions instead of silently creating linked PLAY/CUE/fader actions.
        QString conflictingAction;
        for (auto it = midiMap.cbegin(); it != midiMap.cend(); ++it) {
            if (it.key() != learningAction && it.value() == eventKey) {
                conflictingAction = it.key();
                break;
            }
        }
        if (!conflictingAction.isEmpty()) {
            midiActivity->setText("MIDI REPETIDO: ese control ya está asignado a " +
                                  conflictingAction + ". Mueve otro control físico.");
            statusBar()->showMessage("No se guardó el mapeo MIDI: evita asignar el mismo mensaje a dos funciones.", 5000);
            learningAction.clear();
            return;
        }

        const QString actionToSave = learningAction;
        midiMap.insert(actionToSave, eventKey);
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.setValue("midi/" + actionToSave, eventKey);
        settings.sync();
        midiActivity->setText("Asignación guardada: " + actionToSave + " = MIDI " + eventKey + " (incluye canal).");
        learningAction.clear();
    } else {
        // Note Off is delivered as value zero so touch/release actions work.
        // Ignore zero-velocity events for all other message types.
        if (noteOff || noteOn || messageType == 0xB0) {
            for (auto it = midiMap.cbegin(); it != midiMap.cend(); ++it) {
                if (it.value() == eventKey) activateMidiAction(it.key(), noteOff ? 0 : data2);
            }
        }
        // Keep the detailed live diagnostic above visible. Do not overwrite it
        // with a second, less informative label: users need channel, message
        // type, controller/note number and value to verify hardware mappings.
    }
}
void MainWindow::activateMidiAction(const QString &action, int value)
{
    const bool pressed = value > 0;
    // Mirror physical MIDI press/release on the matching software control.
    if (midiButtons.contains(action) && action != "CUE_A" && action != "CUE_B" &&
        action != "CUE_MONITOR_A" && action != "CUE_MONITOR_B") {
        if (QPushButton *button = midiButtons.value(action)) {
            button->setDown(pressed);
        }
    }
    if (action == "PLAY_A" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
        else leftDeck.play();
    }
    else if (action == "CUE_A") {
        if (pressed) {
            if (QPushButton *play = midiButtons.value("PLAY_A"); play && play->isChecked()) {
                leftDeck.returnToCue();
            } else {
                leftDeck.setCue();
                leftDeck.setCueMonitor(true);
            }
        } else {
            leftDeck.setCueMonitor(false);
        }
    }
    else if (action == "PLAY_B" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
        else rightDeck.play();
    }
    else if ((action == "SYNC_A" || action == "SYNC_B") && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
    }
    else if (action == "CUE_B") {
        if (pressed) {
            if (QPushButton *play = midiButtons.value("PLAY_B"); play && play->isChecked()) {
                rightDeck.returnToCue();
            } else {
                rightDeck.setCue();
                rightDeck.setCueMonitor(true);
            }
        } else {
            rightDeck.setCueMonitor(false);
        }
    }
    else if ((action == "CUE_MONITOR_A" || action == "CUE_MONITOR_B") && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->setChecked(!button->isChecked());
    }
    else if (action == "CROSSFADER") crossfader->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "MASTER") masterVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "CUE_MIX") cueMix->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "CUE_VOLUME") cueVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "VOLUME_A") leftVolume->setValue(value * 100 / 127);
    else if (action == "VOLUME_B") rightVolume->setValue(value * 100 / 127);
    else if (action == "PITCH_A") leftPitch->setValue(qBound(-800, (value-64)*800/63, 800));
    else if (action == "PITCH_B") rightPitch->setValue(qBound(-800, (value-64)*800/63, 800));
    else if (midiDials.contains(action)) {
        const int dialValue = qBound(0, (value * 10 + 63) / 127, 10);
        midiDials.value(action)->setValue(dialValue);
    }
    else if (midiSliders.contains(action)) {
        midiSliders.value(action)->setValue(qBound(0, value * 100 / 127, 100));
    }
    else if (action == "JOG_TOUCH_A") {
        midiJogTouchA = pressed;
        leftDeck.setJogTouch(pressed);
        if (leftJogWidget) leftJogWidget->setHardwareTouch(pressed);
        if (!pressed) { leftDeck.setJogRate(0.0f); engine.setJogBend(0, 1.0f); }
    }
    else if (action == "JOG_TOUCH_B") {
        midiJogTouchB = pressed;
        rightDeck.setJogTouch(pressed);
        if (rightJogWidget) rightJogWidget->setHardwareTouch(pressed);
        if (!pressed) { rightDeck.setJogRate(0.0f); engine.setJogBend(1, 1.0f); }
    }
    else if (action == "JOG_A" || action == "JOG_B") {
        static quint64 jogASequence = 0;
        static quint64 jogBSequence = 0;
        const bool deckA = action == "JOG_A";
        const int deckIndex = deckA ? 0 : 1;
        quint64 &sequence = deckA ? jogASequence : jogBSequence;
        const int delta = (value == 0 || value == 64) ? 0 : (value < 64 ? value : value - 128);
        if (delta == 0) return;

        const bool platterTouched = deckA ? midiJogTouchA : midiJogTouchB;
        if (JogPlatterWidget *platter = deckA ? leftJogWidget : rightJogWidget)
            platter->advanceMarker(delta * (360.0 / 310.0));
        const quint64 thisImpulse = ++sequence;
        quint64 *sequencePtr = &sequence;
        if (platterTouched) {
            // A touched platter is a position controller, not a speed fader:
            // freeze normal playback and apply every signed encoder tick to
            // the audio cursor. This enables forward AND reverse scratching.
            (deckA ? leftDeck : rightDeck).setJogRate(0.0f);
            (deckA ? leftDeck : rightDeck).jogStep(delta);
        } else {
            // The non-touch-sensitive outer ring only bends playback speed.
            engine.setJogBend(deckIndex, 1.0f + qBound(-0.15f, delta * 0.015f, 0.15f));
            QTimer::singleShot(45, this, [this, deckIndex, sequencePtr, thisImpulse] {
                if (*sequencePtr != thisImpulse) return;
                engine.setJogBend(deckIndex, 1.0f);
            });
        }
    }
    else if ((action == "PAD_MODE_A" || action == "PAD_MODE_B") && pressed) {
        // Each deck's red square advances its own HOT CUE -> LOOP -> SAMPLE -> EFFECT bank.
        if (QPushButton *button = midiButtons.value(action)) button->click();
    }
    else if (action.startsWith("HOTCUE_A") || action.startsWith("HOTCUE_B")) {
        const bool deckA = action.startsWith("HOTCUE_A");
        const QString modeAction = deckA ? "PAD_MODE_A" : "PAD_MODE_B";
        const QString mode = midiButtons.value(modeAction)
            ? midiButtons.value(modeAction)->property("padMode").toString() : QString();
        QPushButton *button = midiButtons.value(action, nullptr);
        if (mode == "EFFECT") {
            bool ok = false;
            const int padIndex = action.right(1).toInt(&ok) - 1;
            if (ok && padIndex >= 0 && padIndex < 4) {
                const int effectType = padIndex == 3 ? 5 : padIndex + 1;
                (deckA ? leftDeck : rightDeck).setFx(
                    pressed ? effectType : 0, pressed ? 0.8f : 0.0f, 0.65f);
                if (button) button->setChecked(pressed);
            }
        } else if (pressed && button) {
            button->click();
        }
    }
}
void MainWindow::refreshDeck(Deck *deck, QSlider *seek, QLabel *label, qint64 position)
{
    if (!seek->isSliderDown()) seek->setValue(int(position));
    label->setText(timeText(position) + " / " + timeText(deck->duration()));
}
void MainWindow::updateMix()
{
    const float x = crossfader ? crossfader->value()/100.0f : 0.5f;
    const float a = (leftVolume ? leftVolume->value()/100.0f : 0.85f) * leftTrim;
    const float b = (rightVolume ? rightVolume->value()/100.0f : 0.85f) * rightTrim;
    engine.setMasterGain(masterGain);
    engine.setCrossfader(x);
    leftDeck.setGain(a);
    rightDeck.setGain(b);
}

void MainWindow::stopSessionRecording()
{
    if (!engine.isRecording()) return;
    engine.stopRecording();
    statusBar()->showMessage(mp3RecordingTempPath.isEmpty()
        ? "Finalizando y guardando WAV…" : "Finalizando WAV y preparando MP3…", 5000);
    QTimer::singleShot(100, this, &MainWindow::finishRecordingIfReady);
}

void MainWindow::finishRecordingIfReady()
{
    if (engine.isRecording()) {
        QTimer::singleShot(100, this, &MainWindow::finishRecordingIfReady);
        return;
    }
    if (mp3RecordingTempPath.isEmpty() || mp3RecordingFinalPath.isEmpty()) {
        statusBar()->showMessage(engine.recordingFailed()
            ? "Error al guardar la grabación WAV." : "Grabación WAV guardada.", 6000);
        return;
    }

    const QString wavPath = mp3RecordingTempPath;
    const QString mp3Path = mp3RecordingFinalPath;
    mp3RecordingTempPath.clear();
    mp3RecordingFinalPath.clear();
    const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
    if (ffmpeg.isEmpty()) {
        QMessageBox::warning(this, "Conversión MP3",
            "No se encuentra FFmpeg. La mezcla WAV se conserva en:\n" + wavPath);
        return;
    }

    auto *process = new QProcess(this);
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process, wavPath, mp3Path](int exitCode, QProcess::ExitStatus exitStatus) {
        const bool ok = exitStatus == QProcess::NormalExit && exitCode == 0 &&
                        QFileInfo::exists(mp3Path) && QFileInfo(mp3Path).size() > 0;
        if (ok) {
            QFile::remove(wavPath);
            statusBar()->showMessage("Sesión MP3 320 kbps guardada correctamente.", 8000);
        } else {
            QMessageBox::warning(this, "Conversión MP3",
                "No se pudo crear el MP3. El WAV original se conserva en:\n" + wavPath);
        }
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, wavPath](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            QMessageBox::warning(this, "Conversión MP3",
                "FFmpeg no pudo iniciarse. El WAV original se conserva en:\n" + wavPath);
            process->deleteLater();
        }
    });
    process->start(ffmpeg, {"-y", "-i", wavPath, "-codec:a", "libmp3lame",
                            "-b:a", "320k", "-metadata", "title=ARECSON DJ Session",
                            "-metadata", "artist=ARECSON", "-id3v2_version", "3", mp3Path});
    statusBar()->showMessage("Convirtiendo sesión a MP3 320 kbps…", 8000);
}

void MainWindow::loadTrackIntoDeck(Deck *deck, WaveformWidget *waveform)
{
    if (!deck) return;
    QSettings settings("ARECSON", "DJ STUDIO");
    const QString lastFolder = settings.value("music/lastFolder", QDir::homePath()).toString();
    const QString file = QFileDialog::getOpenFileName(this, "Cargar canción en el deck",
        lastFolder, "Audio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac);;Todos los archivos (*)");
    if (file.isEmpty()) return;

    const QFileInfo info(file);
    const QString suffix = info.suffix().toLower();
    const QStringList supported = {"mp3", "wav", "flac", "ogg", "m4a", "aac"};
    if (!info.isFile() || !supported.contains(suffix)) {
        QMessageBox::warning(this, "Formato no compatible",
            "Selecciona un archivo de audio MP3, WAV, FLAC, OGG, M4A o AAC.");
        return;
    }

    settings.setValue("music/lastFolder", info.absolutePath());
    if (waveform) waveform->loadFile(file);
    deck->load(QUrl::fromLocalFile(info.absoluteFilePath()));
    statusBar()->showMessage("Cargando canción: " + info.fileName(), 5000);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    // Laptop mode: reclaim space from the side docks and waveform header so
    // the complete Party Mix Live surface remains visible on 1366x768-class
    // displays. The audio engine, MIDI routing and control geometry are untouched.
    const bool compactLayout = width() < 1500 || height() < 850;
    const bool wasCompact = property("compactLaptopLayout").toBool();
    if (compactLayout != wasCompact) {
        setProperty("compactLaptopLayout", compactLayout);

        auto *libraryDock = findChild<QDockWidget *>("musicLibraryDock");
        auto *rightDock = findChild<QDockWidget *>("arecsonRightToolsDock");
        if (libraryDock && rightDock) {
            if (compactLayout) {
                libraryDock->setMinimumWidth(205);
                libraryDock->setMaximumWidth(245);
                rightDock->setMinimumWidth(205);
                rightDock->setMaximumWidth(245);
                resizeDocks({libraryDock, rightDock}, {220, 220}, Qt::Horizontal);
            } else {
                libraryDock->setMinimumWidth(320);
                libraryDock->setMaximumWidth(360);
                rightDock->setMinimumWidth(320);
                rightDock->setMaximumWidth(360);
                resizeDocks({libraryDock, rightDock}, {340, 340}, Qt::Horizontal);
            }
        }

        if (auto *waveformRail = findChild<QWidget *>("professionalWaveformRail"))
            waveformRail->setMinimumHeight(0);
        if (leftWaveform) {
            leftWaveform->setMinimumHeight(compactLayout ? 30 : 42);
            leftWaveform->setMaximumHeight(compactLayout ? 38 : 54);
        }
        if (rightWaveform) {
            rightWaveform->setMinimumHeight(compactLayout ? 30 : 42);
            rightWaveform->setMaximumHeight(compactLayout ? 38 : 54);
        }
        if (auto *multiView = findChild<QStackedWidget *>("multifunctionPanel")) {
            multiView->setMinimumHeight(compactLayout ? 48 : 72);
            multiView->setMaximumHeight(compactLayout ? 64 : 100);
        }
        for (JogPlatterWidget *jog : {leftJogWidget, rightJogWidget}) {
            if (!jog) continue;
            jog->setMinimumSize(compactLayout ? QSize(120, 120) : QSize(190, 190));
            jog->setMaximumSize(compactLayout ? QSize(220, 220) : QSize(350, 350));
        }
        for (const QString &name : {QString("physicalChannelFaderA"),
                                    QString("physicalChannelFaderB")}) {
            if (auto *fader = findChild<QSlider *>(name))
                fader->setMinimumHeight(compactLayout ? 86 : 120);
        }
    }

    if (controllerShell) {
        controllerShell->setMinimumWidth(compactLayout ? 0 : 900);
        controllerShell->setMaximumHeight(QWIDGETSIZE_MAX);
        controllerShell->setMaximumWidth(QWIDGETSIZE_MAX);
        controllerShell->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        for (const QUrl &url : event->mimeData()->urls()) {
            if (url.isLocalFile()) { event->acceptProposedAction(); return; }
        }
    }
    event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const auto urls = event->mimeData()->urls();
    if (urls.isEmpty()) return;
    const QPoint dropPoint = event->position().toPoint();
    const bool deckA = dropPoint.x() < width() / 2;
    Deck *target = deckA ? &leftDeck : &rightDeck;
    WaveformWidget *waveform = deckA ? leftWaveform : rightWaveform;
    for (const QUrl &url : urls) {
        if (!url.isLocalFile()) continue;
        const QString file = url.toLocalFile();
        const QString suffix = QFileInfo(file).suffix().toLower();
        const QStringList supported = {"mp3","wav","flac","ogg","m4a","aac"};
        if (!supported.contains(suffix)) continue;
        if (waveform) waveform->loadFile(file);
        target->load(url);
        statusBar()->showMessage(QString("Canción cargada en DECK %1: %2").arg(deckA ? "A" : "B", QFileInfo(file).fileName()), 5000);
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}
