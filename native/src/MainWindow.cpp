#include "MainWindow.h"
#include <QFileDialog>
#include <QProcess>
#include <QStandardPaths>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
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
#include <QUrl>
#include <QStyle>
#include <climits>
#include <algorithm>
#include <QSettings>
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
#include <QMediaDevices>
#include <QAudioDevice>
#include <QDrag>
#include "WaveformWidget.h"
#include <utility>
#include <functional>
#include <cmath>
#include <memory>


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
        setAttribute(Qt::WA_OpaquePaintEvent);
        setAutoFillBackground(false);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const QRectF face = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
        const qreal w = face.width(), h = face.height();

        // ARECSON's own continuous faceplate: no photograph, printed branding,
        // speaker grilles or borrowed hardware artwork.
        QLinearGradient body(face.topLeft(), face.bottomRight());
        body.setColorAt(0.0, QColor("#292d32"));
        body.setColorAt(0.18, QColor("#171a1e"));
        body.setColorAt(0.52, QColor("#090b0e"));
        body.setColorAt(0.82, QColor("#111418"));
        body.setColorAt(1.0, QColor("#25292d"));
        p.setPen(QPen(QColor("#687386"), 1.4));
        p.setBrush(body);
        p.drawRoundedRect(face, 17, 17);

        QRadialGradient brushed(face.width() * .48, face.height() * .46,
                                qMax(face.width(), face.height()) * .82);
        brushed.setColorAt(0.0, QColor("#25292d"));
        brushed.setColorAt(.55, QColor("#111417"));
        brushed.setColorAt(1.0, QColor("#050607"));
        QLinearGradient inset(face.topLeft(), face.bottomLeft());
        inset.setColorAt(0.0, QColor("#202428"));
        inset.setColorAt(0.12, QColor("#101316"));
        inset.setColorAt(1.0, QColor("#07090b"));
        QRectF inner = face.adjusted(7, 7, -7, -7);
        p.setPen(QPen(QColor("#05080e"), 2));
        p.setBrush(inset);
        p.drawRoundedRect(inner, 12, 12);
        p.save();
        QPainterPath textureClip;
        textureClip.addRoundedRect(inner.adjusted(1,1,-1,-1), 11, 11);
        p.setClipPath(textureClip);
        p.setPen(Qt::NoPen);
        p.setBrush(brushed);
        p.drawRoundedRect(inner, 12, 12);
        p.setPen(QPen(QColor(220, 230, 240, 8), .55));
        for (qreal y = inner.top() + 2; y < inner.bottom(); y += 3.2)
            p.drawLine(QPointF(inner.left(), y), QPointF(inner.right(), y));
        p.restore();

        // Fine anodised-metal edge and restrained technical engraving.
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(177, 193, 214, 36), 1));
        p.drawRoundedRect(inner.adjusted(2, 2, -2, -2), 10, 10);
        for (int i = 0; i < 34; ++i) {
            const qreal x = inner.left() + 18 + i * (inner.width() - 36) / 33.0;
            p.setPen(QPen(QColor(205, 218, 235, 13), 1));
            p.drawLine(QPointF(x, inner.top() + 7), QPointF(x, inner.top() + 13));
        }

        const qreal railH = h * 0.145;
        QRectF rail(inner.left() + 12, inner.top() + 10, inner.width() - 24, railH - 12);
        QLinearGradient glass(rail.topLeft(), rail.bottomLeft());
        glass.setColorAt(0, QColor("#111c2a"));
        glass.setColorAt(0.5, QColor("#080f19"));
        glass.setColorAt(1, QColor("#151d2b"));
        p.setPen(QPen(QColor("#46556b"), 1));
        p.setBrush(glass);
        p.drawRoundedRect(rail, 7, 7);

        const qreal consoleTop = inner.top() + railH + 8;
        const qreal consoleBottom = inner.bottom() - 12;
        const qreal consoleH = consoleBottom - consoleTop;
        const qreal gap = 7;
        const qreal deckW = (inner.width() - 24 - 2 * gap) * 9.0 / 21.0;
        const qreal mixW = (inner.width() - 24 - 2 * gap) * 3.0 / 21.0;
        QRectF deckA(inner.left() + 12, consoleTop, deckW, consoleH);
        QRectF mixer(deckA.right() + gap, consoleTop, mixW, consoleH);
        QRectF deckB(mixer.right() + gap, consoleTop, deckW, consoleH);
        auto panel = [&](const QRectF &r, const QString &name, const QString &accent) {
            QLinearGradient g(r.topLeft(), r.bottomRight());
            g.setColorAt(0, QColor("#202a39"));
            g.setColorAt(0.45, QColor("#111925"));
            g.setColorAt(1, QColor("#0b111a"));
            p.setPen(QPen(QColor("#39475b"), 1));
            p.setBrush(g);
            p.drawRoundedRect(r, 10, 10);
            p.setPen(QPen(QColor(accent), 2));
            p.drawLine(QPointF(r.left() + 12, r.top() + 9),
                       QPointF(r.left() + 54, r.top() + 9));
            // Keep the engraved panel clean at compact controller sizes.
            // Deck identity is already shown by the waveform lanes above;
            // painting long titles here caused them to collide with the
            // miniature physical controls at 1920x1080.
        };
        panel(deckA, "ARECSON  /  DECK A", "#62d9c8");
        panel(mixer, "MIX", "#b99aff");
        panel(deckB, "ARECSON  /  DECK B", "#ff9b72");

        // No floating mixer captions: keep the centre strip uncluttered.

        // The jog artwork follows the real layout geometry, so the transparent
        // hit targets and the drawn platters remain exactly registered.
        const auto jogs = findChildren<QWidget*>();
        for (QWidget *child : jogs) {
            if (!child->isVisible() ||
                (child->objectName() != "jogPlatterA" &&
                 child->objectName() != "jogPlatterB")) continue;
            const QPoint origin = child->mapTo(this, QPoint(0, 0));
            QRectF r(origin.x(), origin.y(), child->width(), child->height());
            const qreal d = qMin(r.width(), r.height()) * .91;
            QRectF platter(r.center().x() - d/2, r.center().y() - d/2, d, d);
            // Rotate the complete platter artwork (vinyl, machining marks and
            // ARECSON medallion) as one physical disc while its deck is playing.
            const QString deckKey = child->objectName() == "jogPlatterA" ? "A" : "B";
            const qreal rotation = property(("jogRotation" + deckKey).toLatin1().constData()).toDouble();
            p.save();
            p.translate(platter.center());
            p.rotate(rotation);
            p.translate(-platter.center());
            QRadialGradient metal(platter.center(), d * .52);
            metal.setColorAt(0, QColor("#344155"));
            metal.setColorAt(.42, QColor("#172333"));
            metal.setColorAt(.78, QColor("#0a111c"));
            metal.setColorAt(.94, QColor("#34465c"));
            metal.setColorAt(1, QColor("#080d15"));
            p.setPen(QPen(QColor("#8191a8"), 1.6));
            p.setBrush(metal);
            p.drawEllipse(platter);
            p.setPen(QPen(QColor("#56667d"), 1));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(platter.adjusted(d*.055, d*.055, -d*.055, -d*.055));
            // Fine vinyl-like concentric machining rings make the jog read as
            // a real platter surface rather than a flat decorative dial.
            for (int groove = 0; groove < 28; ++groove) {
                const qreal inset = d * (.095 + groove * .0092);
                const int alpha = 18 + (groove % 3) * 7;
                p.setPen(QPen(QColor(184, 197, 211, alpha), groove % 4 == 0 ? .9 : .48));
                p.drawEllipse(platter.adjusted(inset, inset, -inset, -inset));
            }
            QConicalGradient vinylSheen(platter.center(), 218.0);
            vinylSheen.setColorAt(0.00, QColor(255,255,255,0));
            vinylSheen.setColorAt(0.12, QColor(224,238,255,42));
            vinylSheen.setColorAt(0.19, QColor(255,255,255,5));
            vinylSheen.setColorAt(0.48, QColor(255,255,255,0));
            vinylSheen.setColorAt(0.72, QColor(158,190,218,25));
            vinylSheen.setColorAt(1.00, QColor(255,255,255,0));
            p.setPen(Qt::NoPen);
            p.setBrush(vinylSheen);
            p.drawEllipse(platter.adjusted(d*.075,d*.075,-d*.075,-d*.075));
            // Serrated machined outer rim.
            for (int tooth=0; tooth<120; ++tooth) {
                const qreal a=tooth*3.141592653589793/60.0;
                const qreal ri=d*.468, ro=d*(tooth%2==0?.493:.482);
                const QPointF c=platter.center();
                p.setPen(QPen(QColor(tooth%2==0? "#9aa9b9":"#303a45"), tooth%2==0?1.15:.8));
                p.drawLine(QPointF(c.x()+std::cos(a)*ri,c.y()+std::sin(a)*ri),
                           QPointF(c.x()+std::cos(a)*ro,c.y()+std::sin(a)*ro));
            }
            p.setPen(QPen(QColor("#74869e"), .8));
            for (int tick = 0; tick < 60; ++tick) {
                const qreal a = tick * 6.0 * 3.141592653589793 / 180.0;
                const qreal r1 = d * .405, r2 = d * (tick % 5 == 0 ? .455 : .435);
                QPointF c = platter.center();
                p.drawLine(QPointF(c.x()+std::cos(a)*r1,c.y()+std::sin(a)*r1),
                           QPointF(c.x()+std::cos(a)*r2,c.y()+std::sin(a)*r2));
            }
            QRadialGradient hub(platter.center(), d*.19);
            hub.setColorAt(0, QColor("#697a91"));
            hub.setColorAt(.35, QColor("#273548"));
            hub.setColorAt(1, QColor("#080d15"));
            p.setPen(QPen(QColor("#9baac0"), 1));
            p.setBrush(hub);
            p.drawEllipse(platter.center(), d*.17, d*.17);
            // Visible ARECSON brand medallion: a custom A emblem plus wordmark.
            // Drawn as vector strokes/text so it scales cleanly with either platter.
            const QPointF hubCentre = platter.center();
            const qreal logoScale = d * .17;
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(QColor("#70ead7"), qMax(1.6, d * .009),
                          Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            QPolygonF emblem;
            emblem << QPointF(hubCentre.x() - logoScale*.48, hubCentre.y() - logoScale*.10)
                    << QPointF(hubCentre.x(), hubCentre.y() - logoScale*.88)
                    << QPointF(hubCentre.x() + logoScale*.48, hubCentre.y() - logoScale*.10);
            p.drawPolyline(emblem);
            p.drawLine(QPointF(hubCentre.x() - logoScale*.27, hubCentre.y() - logoScale*.39),
                       QPointF(hubCentre.x() + logoScale*.27, hubCentre.y() - logoScale*.39));
            p.setPen(QColor("#f1fbff"));
            QFont brandFont("Sans Serif", qMax(6, qRound(d * .034)), QFont::Black);
            brandFont.setLetterSpacing(QFont::AbsoluteSpacing, .55);
            p.setFont(brandFont);
            p.drawText(QRectF(hubCentre.x() - d*.145, hubCentre.y() + d*.005,
                              d*.29, d*.075), Qt::AlignCenter, "ARECSON");
            p.setPen(QPen(QColor("#6ce2d0"), 2.2));
            p.drawArc(platter.adjusted(d*.025,d*.025,-d*.025,-d*.025), 30*16, 95*16);
            p.restore();
        }

        // Two independent glass spectrum windows in the former speaker zone.
        const qreal half = (rail.width() - 18) / 2.0;
        for (int side = 0; side < 2; ++side) {
            QRectF window(rail.left() + 8 + side * (half + 2), rail.top() + 7,
                          half - 4, rail.height() - 14);
            p.setPen(QPen(QColor("#31465c"), 1));
            p.setBrush(QColor(3, 10, 18, 220));
            p.drawRoundedRect(window, 5, 5);
            // Keep the glass windows clean: no floating A/B glyphs or
            // orange divider at the boundary between the two frequency scales.
        }

        // Draw the controls as part of the faceplate while leaving the real
        // Qt widgets above them as transparent, fully interactive hit zones.
        for (QDial *dial : findChildren<QDial*>()) {
            if (!dial->isVisible()) continue;
            const QPoint origin = dial->mapTo(this, QPoint(0, 0));
            const qreal side = qMin(dial->width(), dial->height()) * .88;
            QRectF r(origin.x() + (dial->width()-side)/2,
                     origin.y() + (dial->height()-side)/2, side, side);
            // Deep cast shadow, machined retaining ring and raised metal cap.
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0,0,0,190));
            p.drawEllipse(r.translated(0, side*.075).adjusted(-side*.025,-side*.015,side*.025,side*.025));
            QRadialGradient bezel(r.center(), side*.66, r.center()-QPointF(side*.18,side*.22));
            bezel.setColorAt(0,QColor("#aeb8c2"));
            bezel.setColorAt(.28,QColor("#525b65"));
            bezel.setColorAt(.72,QColor("#171c21"));
            bezel.setColorAt(1,QColor("#050607"));
            p.setPen(QPen(QColor("#bac3cc"),1.0));
            p.setBrush(bezel);
            p.drawEllipse(r.adjusted(-side*.025,-side*.025,side*.025,side*.025));
            QRadialGradient knob(r.center()-QPointF(side*.10,side*.14), side*.72);
            knob.setColorAt(0,QColor("#626b73"));
            knob.setColorAt(.20,QColor("#3a424a"));
            knob.setColorAt(.58,QColor("#20262c"));
            knob.setColorAt(.88,QColor("#0c1014"));
            knob.setColorAt(1,QColor("#050709"));
            p.setPen(QPen(QColor("#89939c"),1.0));
            p.setBrush(knob);
            p.drawEllipse(r);
            p.setPen(QPen(QColor(220,230,240,65),.8));
            p.setBrush(Qt::NoBrush);
            p.drawArc(r.adjusted(side*.07,side*.07,-side*.07,-side*.07),35*16,105*16);
            p.setPen(QPen(QColor("#090c10"),1.0));
            p.drawEllipse(r.adjusted(side*.15,side*.15,-side*.15,-side*.15));
            const qreal fraction = dial->maximum() > dial->minimum()
                ? qreal(dial->value()-dial->minimum()) / (dial->maximum()-dial->minimum()) : .5;
            const qreal angleDegrees = 135.0 + fraction * 270.0;
            const qreal angle = angleDegrees * 3.141592653589793 / 180.0;
            const QPointF c = r.center();

            // Ten clear scale marks make the rotary position readable at a glance.
            for (int mark = 0; mark <= 10; ++mark) {
                const qreal a = (135.0 + mark * 27.0) * 3.141592653589793 / 180.0;
                const qreal outer = side * .49;
                const qreal innerMark = side * (mark % 5 == 0 ? .405 : .435);
                p.setPen(QPen(mark % 5 == 0 ? QColor("#dce5f2") : QColor("#8796aa"),
                              mark % 5 == 0 ? 1.5 : 1.0, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(c.x()+std::cos(a)*innerMark, c.y()+std::sin(a)*innerMark),
                           QPointF(c.x()+std::cos(a)*outer, c.y()+std::sin(a)*outer));
            }

            // Bright white engraved index with a restrained internal glow.
            const QPointF pointer(c.x()+std::cos(angle)*side*.34,
                                 c.y()+std::sin(angle)*side*.34);
            p.setPen(QPen(QColor(235,247,255,55), 8.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(c, pointer);
            p.setPen(QPen(QColor("#f4fbff"), 2.5, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(c, pointer);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#ffffff"));
            p.drawEllipse(pointer, qMax<qreal>(1.8, side*.026), qMax<qreal>(1.8, side*.026));

            QString dialLabel;
            const QString dialName = dial->objectName();
            if (dialName.contains("LEVEL")) dialLabel = "LEVEL";
            else if (dialName.contains("HIGH")) dialLabel = "HIGH";
            else if (dialName.contains("LOW")) dialLabel = "LOW";
            else if (dialName.contains("FILTER")) dialLabel = "FILTER";
            else if (dialName == "physicalMasterGain") dialLabel = "MASTER";
            else if (dialName == "physicalCueGain") dialLabel = "CUE GAIN";
            else if (dialName == "physicalBrowseDial") dialLabel = "BROWSE";
            // Dial names remain available as tooltips. Painting a caption
            // beneath every tiny knob made adjacent channel strips collide.
        }

        for (QSlider *slider : findChildren<QSlider*>()) {
            if (!slider->isVisible()) continue;
            const QString name = slider->objectName();
            if (name != "pitchFader" && name != "physicalChannelFaderA" &&
                name != "physicalChannelFaderB" && name != "physicalCrossfader") continue;
            const QPoint origin = slider->mapTo(this, QPoint(0, 0));
            QRectF r(origin.x(), origin.y(), slider->width(), slider->height());
            if (slider->orientation() == Qt::Vertical) {
                const qreal cx = r.center().x();
                p.setPen(QPen(QColor("#050a11"), 7, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(cx,r.top()+7), QPointF(cx,r.bottom()-7));
                p.setPen(QPen(QColor("#71839a"), 1.2));
                p.drawLine(QPointF(cx,r.top()+7), QPointF(cx,r.bottom()-7));
                if (name == "pitchFader") {
                    for (int mark = -8; mark <= 8; mark += 2) {
                        const qreal markY = r.bottom()-7-
                            qreal(mark-slider->minimum())/(slider->maximum()-slider->minimum())*(r.height()-14);
                        const bool centreMark = mark == 0;
                        p.setPen(QPen(centreMark ? QColor("#6ce2d0") : QColor("#8494aa"),
                                      centreMark ? 2.0 : 1.0));
                        p.drawLine(QPointF(cx-(centreMark ? 10 : 6), markY),
                                   QPointF(cx+(centreMark ? 10 : 6), markY));
                    }
                }
                const qreal f = slider->maximum() > slider->minimum()
                    ? qreal(slider->value()-slider->minimum())/(slider->maximum()-slider->minimum()) : .5;
                const qreal y = r.bottom()-7-f*(r.height()-14);
                QLinearGradient cap(r.left()+3,y-9,r.right()-3,y+9);
                cap.setColorAt(0,QColor("#d5deeb"));
                cap.setColorAt(.45,QColor("#596a80"));
                cap.setColorAt(1,QColor("#263449"));
                p.setPen(QPen(QColor("#aab8ca"),1));
                p.setBrush(cap);
                p.drawRoundedRect(QRectF(cx-11,y-8,22,16),4,4);
                // The waveform/deck headers identify this channel; omit
                // tiny floating labels that overlap neighbouring controls.
            } else {
                const qreal cy = r.center().y();
                p.setPen(QPen(QColor("#050a11"), 7, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(r.left()+7,cy), QPointF(r.right()-7,cy));
                p.setPen(QPen(QColor("#71839a"), 1.2));
                p.drawLine(QPointF(r.left()+7,cy), QPointF(r.right()-7,cy));
                const qreal f = slider->maximum() > slider->minimum()
                    ? qreal(slider->value()-slider->minimum())/(slider->maximum()-slider->minimum()) : .5;
                const qreal x = r.left()+7+f*(r.width()-14);
                QLinearGradient cap(x-9,r.top()+3,x+9,r.bottom()-3);
                cap.setColorAt(0,QColor("#d5deeb"));
                cap.setColorAt(.45,QColor("#596a80"));
                cap.setColorAt(1,QColor("#263449"));
                p.setPen(QPen(QColor("#aab8ca"),1));
                p.setBrush(cap);
                p.drawRoundedRect(QRectF(x-8,cy-11,16,22),4,4);
                // Crossfader identity is available from its tooltip.
            }
        }

        for (QPushButton *button : findChildren<QPushButton*>()) {
            if (!button->isVisible()) continue;
            const QString object = button->objectName();
            if (!object.startsWith("physicalPad_") &&
                object != "physicalPadMode" && object != "play" &&
                object != "physicalSync" && object != "physicalCueReturn" &&
                object != "physicalCueMonitorA" && object != "physicalCueMonitorB") continue;
            const QPoint origin = button->mapTo(this, QPoint(0, 0));
            QRectF r(origin.x(), origin.y(), button->width(), button->height());
            const bool active = button->isChecked();
            QLinearGradient key(r.topLeft(), r.bottomRight());
            const bool cueMonitor = object == "physicalCueMonitorA" || object == "physicalCueMonitorB";
            const bool transport = object == "physicalSync" || object == "physicalCueReturn";
            const bool modeKey = object == "physicalPadMode";
            const bool disabled = !button->isEnabled();
            QColor accent = cueMonitor ? QColor("#ff62a5") :
                (object == "physicalCueReturn" ? QColor("#ffb176") : QColor("#62d9c8"));
            if (modeKey) {
                const QString mode = button->property("padMode").toString();
                if (mode == "HOT CUE") accent = QColor("#ff526c");
                else if (mode == "LOOP") accent = QColor("#ffbd5b");
                else if (mode == "SAMPLE") accent = QColor("#63b7ff");
                else accent = QColor("#b99aff");
            }
            key.setColorAt(0, active ? (cueMonitor ? QColor("#b62d70") : QColor("#57d9c8")) : (disabled ? QColor("#394252") : ((transport || modeKey) ? accent.darker(175) : QColor("#45536a"))));
            key.setColorAt(.12, active ? (cueMonitor ? QColor("#6c1b42") : QColor("#245e61")) : (disabled ? QColor("#222a37") : ((transport || modeKey) ? accent.darker(250) : QColor("#29374a"))));
            key.setColorAt(1, QColor("#101925"));
            const qreal keyRadius = cueMonitor ? r.width() * 0.5 : (object == "play" ? 7 : 5);
            // Soft underglow and translucent rubber cap with a lit inner edge.
            if (active && !disabled) {
                QColor glow=accent; glow.setAlpha(48);
                p.setPen(QPen(glow,5.0));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-1,-1,1,1),keyRadius+2,keyRadius+2);
            }
            p.setPen(QPen(QColor(0,0,0,210),2.6));
            p.setBrush(QColor("#050709"));
            p.drawRoundedRect(r.adjusted(0,2,0,3),keyRadius,keyRadius);
            p.setPen(QPen(disabled ? QColor("#566174") : ((transport || modeKey) ? accent : (active ? QColor("#8bfff0") : QColor("#71839a"))), 1.2));
            p.setBrush(key);
            p.drawRoundedRect(r.adjusted(1,1,-1,-1), keyRadius, keyRadius);
            p.setPen(QPen(active ? accent.lighter(155) : QColor(230,240,250,42),.8));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(3,3,-3,-3),qMax<qreal>(2,keyRadius-2),qMax<qreal>(2,keyRadius-2));
            p.setPen(active ? (cueMonitor ? QColor("#fff0f7") : QColor("#eafffb")) : QColor("#c2cede"));
            QFont keyFont("Sans Serif", qMax(7,qRound(r.height()*.28)), QFont::Bold);
            p.setFont(keyFont);
            const QString label = object == "play" ? "▶" :
                object == "physicalPadMode" ? "▦" :
                object == "physicalSync" ? "SYNC" :
                (object == "physicalCueReturn" || cueMonitor) ? "CUE" : button->text();
            p.drawText(r, Qt::AlignCenter, label);

            // Four red mode LEDs: exactly one follows the selected pad bank.
            // They are drawn as a moving indicator, never as four fixed lights.
            if (modeKey) {
                const int activeMode = qBound(0, button->property("padModeIndex").toInt(), 3);
                const qreal ledY = r.bottom() - 5.0;
                const qreal ledSpacing = 7.0;
                const qreal ledStart = r.center().x() - 1.5 * ledSpacing;
                for (int led = 0; led < 4; ++led) {
                    const QPointF centre(ledStart + led * ledSpacing, ledY);
                    p.setPen(Qt::NoPen);
                    p.setBrush(led == activeMode ? QColor("#ff263f") : QColor("#57202a"));
                    p.drawEllipse(centre, led == activeMode ? 2.2 : 1.35,
                                  led == activeMode ? 2.2 : 1.35);
                }
            }
        }

        // ARECSON signature engraved into the lower centre lip.
        p.setPen(QColor("#9cabc0"));
        QFont signature("Sans Serif", qMax(7, qRound(h * .013)), QFont::Bold);
        signature.setLetterSpacing(QFont::AbsoluteSpacing, 3.0);
        p.setFont(signature);
        p.drawText(QRectF(mixer.left(), inner.bottom()-10, mixer.width(), 9),
                   Qt::AlignCenter, "ARECSON");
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
                QColor color = i < 2 ? QColor("#258bff") : QColor("#ff263f");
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
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        // Keep QDial's native mouse/keyboard interaction, but let the
        // physical rotary control printed on the photo remain visible.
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
        setMinimumSize(300, 300);
        setMaximumSize(370, 370);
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
        // The faceplate owns the platter body; this live overlay rotates with
        // playback and remains responsive to touch/scratch without moving hit zones.
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal d = qMin(width(), height()) * .91;
        const QPointF c(width()/2.0, height()/2.0);
        const qreal a = markerAngle_ * 3.141592653589793 / 180.0;
        const QPointF inner(c.x()+std::cos(a)*d*.36, c.y()+std::sin(a)*d*.36);
        const QPointF outer(c.x()+std::cos(a)*d*.445, c.y()+std::sin(a)*d*.445);
        p.setPen(QPen(touched_ ? QColor("#ffbd78") : QColor("#6ce2d0"),
                      touched_ ? 3.2 : 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(inner, outer);
        p.setPen(Qt::NoPen);
        p.setBrush(touched_ ? QColor("#ffbd78") : QColor("#d9fff8"));
        p.drawEllipse(outer, 2.5, 2.5);

        // The hub and ARECSON medallion are painted once on the faceplate below.
        // Keep this overlay dedicated to the live rotation marker.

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
    resize(1440, 900);
    setMinimumSize(1100, 680);
    setAcceptDrops(true);
    setStyleSheet(R"(
        QMainWindow, QWidget { background:#0b0d0f; color:#e5e9ed; font-family:"DejaVu Sans"; }
        QGroupBox { border:1px solid #343a40; border-radius:7px; margin-top:11px; padding:7px; font-size:9px; font-weight:600; }
        QGroupBox::title { subcontrol-origin:margin; left:11px; padding:0 5px; color:#aeb8c2; font-size:9px; letter-spacing:1px; }
        QGroupBox#deckA, QGroupBox#deckB { background:#101316; border:1px solid #3b4248; }
        QGroupBox#deckA::title, QGroupBox#deckB::title { color:#d5dde4; }
        QPushButton { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #626a70,stop:0.06 #3b4248,stop:0.48 #242a2f,stop:0.92 #15191d,stop:1 #090b0d); border:1px solid #68727a; border-top:2px solid #a5afb7; border-bottom:3px solid #030405; border-radius:5px; padding:5px 8px; color:#e8edf1; font-size:9px; font-weight:700; }
        QPushButton:hover { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #7b858d,stop:0.12 #46515a,stop:1 #171d22); border-top-color:#d6e0e8; border-left-color:#8cabb7; border-right-color:#8cabb7; }
        QPushButton:pressed { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #080a0c,stop:1 #303940); border:1px solid #c1ccd4; border-top:1px solid #030405; border-bottom:2px solid #65747f; padding-top:7px; padding-bottom:3px; color:#ffffff; }
        /* Rubber keys use a restrained internal LED glow in their checked state. */
        QPushButton:checked { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #28665a,stop:0.45 #153c35,stop:1 #091d1a); border:2px solid #67f4d0; border-top:1px solid #b1fff0; border-bottom:2px solid #174b43; padding-top:5px; padding-bottom:3px; color:#effffb; }
        QPushButton#play { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffb18e,stop:0.12 #f07b52,stop:0.55 #c95132,stop:1 #702b20); border:1px solid #ffb18e; border-top:2px solid #ffd0b9; border-bottom:2px solid #4d1d18; color:#fff; } QPushButton#play:checked { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffcfad,stop:0.18 #f07b52,stop:1 #963d28); border:2px solid #ffd2ba; color:#fff; }
        QPushButton#load { background:#303b58; }
        QLabel#track { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:12px; color:#a99bff; }
        QLabel#activity { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:8px; color:#a99bff; }
        QSlider::groove:horizontal { height:5px; background:#252b30; border:1px solid #080a0c; border-radius:3px; }
        QSlider::handle:horizontal { background:#b9c3cb; width:14px; margin:-5px 0; border:1px solid #f0f4f7; border-radius:3px; }
        QSlider::groove:vertical { width:5px; background:#252b30; border:1px solid #080a0c; border-radius:3px; }
        QSlider::handle:vertical { background:#b9c3cb; height:14px; margin:0 -5px; border:1px solid #f0f4f7; border-radius:3px; }
        QComboBox { background:#171c20; border:1px solid #414a51; padding:5px 7px; border-radius:4px; font-size:9px; color:#e4e9ed; }
        QDial { background:qradialgradient(cx:0.35,cy:0.28,radius:0.85,fx:0.35,fy:0.28,stop:0 #626b72,stop:0.42 #343c42,stop:0.78 #171c20,stop:1 #07090a); border:2px solid #6b747b; border-radius:27px; }
        QComboBox:hover { border-color:#c3d0d8; }
        QSlider::handle:horizontal:hover, QSlider::handle:vertical:hover { background:#f0f5f8; border:1px solid #fff; }
        QTabWidget::pane { border:0; border-radius:0; top:0; background:transparent; }
        QTabBar::tab { background:#14191d; color:#87929b; border:1px solid #30383e; padding:7px 14px; margin-right:4px; border-top-left-radius:4px; border-top-right-radius:4px; font-size:9px; font-weight:700; }
        QTabBar::tab:selected { background:#252d32; color:#f1f5f7; border-bottom:2px solid #9edbd2; }
        QTabBar::tab:hover { color:#ffffff; background:#30393f; }
        QStatusBar { background:#080a0b; color:#aeb8bf; border-top:1px solid #30383e; }
    )");

    auto *root = new QWidget;
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(12, 9, 12, 9);
    layout->setSpacing(8);
    auto *multiView = new QStackedWidget;
    auto *libraryDock = new QDockWidget("BIBLIOTECA DE CANCIONES", this);
    libraryDock->setObjectName("musicLibraryDock");
    libraryDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    libraryDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    libraryDock->setMinimumWidth(240);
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
        connect(button, &QPushButton::clicked, this, [multiView, libraryDock, i] {
            if (i == 2) {
                libraryDock->show();
                libraryDock->raise();
            } else {
                // Keep the normal deck-information strip compact, but expand
                // the BPM / COLOR workspace when that dedicated view is selected.
                const bool bpmWorkspace = i == 3;
                multiView->setMinimumHeight(bpmWorkspace ? 250 : 100);
                multiView->setMaximumHeight(bpmWorkspace ? 380 : 120);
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
    console->setContentsMargins(8, 8, 8, 8);
    console->setSpacing(0);
    auto *deckA = buildDeck("DECK A", &leftDeck, &leftTrack, &leftVolume, &leftSeek, &leftTime);
    auto *deckB = buildDeck("DECK B", &rightDeck, &rightTrack, &rightVolume, &rightSeek, &rightTime);
    // Remove software-card captions: the surrounding shell represents one physical surface.
    deckA->setStyleSheet("QGroupBox#deckA{background:transparent;border:0;margin:0;padding:0;}");
    deckB->setStyleSheet("QGroupBox#deckB{background:transparent;border:0;margin:0;padding:0;}");
    // Symmetric broad decks flank a compact centre strip.
    console->addWidget(deckA, 9);
    auto *mixer = new QGroupBox("MEZCLADOR CENTRAL");
    auto *mixLayout = new QVBoxLayout(mixer);
    mixLayout->setContentsMargins(10, 18, 10, 12);
    mixLayout->setSpacing(8);

    // Physical centre section: browser/load controls above the two channel strips.
    // These are working shortcuts to the same deck loaders, not decorative buttons.
    auto *browseRow = new QHBoxLayout;
    browseRow->setSpacing(8);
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
    browseCaption->hide();
    browseCaption->setStyleSheet("color:#d7dce8;font-size:9px;font-weight:1000;letter-spacing:1px;background:transparent;border:0;");
    auto *browseDial = new PhotoDial;
    browseDial->setObjectName("physicalBrowseDial");
    browseDial->setRange(0, 0);
    browseDial->setNotchesVisible(false);
    browseDial->setStyleSheet("QDial{background:transparent;border:0;}");
    browseDial->setWrapping(false);
    browseDial->setFixedSize(42, 42);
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
    loadRow->setSpacing(8);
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
    gainRow->setSpacing(12);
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
    masterVolume->setMinimumSize(38,38);
    masterVolume->setMaximumSize(48,48);
    masterVolume->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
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
    cueVolume->setMinimumSize(38,38);
    cueVolume->setMaximumSize(48,48);
    cueVolume->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    cueVolume->setToolTip("Ganancia de auriculares · CUE GAIN");
    cueGainColumn->addWidget(cueVolume, 0, Qt::AlignHCenter);

    gainRow->addLayout(mainGainColumn, 1);
    gainRow->addLayout(cueGainColumn, 1);
    mixLayout->addLayout(gainRow);

    auto *channelRow = new QHBoxLayout;
    auto *pflRow = new QHBoxLayout;
    pflRow->setSpacing(10);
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
            pflButton->setFixedSize(30, 30);
            pflButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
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
            caption->hide();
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
            dial->setMinimumSize(32,32);
            dial->setMaximumSize(42,42);
            dial->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
            dial->setToolTip(label);
            auto *value = new QLabel("5");
            value->setAlignment(Qt::AlignHCenter);
            value->setStyleSheet("font-size:10px;color:#edf0fa;font-weight:800");
            value->hide(); // Numeric readout is not printed on the physical decal.
            cell->addWidget(caption);
            cell->addWidget(dial, 0, Qt::AlignHCenter);
            cell->addWidget(value);
            eqRow->addLayout(cell, 0);
        eqRow->setAlignment(cell, Qt::AlignHCenter);
            midiDials.insert(key + suffix, dial);
            connect(dial, &QDial::valueChanged, value, [value](int v) {
                value->setText(QString::number(v));
            });
            return dial;
        };

        auto *level = makeKnob("LEVEL", "LEVEL");
        // Match the physical panel legends: HIGH EQ and LOW EQ.
        // There is no MID knob on the Party Mix Live surface.
        auto *high = makeKnob("HIGH EQ", "HIGH");
        auto *low = makeKnob("LOW EQ", "LOW");
        // FILTER is a rotary control on the physical channel strip, not a
        // long vertical fader. Keep it in the same four-knob column.
        auto *filter = makeKnob("FILTER", "FILTER");
        filter->setToolTip("Filtro: centro neutro; extremos paso bajo / paso alto");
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
    crossTitle->setStyleSheet("color:transparent;background:transparent;border:0;");
    crossTitle->hide();
    mixLayout->addWidget(crossTitle);
    crossfader = new QSlider(Qt::Horizontal);
    crossfader->setObjectName("physicalCrossfader");
    crossfader->setStyleSheet("QSlider{background:transparent;} QSlider::groove:horizontal{background:transparent;border:0;height:12px;} QSlider::handle:horizontal{background:transparent;border:0;width:24px;height:20px;margin:-4px 0;}");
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
    console->addWidget(mixer, 3);
    console->addWidget(deckB, 9);
    // Keep the performance surface uncluttered; MIDI setup lives on its own tab.
    auto *workspace = new QTabWidget;
    workspace->setDocumentMode(true);
    workspace->setTabPosition(QTabWidget::North);
    auto *performancePage = new QWidget;
    controllerShell = new ControllerFaceplate(performancePage);
    controllerShell->setObjectName("arecsonControllerShell");
    controllerShell->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    controllerShell->setMinimumSize(900, 520);
    controllerShell->setMaximumHeight(720);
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
    for (QDial *control : controllerShell->findChildren<QDial*>())
        connect(control, &QDial::valueChanged, this, [refreshFaceplate](int) { refreshFaceplate(); });
    for (QSlider *control : controllerShell->findChildren<QSlider*>())
        connect(control, &QSlider::valueChanged, this, [refreshFaceplate](int) { refreshFaceplate(); });
    for (QPushButton *control : controllerShell->findChildren<QPushButton*>()) {
        connect(control, &QPushButton::toggled, this, [refreshFaceplate](bool) { refreshFaceplate(); });
        connect(control, &QPushButton::clicked, this, [refreshFaceplate](bool) { refreshFaceplate(); });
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
            if (!controllerShell->property(playingKey.toLatin1().constData()).toBool()) continue;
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

    auto *loopPage = new QWidget;
    auto *loopLayout = new QVBoxLayout(loopPage);
    loopLayout->setContentsMargins(14, 8, 14, 8);
    auto *loopHeading = new QLabel("CONTROL DE BUCLES");
    loopHeading->setStyleSheet("color:#c3b9ff;font-size:11px;font-weight:900;letter-spacing:1px;");
    auto *loopStatus = new QLabel("DECK A: SIN BUCLE  ·  DECK B: SIN BUCLE");
    loopStatus->setStyleSheet("color:#edf0fa;background:#0b0e16;border:1px solid #343b52;border-radius:6px;padding:8px;font-weight:800;");
    auto *loopControls = new QHBoxLayout;
    auto *loopDeck = new QComboBox;
    loopDeck->addItems({"DECK A", "DECK B"});
    loopControls->addWidget(loopDeck);
    for (double beats : {1.0, 2.0, 4.0, 8.0}) {
        auto *loopButton = new QPushButton(QString("%1 BEAT%2").arg(beats).arg(beats == 1.0 ? "" : "S"));
        loopControls->addWidget(loopButton);
        connect(loopButton, &QPushButton::clicked, this, [this, loopDeck, beats] {
            (loopDeck->currentIndex() == 0 ? &leftDeck : &rightDeck)->toggleBeatLoop(beats);
        });
    }
    auto *loopToggle = new QPushButton("ACTIVAR / DESACTIVAR BUCLE");
    loopControls->addWidget(loopToggle);
    connect(loopToggle, &QPushButton::clicked, this, [this, loopDeck] {
        (loopDeck->currentIndex() == 0 ? &leftDeck : &rightDeck)->toggleLoop();
    });
    auto *manualLoopControls = new QHBoxLayout;
    auto *loopIn = new QPushButton("MARCAR IN");
    auto *loopOut = new QPushButton("MARCAR OUT");
    loopIn->setToolTip("Fija el punto inicial del bucle manual en la posición actual.");
    loopOut->setToolTip("Fija el punto final y activa el bucle manual.");
    manualLoopControls->addWidget(loopIn);
    manualLoopControls->addWidget(loopOut);
    connect(loopIn, &QPushButton::clicked, this, [this, loopDeck] {
        (loopDeck->currentIndex() == 0 ? &leftDeck : &rightDeck)->setLoopIn();
        statusBar()->showMessage("Punto IN del bucle marcado.", 2500);
    });
    connect(loopOut, &QPushButton::clicked, this, [this, loopDeck] {
        (loopDeck->currentIndex() == 0 ? &leftDeck : &rightDeck)->setLoopOut();
        statusBar()->showMessage("Punto OUT del bucle manual aplicado si el punto IN era válido.", 3500);
    });
    loopLayout->addWidget(loopHeading);
    loopLayout->addWidget(loopStatus);
    loopLayout->addLayout(loopControls);
    loopLayout->addLayout(manualLoopControls);
    loopLayout->addStretch(1);
    // The loop controls live in a side dock; the upper display stays clear for the FX workspace.

    // Music library is embedded in the multifunction display, not a floating dock.
    auto *libraryPanel = new QWidget;
    auto *libraryLayout = new QVBoxLayout(libraryPanel);
    libraryLayout->setContentsMargins(8, 6, 8, 8);
    auto *librarySearch = new QLineEdit(libraryPanel);
    librarySearch->setObjectName("musicLibrarySearch");
    librarySearch->setPlaceholderText("Buscar canción...");
    librarySearch->setClearButtonEnabled(true);
    librarySearch->setStyleSheet("QLineEdit{background:#0b0e16;color:#edf0fa;border:1px solid #414968;border-radius:6px;padding:7px;}");
    libraryLayout->addWidget(librarySearch);
    // Compact two-row toolbar: keep every library action readable in a narrow dock.
    auto *libraryToolbar = new QGridLayout;
    libraryToolbar->setHorizontalSpacing(5);
    libraryToolbar->setVerticalSpacing(5);
    auto *addTracks = new QPushButton("AÑADIR");
    addTracks->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    auto *removeTracks = new QPushButton("QUITAR");
    removeTracks->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    auto *clearTracks = new QPushButton("VACIAR");
    clearTracks->setIcon(style()->standardIcon(QStyle::SP_DialogResetButton));
    auto *sortBpm = new QPushButton("BPM ↑");
    sortBpm->setToolTip("Ordena la biblioteca por BPM detectados; los temas pendientes o sin BPM quedan al final.");
    auto *targetDeck = new QComboBox;
    targetDeck->addItems({"DECK A", "DECK B"});
    auto *loadSelected = new QPushButton("CARGAR SELECCIÓN");
    loadSelected->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    for (QPushButton *button : {addTracks, removeTracks, clearTracks, sortBpm, loadSelected}) {
        button->setMinimumWidth(0);
        button->setMinimumHeight(30);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    libraryToolbar->addWidget(addTracks, 0, 0, 1, 2);
    libraryToolbar->addWidget(removeTracks, 0, 2, 1, 2);
    libraryToolbar->addWidget(clearTracks, 1, 0, 1, 2);
    libraryToolbar->addWidget(sortBpm, 1, 2, 1, 2);
    libraryToolbar->addWidget(new QLabel("Destino:"), 2, 0);
    libraryToolbar->addWidget(targetDeck, 2, 1);
    libraryToolbar->addWidget(loadSelected, 2, 2, 1, 2);
    libraryLayout->addLayout(libraryToolbar);
    auto *libraryEmptyState = new QLabel(
        "TU BIBLIOTECA ESTÁ VACÍA\n\nPulsa AÑADIR para importar tus canciones.\nLos BPM se analizarán automáticamente y aparecerán\ncon su color para ordenar y preparar cada mezcla.",
        libraryPanel);
    libraryEmptyState->setObjectName("libraryEmptyState");
    libraryEmptyState->setAlignment(Qt::AlignCenter);
    libraryEmptyState->setWordWrap(true);
    libraryEmptyState->setMinimumHeight(120);
    libraryEmptyState->setStyleSheet(
        "QLabel#libraryEmptyState{color:#9eacc2;background:#101827;"
        "border:1px dashed #465873;border-radius:8px;padding:18px;"
        "font-size:11px;font-weight:800;line-height:1.5;}");
    auto *trackLibrary = new TrackLibraryWidget(libraryPanel);
    // Empty state and song list share one stack: never split the library height
    // between two competing expanding widgets (which previously left a dead
    // black rectangle when the library was empty).
    auto *libraryContent = new QStackedWidget(libraryPanel);
    libraryContent->setObjectName("musicLibraryContent");
    libraryContent->addWidget(libraryEmptyState);
    libraryContent->addWidget(trackLibrary);
    libraryLayout->addWidget(libraryContent, 1);
    // Whole-library BPM analysis runs off the GUI thread. Results are matched
    // by canonical path so removing/reordering an item cannot leave a dangling pointer.
    QPointer<QListWidget> libraryGuard(trackLibrary);
    auto analyzeLibraryPath = [this, libraryGuard](const QString &path) {
        if (!libraryGuard || !QFileInfo::exists(path)) return;
        for (int i = 0; i < libraryGuard->count(); ++i) {
            auto *existing = libraryGuard->item(i);
            if (existing->data(Qt::UserRole).toString() == path &&
                existing->data(Qt::UserRole + 1).toFloat() > 0.0f) return;
        }
        QPointer<MainWindow> guard(this);
        QThreadPool::globalInstance()->start([guard, libraryGuard, path] {
            const TrackBpmAnalysis analysis = AudioEngine::analyzeTrackBpmFile(path.toStdString());
            if (!guard || !libraryGuard) return;
            QMetaObject::invokeMethod(guard, [guard, libraryGuard, path, bpm = analysis.bpm] {
                if (!guard || !libraryGuard) return;
                for (int row = 0; row < libraryGuard->count(); ++row) {
                    auto *item = libraryGuard->item(row);
                    if (item->data(Qt::UserRole).toString() != path) continue;
                    item->setData(Qt::UserRole + 1, bpm);
                    const QString name = QFileInfo(path).completeBaseName();
                    if (bpm >= 60.0f && bpm <= 200.0f) {
                        item->setText(QString("%1    ·    %2 BPM").arg(name).arg(qRound(bpm)));
                        const QString colour = bpm < 100.0f ? "#72a8ff" :
                            bpm < 120.0f ? "#64cce8" : bpm < 130.0f ? "#70d99a" :
                            bpm < 140.0f ? "#ffc36b" : "#dc8bff";
                        item->setForeground(QColor(colour));
                        item->setToolTip(QString("%1\nBPM detectados: %2").arg(path).arg(bpm, 0, 'f', 1));
                    } else {
                        item->setText(name + "    ·    BPM —");
                        item->setForeground(QColor("#9aa7ba"));
                        item->setToolTip(path + "\nBPM no detectados con suficiente confianza.");
                    }
                    break;
                }
            }, Qt::QueuedConnection);
        });
    };
    auto syncBrowseRange = [browseDial, trackLibrary] {
        const int maximum = qMax(0, trackLibrary->count() - 1);
        const QSignalBlocker blocker(browseDial);
        browseDial->setRange(0, maximum);
        if (trackLibrary->currentRow() >= 0)
            browseDial->setValue(trackLibrary->currentRow());
    };
    connect(browseDial, &QDial::valueChanged, this, [libraryDock, trackLibrary](int row) {
        if (row < 0 || row >= trackLibrary->count()) return;
        trackLibrary->setCurrentRow(row);
        libraryDock->show();
        libraryDock->raise();
    });
    trackLibrary->setMinimumHeight(0);
    trackLibrary->setMaximumHeight(410); // Unas diez filas visibles; el resto se recorre con la rueda.
    trackLibrary->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    trackLibrary->setUniformItemSizes(true);
    trackLibrary->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    trackLibrary->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    trackLibrary->setStyleSheet("QListWidget{background:#0b0e16;border:1px solid #343b52;border-radius:7px;color:#edf0fa;padding:4px;} QListWidget::item{padding:7px;border-bottom:1px solid #202638; min-height:26px;} QListWidget::item:selected{background:#493d70;color:white;}");
    auto updateLibraryContent = [trackLibrary, libraryContent] {
        libraryContent->setCurrentWidget(trackLibrary->count() == 0
            ? libraryContent->widget(0) : trackLibrary);
    };
    updateLibraryContent();
    connect(trackLibrary->model(), &QAbstractItemModel::rowsInserted, libraryContent,
            [updateLibraryContent](const QModelIndex &, int, int) { updateLibraryContent(); });
    connect(trackLibrary->model(), &QAbstractItemModel::rowsRemoved, libraryContent,
            [updateLibraryContent](const QModelIndex &, int, int) { updateLibraryContent(); });
    connect(trackLibrary->model(), &QAbstractItemModel::modelReset, libraryContent,
            updateLibraryContent);
    auto *leftTabs = new QTabWidget(libraryDock);
    leftTabs->setObjectName("arecsonLeftWorkspaceTabs");
    leftTabs->setDocumentMode(true);
    leftTabs->setMovable(false);
    leftTabs->setStyleSheet(
        "QTabWidget::pane{border:1px solid #344158;background:#111925;}"
        "QTabBar::tab{background:#1b2636;color:#9eafc6;padding:8px 9px;font-size:9px;font-weight:900;border:1px solid #344158;}"
        "QTabBar::tab:selected{background:#354866;color:#ffffff;border-bottom:2px solid #59d8cb;}");
    leftTabs->addTab(libraryPanel, "MÚSICA");
    libraryDock->setWidget(leftTabs);
    connect(librarySearch, &QLineEdit::textChanged, trackLibrary, [trackLibrary](const QString &query) {
        const QString needle = query.trimmed();
        for (int i = 0; i < trackLibrary->count(); ++i) {
            auto *item = trackLibrary->item(i);
            item->setHidden(!needle.isEmpty() &&
                !item->text().contains(needle, Qt::CaseInsensitive) &&
                !item->data(Qt::UserRole).toString().contains(needle, Qt::CaseInsensitive));
        }
    });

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
    waveformRailLayout->setSpacing(8);
    auto makeWaveformLane = [waveformRail](const QString &deckName, WaveformWidget *waveform,
                                            QLabel *trackLabel, const QString &accent) {
        auto *lane = new QFrame(waveformRail);
        lane->setObjectName(deckName == "DECK A" ? "waveformLaneA" : "waveformLaneB");
        lane->setStyleSheet(QString("QFrame#waveformLane%1{background:#0d1421;border:1px solid %2;border-radius:8px;}")
                            .arg(deckName == "DECK A" ? "A" : "B", accent));
        auto *laneLayout = new QVBoxLayout(lane);
        laneLayout->setContentsMargins(9, 6, 9, 7);
        laneLayout->setSpacing(4);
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
            waveform->setMinimumHeight(82);
            waveform->setMaximumHeight(112);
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

    layout->addWidget(waveformRail, 0);
    layout->addWidget(multiView, 0);
    layout->addWidget(workspace, 1);

    setCentralWidget(root);
    // Keep the left library/tools dock deliberately narrow so the controller
    // receives most of the horizontal workspace.
    addDockWidget(Qt::LeftDockWidgetArea, libraryDock);
    resizeDocks({libraryDock}, {270}, Qt::Horizontal);
    // Unified right-side performance workspace: the Numark controller itself
    // remains untouched. The dock only adds software tools around it.
    // All performance tools share the library's left-hand tab column.
    leftTabs->addTab(loopPage, "LOOPS");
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
    leftTabs->addTab(lightsPage, "LUCES");
    libraryDock->setWindowTitle("ARECSON · BIBLIOTECA Y PERFORMANCE");
    resizeDocks({libraryDock}, {330}, Qt::Horizontal);
    auto persistLibrary = [trackLibrary] {
        QStringList paths;
        for (int i = 0; i < trackLibrary->count(); ++i)
            paths << trackLibrary->item(i)->data(Qt::UserRole).toString();
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.setValue("musicLibrary/paths", paths);
    };
    // Restore the user's library between launches, skipping files that have moved or been deleted.
    {
        QSettings settings("ARECSON", "DJ STUDIO");
        const QStringList savedPaths = settings.value("musicLibrary/paths").toStringList();
        for (const QString &path : savedPaths) {
            if (!QFileInfo::exists(path)) continue;
            auto *item = new QListWidgetItem(QFileInfo(path).completeBaseName() + "    ·    ANALIZANDO BPM…", trackLibrary);
            item->setData(Qt::UserRole, path);
            item->setData(Qt::UserRole + 1, 0.0f);
            item->setToolTip(path);
            analyzeLibraryPath(path);
        }
        persistLibrary();
        syncBrowseRange();
    }
    auto addLibraryFiles = [this, trackLibrary, persistLibrary, syncBrowseRange, analyzeLibraryPath] {
        const QStringList files = QFileDialog::getOpenFileNames(this, "Añadir canciones a la biblioteca", QString(),
            "Audio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac);;Todos los archivos (*)");
        for (const QString &path : files) {
            bool exists = false;
            for (int i = 0; i < trackLibrary->count(); ++i)
                if (trackLibrary->item(i)->data(Qt::UserRole).toString() == path) { exists = true; break; }
            if (exists) continue;
            auto *item = new QListWidgetItem(QFileInfo(path).completeBaseName() + "    ·    ANALIZANDO BPM…", trackLibrary);
            item->setData(Qt::UserRole, path);
            item->setData(Qt::UserRole + 1, 0.0f);
            item->setToolTip(path);
            analyzeLibraryPath(path);
        }
        persistLibrary();
        syncBrowseRange();
    };
    connect(addTracks, &QPushButton::clicked, this, addLibraryFiles);
    connect(removeTracks, &QPushButton::clicked, this, [trackLibrary, persistLibrary, syncBrowseRange] {
        const auto selected = trackLibrary->selectedItems();
        for (auto *item : selected) delete trackLibrary->takeItem(trackLibrary->row(item));
        persistLibrary();
        syncBrowseRange();
    });
    connect(clearTracks, &QPushButton::clicked, this, [trackLibrary, persistLibrary, syncBrowseRange] {
        trackLibrary->clear();
        persistLibrary();
        syncBrowseRange();
    });
    connect(sortBpm, &QPushButton::clicked, this, [trackLibrary, sortBpm, descending = true]() mutable {
        descending = !descending;
        QList<QListWidgetItem*> items;
        while (trackLibrary->count() > 0) items.push_back(trackLibrary->takeItem(0));
        std::stable_sort(items.begin(), items.end(), [descending](const QListWidgetItem *a, const QListWidgetItem *b) {
            const float av = a->data(Qt::UserRole + 1).toFloat();
            const float bv = b->data(Qt::UserRole + 1).toFloat();
            const bool validA = av >= 60.0f && av <= 200.0f;
            const bool validB = bv >= 60.0f && bv <= 200.0f;
            if (validA != validB) return validA;
            if (!validA) return a->text().compare(b->text(), Qt::CaseInsensitive) < 0;
            return descending ? av > bv : av < bv;
        });
        for (auto *item : items) trackLibrary->addItem(item);
        sortBpm->setText(descending ? "ORDENAR BPM ↓" : "ORDENAR BPM ↑");
    });
    auto loadLibraryItem = [this, trackLibrary, targetDeck] (QListWidgetItem *item) {
        if (!item) return;
        const QString path = item->data(Qt::UserRole).toString();
        if (!QFileInfo::exists(path)) {
            statusBar()->showMessage("El archivo ya no existe. Elimínalo de la biblioteca y vuelve a añadirlo.", 5000);
            return;
        }
        const bool deckA = targetDeck->currentIndex() == 0;
        Deck *deck = deckA ? &leftDeck : &rightDeck;
        WaveformWidget *waveform = deckA ? leftWaveform : rightWaveform;
        if (waveform) waveform->loadFile(path);
        deck->load(QUrl::fromLocalFile(path));
        statusBar()->showMessage(QString("Cargado en %1: %2").arg(deckA ? "DECK A" : "DECK B", QFileInfo(path).fileName()), 4000);
    };
    connect(loadSelected, &QPushButton::clicked, this, [trackLibrary, loadLibraryItem] {
        loadLibraryItem(trackLibrary->currentItem());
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
    connect(positionTimer, &QTimer::timeout, this, [this, multiTrackA, multiTrackB, multiTimeA, multiTimeB, railTrackA, railTrackB, railTimeA, railTimeB, loopStatus, recordingButton, recordingTime, recordIndicator] {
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
        loopStatus->setText(QString("DECK A: %1  ·  DECK B: %2").arg(leftDeck.loopActive() ? "BUCLE ACTIVO" : "SIN BUCLE", rightDeck.loopActive() ? "BUCLE ACTIVO" : "SIN BUCLE"));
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

    // Provisional community-compatible Party Mix Live map. The addresses
    // are a starting point only (not hardware-verified on this unit); users
    // can replace any entry through MIDI Learn. Never overwrite a learned map.
    if (settings.value("midi/partyMixLiveExperimentalProfileVersion", 0).toInt() < 1) {
        const QPair<QString, QString> candidateProfile[] = {
            {"PLAY_A","144:0"},{"PLAY_B","145:0"},
            {"CUE_A","144:1"},{"CUE_B","145:1"},
            {"SYNC_A","144:2"},{"SYNC_B","145:2"},
            {"JOG_TOUCH_A","144:6"},{"JOG_TOUCH_B","145:6"},
            {"JOG_A","176:6"},{"JOG_B","177:6"},
            {"PITCH_A","176:9"},{"PITCH_B","177:9"},
            {"CROSSFADER","191:8"},{"MASTER","191:10"},
            {"CUE_VOLUME","191:12"},{"CUE_MIX","191:13"},
            {"LEVEL_A","176:23"},{"LEVEL_B","177:23"},
            {"HIGH_A","176:24"},{"HIGH_B","177:24"},
            {"LOW_A","176:25"},{"LOW_B","177:25"},
            {"VOLUME_A","176:28"},{"VOLUME_B","177:28"},
            {"CUE_MONITOR_A","144:27"},{"CUE_MONITOR_B","145:27"},
            {"HOTCUE_A1","148:20"},{"HOTCUE_A2","148:21"},
            {"HOTCUE_A3","148:22"},{"HOTCUE_A4","148:23"},
            {"HOTCUE_B1","149:20"},{"HOTCUE_B2","149:21"},
            {"HOTCUE_B3","149:22"},{"HOTCUE_B4","149:23"}
        };
        bool installedCandidate = false;
        for (const auto &entry : candidateProfile) {
            if (settings.value("midi/" + entry.first).toString().isEmpty()) {
                midiMap.insert(entry.first, entry.second);
                settings.setValue("midi/" + entry.first, entry.second);
                installedCandidate = true;
            }
        }
        settings.setValue("midi/partyMixLiveExperimentalProfileVersion", 1);
        settings.sync();
        if (installedCandidate && midiActivity)
            midiActivity->setText("PERFIL MIDI PROVISIONAL CARGADO · comprueba cada control; puedes reaprender cualquier asignación.");
    }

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
    auto *play = new QPushButton("PLAY"); play->setObjectName("play"); play->setMinimumHeight(32); play->setCheckable(true); play->setIcon(style()->standardIcon(QStyle::SP_MediaPlay)); play->setIconSize(QSize(19,19));
    play->setIcon(QIcon());
    play->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:checked,QPushButton:hover,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
    auto *pause = new QPushButton("PAUSA"); pause->setIcon(style()->standardIcon(QStyle::SP_MediaPause)); pause->setIconSize(QSize(17,17));
    auto *cue = new QPushButton("CUE AURICULARES");
    cue->setObjectName(deck == &leftDeck ? "physicalCueMonitorA" : "physicalCueMonitorB");
    cue->setCheckable(true);
    cue->setIcon(style()->standardIcon(QStyle::SP_MediaSeekBackward));
    cue->setIconSize(QSize(17,17));
    cue->setToolTip("Activa o desactiva la preescucha de este deck en auriculares");
    cue->setStyleSheet("QPushButton{background:#241522;color:#ff8cbd;border:1px solid #8e3b68;border-radius:5px;font-weight:900;} QPushButton:checked{background:#ed4b91;color:#190711;border:2px solid #ffb5d5;} QPushButton:pressed{background:#f0448a;color:#180711;}");
    auto *returnCue = new QPushButton("");
    returnCue->setObjectName("physicalCueReturn");
    returnCue->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:hover,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
    returnCue->setToolTip("Detiene el deck y vuelve al punto CUE guardado");
    auto *sync = new QPushButton("SYNC");
    sync->setObjectName("physicalSync");
    sync->setEnabled(true);
    sync->setToolTip("SYNC: iguala el tempo y alinea la fase de los golpes detectados con el otro deck.");
    sync->setMinimumSize(66, 48);
    sync->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sync->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:disabled{background:transparent;color:transparent;border:0;}");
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
        control->setFixedSize(76, 42);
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
    jog->setTouchCallback([deck](bool touched) {
        if (!touched) deck->setJogRate(0.0f);
        deck->setJogTouch(touched);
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
    padModeButton->setFixedSize(42, 32);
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
        padModeButton->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:pressed{background:transparent;color:transparent;border:0;}");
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
    // Four individual landscape-rectangle pads in a 2 × 2 bank, matching the physical face.
    pads->setSpacing(6);
    pads->setContentsMargins(2, 2, 2, 2);
    QList<QPushButton*> padButtons;
    for (int i=0; i<4; ++i) {
        auto *pad = new QPushButton(QString::number(i+1));
        pad->setObjectName(QString("physicalPad_%1_%2").arg(deck == &leftDeck ? "A" : "B").arg(i + 1));
        pad->setCheckable(true);
        pad->setMinimumSize(58, 46);
        pad->setMaximumSize(92, 70);
        pad->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        pad->setStyleSheet("QPushButton{background:transparent;border:0;border-radius:0;color:transparent;padding:0;} QPushButton:hover,QPushButton:checked,QPushButton:pressed,QPushButton:disabled{background:transparent;border:0;color:transparent;}");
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
                // The four physical pads select/toggle the four DSP FX units.
                if (pad->isChecked()) {
                    if (*fxSelected == i + 1) {
                        *fxSelected = 0;
                        deck->setFx(0, 0.0f, *fxParameter);
                        pad->setChecked(false);
                    } else {
                        *fxSelected = i + 1;
                        deck->setFx(*fxSelected, *fxWet, *fxParameter);
                        for (int p = 0; p < 4; ++p)
                            if (p != i) padButtons.at(p)->setChecked(false);
                    }
                } else if (*fxSelected == i + 1) {
                    *fxSelected = 0;
                    deck->setFx(0, 0.0f, *fxParameter);
                }
            }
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
                static const QStringList effectLabels = {"FX 1", "FX 2", "FX 3", "FX 4"};
                static const QStringList effectTips = {
                    "FX 1 · ECHO con realimentación ajustable. Pulsa de nuevo para apagar.",
                    "FX 2 · REVERB con cola ajustable. Pulsa de nuevo para apagar.",
                    "FX 3 · FLANGER con velocidad de modulación ajustable. Pulsa de nuevo para apagar.",
                    "FX 4 · PHASER con profundidad ajustable. Pulsa de nuevo para apagar."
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
        {"1/2", 0.5}, {"1", 1.0}, {"2", 2.0}, {"4", 4.0}, {"8", 8.0}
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
    jog->setMinimumSize(300, 300);
    jog->setMaximumSize(370, 370);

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
    bpmBadgeTimer->setInterval(400);
    connect(bpmBadgeTimer, &QTimer::timeout, bpmBadge, [deck, bpmBadge] {
        const float tempo = deck->bpm();
        const bool valid = tempo >= 60.0f && tempo <= 200.0f;
        bpmBadge->setText(valid ? QString::number(qRound(tempo)) : "—");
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
    deckSurfaceLayout->addLayout(platterRow, 3);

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
    else if (action == "CUE_A" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
    }
    else if (action == "PLAY_B" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
        else rightDeck.play();
    }
    else if ((action == "SYNC_A" || action == "SYNC_B") && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
    }
    else if (action == "CUE_B" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->click();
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
    else if ((action.startsWith("HOTCUE_A") || action.startsWith("HOTCUE_B")) && pressed) {
        // Route physical pads through the same mode-aware button handler as a mouse click.
        if (QPushButton *button = midiButtons.value(action)) button->click();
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
    // The software workspace is wider than the physical controller silhouette.
    // Keep the faceplate responsive to the available desktop width; do not
    // lock its width to the hardware's aspect ratio or leave unused side space.
    if (controllerShell) {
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
