#include "MainWindow.h"
#include <QFileDialog>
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
#include <QTextBrowser>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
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
#include <QSignalBlocker>
#include <QDockWidget>
#include <QStackedWidget>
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

class ControllerPhotoFrame final : public QFrame
{
public:
    explicit ControllerPhotoFrame(QWidget *parent = nullptr) : QFrame(parent)
    {
        setFrameShape(QFrame::NoFrame);
        photo_.load(":/branding/controller-photo.jpg");
        if (!photo_.isNull()) {
            const QPixmap rotated = photo_.transformed(QTransform().rotate(90), Qt::SmoothTransformation);
            // The source is a portrait phone photo. Crop to the controller body,
            // excluding the desk, laptop and loose cables around its edges.
            const QRect bodyRect(qRound(rotated.width() * 0.158), 0,
                                 qRound(rotated.width() * 0.673), rotated.height());
            photo_ = rotated.copy(bodyRect);
        }
        setAttribute(Qt::WA_OpaquePaintEvent);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(8, 10, 18));
        if (!photo_.isNull())
            painter.drawPixmap(rect(), photo_);
    }
private:
    QPixmap photo_;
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
        // Size the platter from available deck geometry instead of a fixed pixel rectangle.
        setMinimumSize(200, 200);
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
            markerAngle_ = std::fmod(markerAngle_ + 6.534, 360.0);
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
        // The controller photograph is the visible skin. Keep this widget
        // as an invisible hit target so mouse scratch/touch handling remains
        // active without painting a second, artificial platter over the photo.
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
        connect(timer, &QTimer::timeout, this, qOverload<>(&FrequencyLinesWidget::update));
        timer->start(33);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        // Transparent spectrum overlay: the physical photograph remains visible beneath it.
        const QRectF area = rect().adjusted(10, 7, -10, -17);
        p.setPen(QPen(QColor("#263149"), 1));
        for (int i=1;i<4;++i) p.drawLine(QPointF(area.left(),area.top()+area.height()*i/4.0), QPointF(area.right(),area.top()+area.height()*i/4.0));
        const int bands=8; QPolygonF line;
        for(int i=0;i<bands;++i){
            const float level=std::clamp(source_(i),0.0f,1.0f);
            const qreal x=area.left()+area.width()*i/(bands-1);
            const qreal y=area.bottom()-level*area.height();
            line << QPointF(x,y);
            p.setPen(Qt::NoPen); p.setBrush(QColor("#a99bff"));
            p.drawEllipse(QPointF(x,y),2.8,2.8);
        }
        p.setPen(QPen(QColor("#ff946e"),2.2)); p.setBrush(Qt::NoBrush); p.drawPolyline(line);
        p.setPen(QColor("#8992aa")); p.setFont(QFont("Sans Serif",8,QFont::DemiBold));
        p.drawText(QRectF(8,height()-16,width()-16,13),Qt::AlignLeft,"55 Hz");
        p.drawText(QRectF(8,height()-16,width()-16,13),Qt::AlignHCenter,"440 Hz");
        p.drawText(QRectF(8,height()-16,width()-16,13),Qt::AlignRight,"7 kHz");
    }
private:
    std::function<float(int)> source_;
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
    auto *programMenu = menuBar()->addMenu("PROGRAMA");
    auto *recordAction = programMenu->addAction("Grabar sesión en WAV…");
    connect(recordAction, &QAction::triggered, this, [this] {
        if (engine.isRecording()) {
            engine.stopRecording();
            statusBar()->showMessage("Finalizando grabación WAV…", 5000);
            return;
        }
        const QString suggested = QDir::homePath() + "/ARECSON_Sesion_" +
            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".wav";
        const QString path = QFileDialog::getSaveFileName(this, "Guardar grabación de la sesión",
            suggested, "Audio WAV estéreo (*.wav)");
        if (path.isEmpty()) return;
        if (!engine.startRecording(path.toStdString())) {
            QMessageBox::warning(this, "Grabación", "No se pudo iniciar la grabación. Comprueba si ya hay una sesión grabándose.");
            return;
        }
        statusBar()->showMessage("Preparando grabación WAV estéreo…", 5000);
    });
    auto *stopRecordAction = programMenu->addAction("Detener grabación");
    connect(stopRecordAction, &QAction::triggered, this, [this] {
        engine.stopRecording();
        statusBar()->showMessage("Finalizando y guardando la grabación…", 5000);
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
    addKeyboardAction("Deck A — Pad 1", QKeySequence("Q"), [this] { leftDeck.triggerHotCue(0); });
    addKeyboardAction("Deck A — Pad 2", QKeySequence("W"), [this] { leftDeck.triggerHotCue(1); });
    addKeyboardAction("Deck A — Pad 3", QKeySequence("E"), [this] { leftDeck.triggerHotCue(2); });
    addKeyboardAction("Deck A — Pad 4", QKeySequence("R"), [this] { leftDeck.triggerHotCue(3); });
    keyboardMenu->addSeparator();
    addKeyboardAction("Deck B — Pad 1", QKeySequence("U"), [this] { rightDeck.triggerHotCue(0); });
    addKeyboardAction("Deck B — Pad 2", QKeySequence("I"), [this] { rightDeck.triggerHotCue(1); });
    addKeyboardAction("Deck B — Pad 3", QKeySequence("O"), [this] { rightDeck.triggerHotCue(2); });
    addKeyboardAction("Deck B — Pad 4", QKeySequence("P"), [this] { rightDeck.triggerHotCue(3); });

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
    auto *resetMappings = keyboardMenu->addAction("Restablecer teclado y borrar mapeos MIDI…");
    connect(resetMappings, &QAction::triggered, this, [this] {
        const auto answer = QMessageBox::question(this, "Restablecer asignaciones",
            "Se restaurarán los atajos de teclado originales y se borrarán los mapeos MIDI aprendidos. "
            "Los controles MIDI deberán volver a asignarse usando APRENDER MIDI. "
            "No se aplicará ningún mapa de fábrica no verificado. ¿Continuar?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;

        QSettings settings("ARECSON", "DJ STUDIO");
        settings.remove("keyboard");
        settings.remove("midi");
        settings.sync();
        for (auto it = keyboardActions.begin(); it != keyboardActions.end(); ++it) {
            const QString factory = it.value()->property("factoryShortcut").toString();
            it.value()->setShortcut(QKeySequence::fromString(factory, QKeySequence::PortableText));
        }

        midiMap.clear();
        learningAction.clear();
        if (midiActivity)
            midiActivity->setText("MIDI SIN ASIGNAR · USA APRENDER MIDI PARA CADA CONTROL");
        statusBar()->showMessage(
            "Atajos de teclado restaurados. Mapeos MIDI borrados: vuelve a aprender los controles reales.",
            7000);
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
              <div style="font-size:13px;letter-spacing:5px;color:#a99bff;font-weight:bold;">PROYECTO INDEPENDIENTE</div>
              <div style="font-size:16px;color:#ff946e;font-weight:bold;">VERSION 1.0 · 2026</div>
              <hr style="border:0;border-top:1px solid #414968;margin:24px 0;">
            </div>
            <h3 style="color:#c3b9ff;">Un proyecto creado para disfrutar aprendiendo.</h3>
            <p>Software DJ de dos decks desarrollado bajo el proyecto independiente ARECSON, con especial atención a la integración MIDI y a la Numark Party Mix Live.</p>
            <h3 style="color:#c3b9ff;">Créditos</h3>
            <p><b>Proyecto:</b> ARECSON PROJECT<br>
            <b>Aplicación:</b> ARECSON DJ STUDIO PRO<br>
            <b>Edición:</b> 1.0 · 2026<br>
            <b>Desarrollo:</b> Proyecto independiente ARECSON</p>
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
        QMainWindow, QWidget { background:#10131b; color:#edf0fa; }
        QGroupBox { border:1px solid #46506b; border-radius:9px; margin-top:11px; padding:7px; font-size:10px; font-weight:700; }
        QGroupBox::title { subcontrol-origin:margin; left:11px; padding:0 5px; color:#a99bff; font-size:10px; }
        QGroupBox#deckA, QGroupBox#deckB { background:#151a27; border:2px solid #414a64; }
        QGroupBox#deckA::title, QGroupBox#deckB::title { color:#c3b9ff; }
        QPushButton { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #59647a,stop:0.08 #3b465d,stop:0.48 #252e42,stop:0.92 #1b2232,stop:1 #111722); border:1px solid #65718a; border-top:2px solid #8490a8; border-bottom:2px solid #0a0e16; border-radius:6px; padding:5px 8px; color:#e8ecf7; font-size:10px; font-weight:700; }
        QPushButton:hover { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #697795,stop:0.12 #46536e,stop:1 #222c40); border-top-color:#b5c0d8; border-left-color:#9c8ce4; border-right-color:#9c8ce4; }
        QPushButton:pressed { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #151b28,stop:1 #303a50); border:1px solid #b8aaff; border-top:1px solid #111722; border-bottom:2px solid #8e7bd4; padding-top:7px; padding-bottom:3px; color:#ffffff; }
        /* A checkable control keeps a visible LED-like ON state until clicked again. */
        QPushButton:checked { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #245b49,stop:0.45 #173b32,stop:1 #10251f); border:2px solid #65f6bd; border-top:1px solid #a7ffdc; border-bottom:2px solid #247e5d; padding-top:5px; padding-bottom:3px; color:#eafff5; }
        QPushButton#play { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffb18e,stop:0.12 #f07b52,stop:0.55 #c95132,stop:1 #702b20); border:1px solid #ffb18e; border-top:2px solid #ffd0b9; border-bottom:2px solid #4d1d18; color:#fff; } QPushButton#play:checked { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffcfad,stop:0.18 #f07b52,stop:1 #963d28); border:2px solid #ffd2ba; color:#fff; }
        QPushButton#load { background:#303b58; }
        QLabel#track { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:12px; color:#a99bff; }
        QLabel#activity { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:8px; color:#a99bff; }
        QSlider::groove:horizontal { height:6px; background:#343b52; border-radius:3px; }
        QSlider::handle:horizontal { background:#a99bff; width:15px; margin:-5px 0; border-radius:7px; }
        QSlider::groove:vertical { width:6px; background:#343b52; border-radius:3px; }
        QSlider::handle:vertical { background:#a99bff; height:15px; margin:0 -5px; border-radius:7px; }
        QComboBox { background:#242a3d; border:1px solid #414968; padding:5px 7px; border-radius:5px; font-size:10px; }
        QDial { background:qradialgradient(cx:0.35,cy:0.28,radius:0.85,fx:0.35,fy:0.28,stop:0 #59647e,stop:0.42 #30394f,stop:0.78 #171d2b,stop:1 #090d15); border:2px solid #65718d; border-radius:27px; }
        QComboBox:hover { border-color:#a99bff; }
        QSlider::handle:horizontal:hover, QSlider::handle:vertical:hover { background:#d0c7ff; border:1px solid #fff; }
        QTabWidget::pane { border:1px solid #343d55; border-radius:10px; top:-1px; background:#10131b; }
        QTabBar::tab { background:#1b2130; color:#8992aa; border:1px solid #343d55; padding:7px 14px; margin-right:4px; border-top-left-radius:5px; border-top-right-radius:5px; font-size:10px; font-weight:800; }
        QTabBar::tab:selected { background:#30304a; color:#e7e2ff; border-bottom:2px solid #a99bff; }
        QTabBar::tab:hover { color:#ffffff; background:#292f43; }
        QStatusBar { background:#0b0e16; color:#aeb6ca; border-top:1px solid #343b52; }
    )");

    auto *root = new QWidget;
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(12, 9, 12, 9);
    layout->setSpacing(8);
    auto *multiView = new QStackedWidget;
    multiView->setObjectName("multifunctionPanel");
    multiView->setMinimumHeight(145);
    multiView->setMaximumHeight(190);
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
    const QStringList multiNames = {"DECK A", "DECK B", "LOOP", "MÚSICA"};
    for (int i = 0; i < multiNames.size(); ++i) {
        auto *button = new QPushButton(multiNames.at(i));
        button->setCheckable(true);
        button->setMinimumHeight(32);
        button->setStyleSheet("QPushButton{background:#1b2130;color:#aeb6ca;border:1px solid #414968;border-radius:5px;padding:6px 12px;font-size:10px;font-weight:900;} QPushButton:checked{background:#493d70;color:#fff;border:1px solid #b8aaff;}");
        multiButtons->addButton(button, i);
        header->addWidget(button);
        connect(button, &QPushButton::clicked, this, [multiView, i] { multiView->setCurrentIndex(i); });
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
    auto *recordingButton = new QPushButton("GRABAR");
    recordingButton->setCheckable(true);
    recordingButton->setCursor(Qt::PointingHandCursor);
    recordingButton->setFixedSize(82, 25);
    recordingButton->setStyleSheet("QPushButton{background:#292f43;color:#edf0fa;border:1px solid #59647b;border-radius:4px;font-size:9px;font-weight:900;padding:3px 7px;} QPushButton:hover{background:#39435b;} QPushButton:checked{background:#8d303b;color:#fff;border:2px solid #ff9ca5;}");
    recordLayout->addWidget(recordIndicator);
    recordLayout->addWidget(recordingTime);
    recordLayout->addWidget(recordingButton);
    header->addWidget(recordPanel);
    connect(recordingButton, &QPushButton::clicked, recordAction, &QAction::trigger);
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
    diyExpansionRail->setMinimumHeight(108);
    diyExpansionRail->setMaximumHeight(120);
    diyExpansionRail->setStyleSheet(
        "#diyExpansionRail{background:transparent;border:0;border-radius:0;}");
    auto *diyRailLayout = new QHBoxLayout(diyExpansionRail);
    diyRailLayout->setContentsMargins(8, 5, 8, 5);
    diyRailLayout->setSpacing(4);
    QLabel *railTrackA = nullptr, *railTimeA = nullptr, *railBpmA = nullptr;
    QLabel *railTrackB = nullptr, *railTimeB = nullptr, *railBpmB = nullptr;
    auto makeDeckMonitor = [this, diyExpansionRail](const QString &deckName,
            QLabel **trackOut, QLabel **timeOut, QLabel **bpmOut) {
        auto *panel = new QFrame(diyExpansionRail);
        panel->setObjectName("deckMonitor" + deckName);
        panel->setMinimumWidth(180);
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        panel->setStyleSheet("QFrame#deckMonitor" + deckName +
            "{background:transparent;border:0;border-radius:0;}");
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
        frequencyLines->setMinimumHeight(76);
        frequencyLines->setMaximumHeight(88);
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
    console->addWidget(deckA, 10);
    auto *mixer = new QGroupBox("MEZCLADOR CENTRAL");
    auto *mixLayout = new QVBoxLayout(mixer);
    mixLayout->setContentsMargins(10, 18, 10, 12);
    mixLayout->setSpacing(8);

    // Physical centre section: browser/load controls above the two channel strips.
    // These are working shortcuts to the same deck loaders, not decorative buttons.
    auto *browseRow = new QHBoxLayout;
    browseRow->setSpacing(8);
    auto *loadDeckAButton = new QPushButton("LOAD 1");
    auto *browseControl = new QWidget(mixer);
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
    auto *loadDeckBButton = new QPushButton("LOAD 2");
    loadDeckAButton->setObjectName("physicalLoadDeck1");
    loadDeckBButton->setObjectName("physicalLoadDeck2");
    loadDeckAButton->setToolTip("Cargar una pista en el deck izquierdo");
    loadDeckBButton->setToolTip("Cargar una pista en el deck derecho");
    for (auto *button : {loadDeckAButton, loadDeckBButton}) {
        button->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:hover,QPushButton:pressed{background:transparent;border:0;color:transparent;}");
        button->setMinimumSize(0, 30);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setStyleSheet("QPushButton{background:#202838;color:#edf0fa;border:1px solid #59647a;border-radius:5px;font-size:10px;font-weight:900;padding:5px 9px;} QPushButton:hover{background:#344158;border-color:#aebbd2;} QPushButton:pressed{background:#151c29;}");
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
        auto *pflButton = midiButtons.value(suffix == "_A" ? "CUE_A" : "CUE_B", nullptr);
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
    console->addWidget(mixer, 4);
    console->addWidget(deckB, 10);
    // Keep the performance surface uncluttered; MIDI setup lives on its own tab.
    auto *workspace = new QTabWidget;
    workspace->setDocumentMode(true);
    workspace->setTabPosition(QTabWidget::North);
    auto *performancePage = new QWidget;
    controllerShell = new ControllerPhotoFrame(performancePage);
    controllerShell->setObjectName("arecsonControllerShell");
    controllerShell->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    controllerShell->setStyleSheet("background:transparent;border:0;border-radius:12px;");
    auto *shellLayout = new QVBoxLayout(controllerShell);
    shellLayout->setContentsMargins(8, 8, 8, 8);
    shellLayout->setSpacing(0);
    // Match the physical top strip: analyzer windows occupy the former
    // integrated-speaker area, followed immediately by the control surface.
    shellLayout->addWidget(diyExpansionRail, 0);
    shellLayout->addLayout(console, 1);
    auto *pageLayout = new QVBoxLayout(performancePage);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(6);
    // Centre the physical face and let resizeEvent cap its width to the
    // 325.5:199 reference ratio, instead of stretching it across widescreens.
    auto *shellHost = new QWidget(performancePage);
    shellHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *shellHostLayout = new QHBoxLayout(shellHost);
    shellHostLayout->setContentsMargins(0, 0, 0, 0);
    shellHostLayout->setSpacing(0);
    shellHostLayout->addStretch(1);
    shellHostLayout->addWidget(controllerShell, 0);
    shellHostLayout->addStretch(1);
    pageLayout->addWidget(shellHost, 1);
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
        {"PLAY_A", "Aprender PLAY A"}, {"CUE_A", "Aprender CUE A"},
        {"PLAY_B", "Aprender PLAY B"}, {"CUE_B", "Aprender CUE B"},
        {"CROSSFADER", "Aprender CROSSFADER"},
        {"VOLUME_A", "Aprender VOLUMEN A"}, {"VOLUME_B", "Aprender VOLUMEN B"},
        {"PITCH_A", "Aprender PITCH A"}, {"PITCH_B", "Aprender PITCH B"},
        {"JOG_A", "Aprender JOG A"}, {"JOG_B", "Aprender JOG B"},
        {"JOG_TOUCH_A", "Aprender TOQUE JOG A"}, {"JOG_TOUCH_B", "Aprender TOQUE JOG B"},
        {"HOTCUE_A1", "Aprender PAD A 1"}, {"HOTCUE_A2", "Aprender PAD A 2"},
        {"HOTCUE_A3", "Aprender PAD A 3"}, {"HOTCUE_A4", "Aprender PAD A 4"},
        {"HOTCUE_B1", "Aprender PAD B 1"}, {"HOTCUE_B2", "Aprender PAD B 2"},
        {"HOTCUE_B3", "Aprender PAD B 3"}, {"HOTCUE_B4", "Aprender PAD B 4"},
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
    multiView->addWidget(loopPage);

    // Music library is embedded in the multifunction display, not a floating dock.
    auto *libraryPanel = new QWidget;
    auto *libraryLayout = new QVBoxLayout(libraryPanel);
    libraryLayout->setContentsMargins(8, 6, 8, 8);
    auto *libraryToolbar = new QHBoxLayout;
    auto *addTracks = new QPushButton("AÑADIR CANCIONES");
    addTracks->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    auto *removeTracks = new QPushButton("QUITAR");
    removeTracks->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    auto *clearTracks = new QPushButton("VACIAR");
    clearTracks->setIcon(style()->standardIcon(QStyle::SP_DialogResetButton));
    auto *targetDeck = new QComboBox;
    targetDeck->addItems({"DECK A", "DECK B"});
    auto *loadSelected = new QPushButton("CARGAR SELECCIÓN");
    loadSelected->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    libraryToolbar->addWidget(addTracks);
    libraryToolbar->addWidget(removeTracks);
    libraryToolbar->addWidget(clearTracks);
    libraryToolbar->addStretch(1);
    libraryToolbar->addWidget(new QLabel("Destino:"));
    libraryToolbar->addWidget(targetDeck);
    libraryToolbar->addWidget(loadSelected);
    libraryLayout->addLayout(libraryToolbar);
    auto *trackLibrary = new TrackLibraryWidget(libraryPanel);
    auto syncBrowseRange = [browseDial, trackLibrary] {
        const int maximum = qMax(0, trackLibrary->count() - 1);
        const QSignalBlocker blocker(browseDial);
        browseDial->setRange(0, maximum);
        if (trackLibrary->currentRow() >= 0)
            browseDial->setValue(trackLibrary->currentRow());
    };
    connect(browseDial, &QDial::valueChanged, this, [multiView, trackLibrary](int row) {
        if (row < 0 || row >= trackLibrary->count()) return;
        trackLibrary->setCurrentRow(row);
        multiView->setCurrentIndex(3);
    });
    trackLibrary->setMinimumHeight(92);
    trackLibrary->setStyleSheet("QListWidget{background:#0b0e16;border:1px solid #343b52;border-radius:7px;color:#edf0fa;padding:4px;} QListWidget::item{padding:7px;border-bottom:1px solid #202638;} QListWidget::item:selected{background:#493d70;color:white;}");
    libraryLayout->addWidget(trackLibrary);
    multiView->addWidget(libraryPanel);
    // The upper information/library display must sit above the physical-style decks.
    layout->addWidget(multiView, 0);
    layout->addWidget(workspace, 1);


    setCentralWidget(root);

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
            auto *item = new QListWidgetItem(QFileInfo(path).completeBaseName(), trackLibrary);
            item->setData(Qt::UserRole, path);
            item->setToolTip(path);
        }
        persistLibrary();
        syncBrowseRange();
    }
    auto addLibraryFiles = [this, trackLibrary, persistLibrary, syncBrowseRange] {
        const QStringList files = QFileDialog::getOpenFileNames(this, "Añadir canciones a la biblioteca", QString(),
            "Audio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac);;Todos los archivos (*)");
        for (const QString &path : files) {
            bool exists = false;
            for (int i = 0; i < trackLibrary->count(); ++i)
                if (trackLibrary->item(i)->data(Qt::UserRole).toString() == path) { exists = true; break; }
            if (exists) continue;
            auto *item = new QListWidgetItem(QFileInfo(path).completeBaseName(), trackLibrary);
            item->setData(Qt::UserRole, path);
            item->setToolTip(path);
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
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshMidiDevices);
    connect(midiDevices, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index >= 0) midi.openInput(index);
    });
    connect(&midi, &MidiManager::inputOpened, this, [this](const QString &name) {
        midiActivity->setText("Recibiendo MIDI: " + name + " — mueve un potenciómetro, fader, jog o pad.");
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
    const QStringList actionKeys = {"PLAY_A","CUE_A","PLAY_B","CUE_B","CROSSFADER","VOLUME_A","VOLUME_B","PITCH_A","PITCH_B","JOG_A","JOG_B","JOG_TOUCH_A","JOG_TOUCH_B","HOTCUE_A1","HOTCUE_A2","HOTCUE_A3","HOTCUE_A4","HOTCUE_B1","HOTCUE_B2","HOTCUE_B3","HOTCUE_B4","LEVEL_A","LEVEL_B","LOW_A","HIGH_A","FILTER_A","LOW_B","HIGH_B","FILTER_B","MASTER","CUE_MIX","CUE_VOLUME"};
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

    // No factory MIDI map is assumed: learn each control from the connected hardware.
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
    int preferredOutput = -1;
    for (int i = 0; i < outputPorts.size(); ++i) {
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
    if (preferredOutput >= 0 && !midi.openOutput(preferredOutput))
        midiActivity->setText("No se pudo abrir la salida MIDI: " + midi.lastError());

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
    int preferredIndex = -1;
    for (int i = 0; i < devices.size(); ++i) {
        const QString candidate = devices.at(i);
        if (candidate.contains("Party Mix", Qt::CaseInsensitive) ||
            candidate.contains("Numark", Qt::CaseInsensitive)) {
            preferredIndex = i;
            break;
        }
    }
    if (preferredIndex < 0 && devices.size() == 1)
        preferredIndex = 0;

    midiDevices->setCurrentIndex(preferredIndex);
    midiDevices->blockSignals(false);

    if (preferredIndex < 0) {
        midiActivity->setText(
            "Hay varias entradas MIDI. Selecciona la Numark Party Mix Live en la lista.");
        return;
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
    bpmDisplay->setToolTip("El análisis automático de BPM todavía no está implementado; no se muestra un tempo estimado como si fuera real.");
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
    if (deck == &leftDeck) leftJogWidget = jog; else rightJogWidget = jog;
    // The platter is placed beside its physical performance controls below,
    // rather than floating alone above them.

    // The hardware has no printed TRANSPORTE heading here; keep the
    // physical-style buttons visually grouped without an extra software label.
    auto *transportRow = new QHBoxLayout;
    transportRow->setSpacing(7);
    auto *play = new QPushButton("PLAY"); play->setObjectName("play"); play->setMinimumHeight(32); play->setCheckable(true); play->setIcon(style()->standardIcon(QStyle::SP_MediaPlay)); play->setIconSize(QSize(19,19));
    play->setIcon(QIcon());
    play->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:checked,QPushButton:hover,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
    auto *pause = new QPushButton("PAUSA"); pause->setIcon(style()->standardIcon(QStyle::SP_MediaPause)); pause->setIconSize(QSize(17,17));
    auto *cue = new QPushButton("CUE AURICULARES"); cue->setCheckable(true); cue->setIcon(style()->standardIcon(QStyle::SP_MediaSeekBackward)); cue->setIconSize(QSize(17,17));
    cue->setToolTip("Activa o desactiva la preescucha de este deck en auriculares");
    cue->setStyleSheet("QPushButton{background:#241522;color:#ff8cbd;border:1px solid #8e3b68;border-radius:5px;font-weight:900;} QPushButton:checked{background:#ed4b91;color:#190711;border:2px solid #ffb5d5;} QPushButton:pressed{background:#f0448a;color:#180711;}");
    auto *returnCue = new QPushButton("");
    returnCue->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:hover,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
    returnCue->setToolTip("Detiene el deck y vuelve al punto CUE guardado");
    auto *sync = new QPushButton("SYNC");
    sync->setEnabled(false);
    sync->setToolTip("SYNC físico: función de sincronización pendiente de implementar");
    sync->setMinimumSize(66, 48);
    sync->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sync->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:disabled{background:transparent;color:transparent;border:0;}");
    auto *stop = new QPushButton("DETENER"); stop->setIcon(style()->standardIcon(QStyle::SP_MediaStop)); stop->setIconSize(QSize(17,17));
    auto *cueSet = new QPushButton("FIJAR CUE");
    cueSet->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    cueSet->setIconSize(QSize(15,15));
    // Match the three physical transport buttons. SYNC is shown honestly
    // as unavailable until its real beat-matching function is implemented.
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
    midiButtons.insert(deck == &leftDeck ? "PLAY_A" : "PLAY_B", play);
    midiButtons.insert(deck == &leftDeck ? "CUE_A" : "CUE_B", cue);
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
    pitch->setRange(-8, 8);
    pitch->setValue(0);
    pitch->setTickPosition(QSlider::TicksBelow);
    pitch->setTickInterval(2);
    pitch->setToolTip("Ajuste de velocidad de reproducción: −8 % a +8 %");
    pitch->setMinimumHeight(150);
    pitch->setTickPosition(QSlider::TicksBothSides);
    pitchRow->addWidget(pitch, 1, Qt::AlignHCenter);
    auto *pitchValue = new QLabel("0 %");
    pitchValue->setMinimumWidth(42);
    pitchValue->setAlignment(Qt::AlignHCenter);
    pitchValue->setStyleSheet("color:#ffb18f;font-size:10px;font-weight:900");
    pitchRow->addWidget(pitchValue);
    // Numeric pitch readout is software feedback, not a separate printed
    // element on the controller face. Keep its updates wired but hide it.
    pitchValue->hide();
    if (deck == &leftDeck) leftPitch = pitch; else rightPitch = pitch;
    connect(pitch, &QSlider::valueChanged, deck, [deck](int value){ deck->setPitch(value); });
    connect(pitch, &QSlider::valueChanged, pitchValue, [pitchValue](int value) {
        pitchValue->setText(QString("%1%2 %").arg(value > 0 ? "+" : "").arg(value));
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
    const QStringList modes = {"HOT CUE", "BUCLE AUTO", "BUCLE MANUAL"};
    auto currentPadMode = std::make_shared<QString>("HOT CUE");
    auto refreshPadLabels = std::make_shared<std::function<void()>>();
    // The PAD MODE indicator changes with the active pad bank mode.
    auto refreshPadModeIndicator = [currentPadMode, padModeButton] {
        QString background, foreground, border;
        if (*currentPadMode == "HOT CUE") {
            background = "#5a101b"; foreground = "#ff9aa7"; border = "#ff3048";
        } else if (*currentPadMode == "BUCLE AUTO") {
            background = "#50350f"; foreground = "#ffd48a"; border = "#f0a52e";
        } else {
            background = "#30204e"; foreground = "#d8c2ff"; border = "#a98bff";
        }
        padModeButton->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:pressed{background:transparent;color:transparent;border:0;}");
        padModeButton->setToolTip("Modo de pads activo: " + *currentPadMode + ". Pulsa para cambiar.");
    };
    connect(padModeButton, &QPushButton::clicked, this,
            [currentPadMode, modes, refreshPadLabels, refreshPadModeIndicator] {
        const int currentIndex = modes.indexOf(*currentPadMode);
        *currentPadMode = modes.at((currentIndex + 1) % modes.size());
        refreshPadModeIndicator();
        if (*refreshPadLabels) (*refreshPadLabels)();
    });
    refreshPadModeIndicator();

    auto *pads = new QGridLayout;
    // Four individual landscape-rectangle pads in a 2 × 2 bank, matching the physical face.
    pads->setSpacing(6);
    pads->setContentsMargins(2, 2, 2, 2);
    QList<QPushButton*> padButtons;
    for (int i=0; i<4; ++i) {
        auto *pad = new QPushButton(QString::number(i+1));
        pad->setCheckable(true);
        pad->setMinimumSize(58, 46);
        pad->setMaximumSize(92, 70);
        pad->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        pad->setStyleSheet("QPushButton{background:transparent;border:0;border-radius:0;color:transparent;padding:0;} QPushButton:hover,QPushButton:checked,QPushButton:pressed,QPushButton:disabled{background:transparent;border:0;color:transparent;}");
        pads->addWidget(pad, i / 2, i % 2);
        padButtons.append(pad);
        const QString padAction = QString("HOTCUE_%1%2").arg(deck == &leftDeck ? "A" : "B").arg(i + 1);
        midiButtons.insert(padAction, pad);
        connect(pad,&QPushButton::clicked,this,[deck,i,pad,currentPadMode,padButtons]{
            if (!deck->isLoaded()) {
                pad->setChecked(false);
                return;
            }
            if (*currentPadMode == "HOT CUE") {
                deck->triggerHotCue(i);
                pad->setText(QString::number(i+1));
                pad->setChecked(true); // Lit when this hot cue has been stored.
            } else if (*currentPadMode == "BUCLE AUTO") {
                static const double sizes[] = {1.0, 2.0, 4.0, 8.0};
                deck->toggleBeatLoop(sizes[i]);
                for (auto *otherPad : padButtons) otherPad->setChecked(false);
                if (deck->loopActive()) pad->setChecked(true);
            } else {
                if (i == 0) {
                    deck->setLoopIn();
                    pad->setChecked(true);
                } else if (i == 1) {
                    deck->setLoopOut();
                    pad->setChecked(true);
                } else if (i == 2) {
                    deck->toggleLoop();
                    pad->setChecked(deck->loopActive());
                }
            }
        });
    }
    // Keep pad legends honest: no pad should say HOT CUE while it is
    // actually setting a loop point or selecting a beat loop.
    *refreshPadLabels = [padButtons, currentPadMode] {
        for (int i = 0; i < padButtons.size(); ++i) {
            QString label;
            QString tip;
            bool enabled = true;
            if (*currentPadMode == "HOT CUE") {
                label = QString::number(i + 1);
                tip = QString("Guardar o disparar el punto HOT CUE %1").arg(i + 1);
            } else if (*currentPadMode == "BUCLE AUTO") {
                const int beats = 1 << i;
                label = QString::number(beats);
                tip = QString("Activar o cambiar el bucle de %1 beat%2").arg(beats).arg(beats == 1 ? "" : "s");
            } else {
                static const QStringList manualLabels = {"IN", "OUT", "LOOP", "—"};
                static const QStringList manualTips = {
                    "Marcar el punto inicial del bucle manual.",
                    "Marcar el punto final del bucle manual.",
                    "Activar o desactivar el bucle manual.",
                    "Este pad no tiene una acción asignada en modo manual."
                };
                label = manualLabels.at(i);
                tip = manualTips.at(i);
                enabled = i != 3;
            }
            padButtons.at(i)->setText(label);
            padButtons.at(i)->setToolTip(tip);
            padButtons.at(i)->setEnabled(enabled);
            if (*currentPadMode != "HOT CUE") padButtons.at(i)->setChecked(false);
        }
    };
    (*refreshPadLabels)();

    // A newly loaded track clears its hot-cue memory, so clear the pad LEDs too.
    connect(deck, &Deck::trackLoaded, box, [padButtons, refreshPadLabels](const QString &) {
        for (auto *pad : padButtons) pad->setChecked(false);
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
    jog->setMinimumSize(200, 200);

    // Keep each platter laterally aligned with the outside edge of its own deck:
    // left deck -> left side; right deck -> right side. Do not center the jog
    // inside the full deck area or drift it toward the central mixer.
    auto *platterRow = new QHBoxLayout;
    platterRow->setContentsMargins(0, 0, 0, 0);
    platterRow->setSpacing(0);
    if (deck == &leftDeck) {
        platterRow->addWidget(jog, 0, Qt::AlignLeft | Qt::AlignVCenter);
        platterRow->addStretch(1);
    } else {
        platterRow->addStretch(1);
        platterRow->addWidget(jog, 0, Qt::AlignRight | Qt::AlignVCenter);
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
    if (midiButtons.contains(action) && action != "CUE_A" && action != "CUE_B") {
        if (QPushButton *button = midiButtons.value(action)) {
            button->setDown(pressed);
        }
    }
    if (action == "PLAY_A" && pressed) leftDeck.play();
    else if (action == "CUE_A" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->setChecked(!button->isChecked());
    }
    else if (action == "PLAY_B" && pressed) rightDeck.play();
    else if (action == "CUE_B" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->setChecked(!button->isChecked());
    }
    else if (action == "CROSSFADER") crossfader->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "MASTER") masterVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "CUE_MIX") cueMix->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "CUE_VOLUME") cueVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "VOLUME_A") leftVolume->setValue(value * 100 / 127);
    else if (action == "VOLUME_B") rightVolume->setValue(value * 100 / 127);
    else if (action == "PITCH_A") leftPitch->setValue(qBound(-8, (value-64)*8/63, 8));
    else if (action == "PITCH_B") rightPitch->setValue(qBound(-8, (value-64)*8/63, 8));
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
    // The controller face follows the real hardware's 325.5 × 199 mm
    // silhouette. Recompute after the layout has assigned the new height.
    QTimer::singleShot(0, this, [this] {
        if (!controllerShell || controllerShell->height() <= 0) return;
        const int proportionalWidth = qRound(controllerShell->height() * (325.5 / 199.0));
        // A maximum width alone lets the preferred size collapse below the
        // physical silhouette. Lock both bounds so the photo and hit zones
        // retain the same 325.5 × 199 proportion at every window size.
        if (controllerShell->minimumWidth() != proportionalWidth ||
            controllerShell->maximumWidth() != proportionalWidth) {
            controllerShell->setMinimumWidth(proportionalWidth);
            controllerShell->setMaximumWidth(proportionalWidth);
        }
    });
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
        // Size the platter from available deck geometry instead of a fixed pixel rectangle.
        setMinimumSize(200, 200);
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
            markerAngle_ = std::fmod(markerAngle_ + 6.534, 360.0);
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
        // The controller photograph is the visible skin. Keep this widget
        // as an invisible hit target so mouse scratch/touch handling remains
        // active without painting a second, artificial platter over the photo.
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
        connect(timer, &QTimer::timeout, this, qOverload<>(&FrequencyLinesWidget::update));
        timer->start(33);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        // Transparent spectrum overlay: the physical photograph remains visible beneath it.
        const QRectF area = rect().adjusted(10, 7, -10, -17);
        p.setPen(QPen(QColor("#263149"), 1));
        for (int i=1;i<4;++i) p.drawLine(QPointF(area.left(),area.top()+area.height()*i/4.0), QPointF(area.right(),area.top()+area.height()*i/4.0));
        const int bands=8; QPolygonF line;
        for(int i=0;i<bands;++i){
            const float level=std::clamp(source_(i),0.0f,1.0f);
            const qreal x=area.left()+area.width()*i/(bands-1);
            const qreal y=area.bottom()-level*area.height();
            line << QPointF(x,y);
            p.setPen(Qt::NoPen); p.setBrush(QColor("#a99bff"));
            p.drawEllipse(QPointF(x,y),2.8,2.8);
        }
        p.setPen(QPen(QColor("#ff946e"),2.2)); p.setBrush(Qt::NoBrush); p.drawPolyline(line);
        p.setPen(QColor("#8992aa")); p.setFont(QFont("Sans Serif",8,QFont::DemiBold));
        p.drawText(QRectF(8,height()-16,width()-16,13),Qt::AlignLeft,"55 Hz");
        p.drawText(QRectF(8,height()-16,width()-16,13),Qt::AlignHCenter,"440 Hz");
        p.drawText(QRectF(8,height()-16,width()-16,13),Qt::AlignRight,"7 kHz");
    }
private:
    std::function<float(int)> source_;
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
    auto *programMenu = menuBar()->addMenu("PROGRAMA");
    auto *recordAction = programMenu->addAction("Grabar sesión en WAV…");
    connect(recordAction, &QAction::triggered, this, [this] {
        if (engine.isRecording()) {
            engine.stopRecording();
            statusBar()->showMessage("Finalizando grabación WAV…", 5000);
            return;
        }
        const QString suggested = QDir::homePath() + "/ARECSON_Sesion_" +
            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".wav";
        const QString path = QFileDialog::getSaveFileName(this, "Guardar grabación de la sesión",
            suggested, "Audio WAV estéreo (*.wav)");
        if (path.isEmpty()) return;
        if (!engine.startRecording(path.toStdString())) {
            QMessageBox::warning(this, "Grabación", "No se pudo iniciar la grabación. Comprueba si ya hay una sesión grabándose.");
            return;
        }
        statusBar()->showMessage("Preparando grabación WAV estéreo…", 5000);
    });
    auto *stopRecordAction = programMenu->addAction("Detener grabación");
    connect(stopRecordAction, &QAction::triggered, this, [this] {
        engine.stopRecording();
        statusBar()->showMessage("Finalizando y guardando la grabación…", 5000);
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
    addKeyboardAction("Deck A — Pad 1", QKeySequence("Q"), [this] { leftDeck.triggerHotCue(0); });
    addKeyboardAction("Deck A — Pad 2", QKeySequence("W"), [this] { leftDeck.triggerHotCue(1); });
    addKeyboardAction("Deck A — Pad 3", QKeySequence("E"), [this] { leftDeck.triggerHotCue(2); });
    addKeyboardAction("Deck A — Pad 4", QKeySequence("R"), [this] { leftDeck.triggerHotCue(3); });
    keyboardMenu->addSeparator();
    addKeyboardAction("Deck B — Pad 1", QKeySequence("U"), [this] { rightDeck.triggerHotCue(0); });
    addKeyboardAction("Deck B — Pad 2", QKeySequence("I"), [this] { rightDeck.triggerHotCue(1); });
    addKeyboardAction("Deck B — Pad 3", QKeySequence("O"), [this] { rightDeck.triggerHotCue(2); });
    addKeyboardAction("Deck B — Pad 4", QKeySequence("P"), [this] { rightDeck.triggerHotCue(3); });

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
    auto *resetMappings = keyboardMenu->addAction("Restablecer teclado y borrar mapeos MIDI…");
    connect(resetMappings, &QAction::triggered, this, [this] {
        const auto answer = QMessageBox::question(this, "Restablecer asignaciones",
            "Se restaurarán los atajos de teclado originales y se borrarán los mapeos MIDI aprendidos. "
            "Los controles MIDI deberán volver a asignarse usando APRENDER MIDI. "
            "No se aplicará ningún mapa de fábrica no verificado. ¿Continuar?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;

        QSettings settings("ARECSON", "DJ STUDIO");
        settings.remove("keyboard");
        settings.remove("midi");
        settings.sync();
        for (auto it = keyboardActions.begin(); it != keyboardActions.end(); ++it) {
            const QString factory = it.value()->property("factoryShortcut").toString();
            it.value()->setShortcut(QKeySequence::fromString(factory, QKeySequence::PortableText));
        }

        midiMap.clear();
        learningAction.clear();
        if (midiActivity)
            midiActivity->setText("MIDI SIN ASIGNAR · USA APRENDER MIDI PARA CADA CONTROL");
        statusBar()->showMessage(
            "Atajos de teclado restaurados. Mapeos MIDI borrados: vuelve a aprender los controles reales.",
            7000);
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
              <div style="font-size:13px;letter-spacing:5px;color:#a99bff;font-weight:bold;">PROYECTO INDEPENDIENTE</div>
              <div style="font-size:16px;color:#ff946e;font-weight:bold;">VERSION 1.0 · 2026</div>
              <hr style="border:0;border-top:1px solid #414968;margin:24px 0;">
            </div>
            <h3 style="color:#c3b9ff;">Un proyecto creado para disfrutar aprendiendo.</h3>
            <p>Software DJ de dos decks desarrollado bajo el proyecto independiente ARECSON, con especial atención a la integración MIDI y a la Numark Party Mix Live.</p>
            <h3 style="color:#c3b9ff;">Créditos</h3>
            <p><b>Proyecto:</b> ARECSON PROJECT<br>
            <b>Aplicación:</b> ARECSON DJ STUDIO PRO<br>
            <b>Edición:</b> 1.0 · 2026<br>
            <b>Desarrollo:</b> Proyecto independiente ARECSON</p>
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
        QMainWindow, QWidget { background:#10131b; color:#edf0fa; }
        QGroupBox { border:1px solid #46506b; border-radius:9px; margin-top:11px; padding:7px; font-size:10px; font-weight:700; }
        QGroupBox::title { subcontrol-origin:margin; left:11px; padding:0 5px; color:#a99bff; font-size:10px; }
        QGroupBox#deckA, QGroupBox#deckB { background:#151a27; border:2px solid #414a64; }
        QGroupBox#deckA::title, QGroupBox#deckB::title { color:#c3b9ff; }
        QPushButton { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #59647a,stop:0.08 #3b465d,stop:0.48 #252e42,stop:0.92 #1b2232,stop:1 #111722); border:1px solid #65718a; border-top:2px solid #8490a8; border-bottom:2px solid #0a0e16; border-radius:6px; padding:5px 8px; color:#e8ecf7; font-size:10px; font-weight:700; }
        QPushButton:hover { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #697795,stop:0.12 #46536e,stop:1 #222c40); border-top-color:#b5c0d8; border-left-color:#9c8ce4; border-right-color:#9c8ce4; }
        QPushButton:pressed { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #151b28,stop:1 #303a50); border:1px solid #b8aaff; border-top:1px solid #111722; border-bottom:2px solid #8e7bd4; padding-top:7px; padding-bottom:3px; color:#ffffff; }
        /* A checkable control keeps a visible LED-like ON state until clicked again. */
        QPushButton:checked { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #245b49,stop:0.45 #173b32,stop:1 #10251f); border:2px solid #65f6bd; border-top:1px solid #a7ffdc; border-bottom:2px solid #247e5d; padding-top:5px; padding-bottom:3px; color:#eafff5; }
        QPushButton#play { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffb18e,stop:0.12 #f07b52,stop:0.55 #c95132,stop:1 #702b20); border:1px solid #ffb18e; border-top:2px solid #ffd0b9; border-bottom:2px solid #4d1d18; color:#fff; } QPushButton#play:checked { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #ffcfad,stop:0.18 #f07b52,stop:1 #963d28); border:2px solid #ffd2ba; color:#fff; }
        QPushButton#load { background:#303b58; }
        QLabel#track { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:12px; color:#a99bff; }
        QLabel#activity { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:8px; color:#a99bff; }
        QSlider::groove:horizontal { height:6px; background:#343b52; border-radius:3px; }
        QSlider::handle:horizontal { background:#a99bff; width:15px; margin:-5px 0; border-radius:7px; }
        QSlider::groove:vertical { width:6px; background:#343b52; border-radius:3px; }
        QSlider::handle:vertical { background:#a99bff; height:15px; margin:0 -5px; border-radius:7px; }
        QComboBox { background:#242a3d; border:1px solid #414968; padding:5px 7px; border-radius:5px; font-size:10px; }
        QDial { background:qradialgradient(cx:0.35,cy:0.28,radius:0.85,fx:0.35,fy:0.28,stop:0 #59647e,stop:0.42 #30394f,stop:0.78 #171d2b,stop:1 #090d15); border:2px solid #65718d; border-radius:27px; }
        QComboBox:hover { border-color:#a99bff; }
        QSlider::handle:horizontal:hover, QSlider::handle:vertical:hover { background:#d0c7ff; border:1px solid #fff; }
        QTabWidget::pane { border:1px solid #343d55; border-radius:10px; top:-1px; background:#10131b; }
        QTabBar::tab { background:#1b2130; color:#8992aa; border:1px solid #343d55; padding:7px 14px; margin-right:4px; border-top-left-radius:5px; border-top-right-radius:5px; font-size:10px; font-weight:800; }
        QTabBar::tab:selected { background:#30304a; color:#e7e2ff; border-bottom:2px solid #a99bff; }
        QTabBar::tab:hover { color:#ffffff; background:#292f43; }
        QStatusBar { background:#0b0e16; color:#aeb6ca; border-top:1px solid #343b52; }
    )");

    auto *root = new QWidget;
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(12, 9, 12, 9);
    layout->setSpacing(8);
    auto *multiView = new QStackedWidget;
    multiView->setObjectName("multifunctionPanel");
    multiView->setMinimumHeight(145);
    multiView->setMaximumHeight(190);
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
    const QStringList multiNames = {"DECK A", "DECK B", "LOOP", "MÚSICA"};
    for (int i = 0; i < multiNames.size(); ++i) {
        auto *button = new QPushButton(multiNames.at(i));
        button->setCheckable(true);
        button->setMinimumHeight(32);
        button->setStyleSheet("QPushButton{background:#1b2130;color:#aeb6ca;border:1px solid #414968;border-radius:5px;padding:6px 12px;font-size:10px;font-weight:900;} QPushButton:checked{background:#493d70;color:#fff;border:1px solid #b8aaff;}");
        multiButtons->addButton(button, i);
        header->addWidget(button);
        connect(button, &QPushButton::clicked, this, [multiView, i] { multiView->setCurrentIndex(i); });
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
    auto *recordingButton = new QPushButton("GRABAR");
    recordingButton->setCheckable(true);
    recordingButton->setCursor(Qt::PointingHandCursor);
    recordingButton->setFixedSize(82, 25);
    recordingButton->setStyleSheet("QPushButton{background:#292f43;color:#edf0fa;border:1px solid #59647b;border-radius:4px;font-size:9px;font-weight:900;padding:3px 7px;} QPushButton:hover{background:#39435b;} QPushButton:checked{background:#8d303b;color:#fff;border:2px solid #ff9ca5;}");
    recordLayout->addWidget(recordIndicator);
    recordLayout->addWidget(recordingTime);
    recordLayout->addWidget(recordingButton);
    header->addWidget(recordPanel);
    connect(recordingButton, &QPushButton::clicked, recordAction, &QAction::trigger);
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
    diyExpansionRail->setMinimumHeight(108);
    diyExpansionRail->setMaximumHeight(120);
    diyExpansionRail->setStyleSheet(
        "#diyExpansionRail{background:transparent;border:0;border-radius:0;}");
    auto *diyRailLayout = new QHBoxLayout(diyExpansionRail);
    diyRailLayout->setContentsMargins(8, 5, 8, 5);
    diyRailLayout->setSpacing(4);
    QLabel *railTrackA = nullptr, *railTimeA = nullptr, *railBpmA = nullptr;
    QLabel *railTrackB = nullptr, *railTimeB = nullptr, *railBpmB = nullptr;
    auto makeDeckMonitor = [this, diyExpansionRail](const QString &deckName,
            QLabel **trackOut, QLabel **timeOut, QLabel **bpmOut) {
        auto *panel = new QFrame(diyExpansionRail);
        panel->setObjectName("deckMonitor" + deckName);
        panel->setMinimumWidth(180);
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        panel->setStyleSheet("QFrame#deckMonitor" + deckName +
            "{background:transparent;border:0;border-radius:0;}");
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
        frequencyLines->setMinimumHeight(76);
        frequencyLines->setMaximumHeight(88);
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
    console->addWidget(deckA, 10);
    auto *mixer = new QGroupBox("MEZCLADOR CENTRAL");
    auto *mixLayout = new QVBoxLayout(mixer);
    mixLayout->setContentsMargins(10, 18, 10, 12);
    mixLayout->setSpacing(8);

    // Physical centre section: browser/load controls above the two channel strips.
    // These are working shortcuts to the same deck loaders, not decorative buttons.
    auto *browseRow = new QHBoxLayout;
    browseRow->setSpacing(8);
    auto *loadDeckAButton = new QPushButton("LOAD 1");
    auto *browseControl = new QWidget(mixer);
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
    auto *loadDeckBButton = new QPushButton("LOAD 2");
    loadDeckAButton->setObjectName("physicalLoadDeck1");
    loadDeckBButton->setObjectName("physicalLoadDeck2");
    loadDeckAButton->setToolTip("Cargar una pista en el deck izquierdo");
    loadDeckBButton->setToolTip("Cargar una pista en el deck derecho");
    for (auto *button : {loadDeckAButton, loadDeckBButton}) {
        button->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:hover,QPushButton:pressed{background:transparent;border:0;color:transparent;}");
        button->setMinimumSize(0, 30);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setStyleSheet("QPushButton{background:#202838;color:#edf0fa;border:1px solid #59647a;border-radius:5px;font-size:10px;font-weight:900;padding:5px 9px;} QPushButton:hover{background:#344158;border-color:#aebbd2;} QPushButton:pressed{background:#151c29;}");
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
        auto *pflButton = midiButtons.value(suffix == "_A" ? "CUE_A" : "CUE_B", nullptr);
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
    console->addWidget(mixer, 4);
    console->addWidget(deckB, 10);
    // Keep the performance surface uncluttered; MIDI setup lives on its own tab.
    auto *workspace = new QTabWidget;
    workspace->setDocumentMode(true);
    workspace->setTabPosition(QTabWidget::North);
    auto *performancePage = new QWidget;
    controllerShell = new QFrame(performancePage);
    controllerShell->setObjectName("arecsonControllerShell");
    controllerShell->setFrameShape(QFrame::NoFrame);
    controllerShell->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    controllerShell->setStyleSheet("QFrame#arecsonControllerShell{background-image:url(:/branding/controller-photo.jpg);background-position:center;background-repeat:no-repeat;background-origin:content;border:0;border-radius:12px;}");
    auto *shellLayout = new QVBoxLayout(controllerShell);
    shellLayout->setContentsMargins(8, 8, 8, 8);
    shellLayout->setSpacing(0);
    // Match the physical top strip: analyzer windows occupy the former
    // integrated-speaker area, followed immediately by the control surface.
    shellLayout->addWidget(diyExpansionRail, 0);
    shellLayout->addLayout(console, 1);
    auto *pageLayout = new QVBoxLayout(performancePage);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(6);
    // Centre the physical face and let resizeEvent cap its width to the
    // 325.5:199 reference ratio, instead of stretching it across widescreens.
    auto *shellHost = new QWidget(performancePage);
    shellHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *shellHostLayout = new QHBoxLayout(shellHost);
    shellHostLayout->setContentsMargins(0, 0, 0, 0);
    shellHostLayout->setSpacing(0);
    shellHostLayout->addStretch(1);
    shellHostLayout->addWidget(controllerShell, 0);
    shellHostLayout->addStretch(1);
    pageLayout->addWidget(shellHost, 1);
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
        {"PLAY_A", "Aprender PLAY A"}, {"CUE_A", "Aprender CUE A"},
        {"PLAY_B", "Aprender PLAY B"}, {"CUE_B", "Aprender CUE B"},
        {"CROSSFADER", "Aprender CROSSFADER"},
        {"VOLUME_A", "Aprender VOLUMEN A"}, {"VOLUME_B", "Aprender VOLUMEN B"},
        {"PITCH_A", "Aprender PITCH A"}, {"PITCH_B", "Aprender PITCH B"},
        {"JOG_A", "Aprender JOG A"}, {"JOG_B", "Aprender JOG B"},
        {"JOG_TOUCH_A", "Aprender TOQUE JOG A"}, {"JOG_TOUCH_B", "Aprender TOQUE JOG B"},
        {"HOTCUE_A1", "Aprender PAD A 1"}, {"HOTCUE_A2", "Aprender PAD A 2"},
        {"HOTCUE_A3", "Aprender PAD A 3"}, {"HOTCUE_A4", "Aprender PAD A 4"},
        {"HOTCUE_B1", "Aprender PAD B 1"}, {"HOTCUE_B2", "Aprender PAD B 2"},
        {"HOTCUE_B3", "Aprender PAD B 3"}, {"HOTCUE_B4", "Aprender PAD B 4"},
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
    multiView->addWidget(loopPage);

    // Music library is embedded in the multifunction display, not a floating dock.
    auto *libraryPanel = new QWidget;
    auto *libraryLayout = new QVBoxLayout(libraryPanel);
    libraryLayout->setContentsMargins(8, 6, 8, 8);
    auto *libraryToolbar = new QHBoxLayout;
    auto *addTracks = new QPushButton("AÑADIR CANCIONES");
    addTracks->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    auto *removeTracks = new QPushButton("QUITAR");
    removeTracks->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    auto *clearTracks = new QPushButton("VACIAR");
    clearTracks->setIcon(style()->standardIcon(QStyle::SP_DialogResetButton));
    auto *targetDeck = new QComboBox;
    targetDeck->addItems({"DECK A", "DECK B"});
    auto *loadSelected = new QPushButton("CARGAR SELECCIÓN");
    loadSelected->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    libraryToolbar->addWidget(addTracks);
    libraryToolbar->addWidget(removeTracks);
    libraryToolbar->addWidget(clearTracks);
    libraryToolbar->addStretch(1);
    libraryToolbar->addWidget(new QLabel("Destino:"));
    libraryToolbar->addWidget(targetDeck);
    libraryToolbar->addWidget(loadSelected);
    libraryLayout->addLayout(libraryToolbar);
    auto *trackLibrary = new TrackLibraryWidget(libraryPanel);
    auto syncBrowseRange = [browseDial, trackLibrary] {
        const int maximum = qMax(0, trackLibrary->count() - 1);
        const QSignalBlocker blocker(browseDial);
        browseDial->setRange(0, maximum);
        if (trackLibrary->currentRow() >= 0)
            browseDial->setValue(trackLibrary->currentRow());
    };
    connect(browseDial, &QDial::valueChanged, this, [multiView, trackLibrary](int row) {
        if (row < 0 || row >= trackLibrary->count()) return;
        trackLibrary->setCurrentRow(row);
        multiView->setCurrentIndex(3);
    });
    trackLibrary->setMinimumHeight(92);
    trackLibrary->setStyleSheet("QListWidget{background:#0b0e16;border:1px solid #343b52;border-radius:7px;color:#edf0fa;padding:4px;} QListWidget::item{padding:7px;border-bottom:1px solid #202638;} QListWidget::item:selected{background:#493d70;color:white;}");
    libraryLayout->addWidget(trackLibrary);
    multiView->addWidget(libraryPanel);
    // The upper information/library display must sit above the physical-style decks.
    layout->addWidget(multiView, 0);
    layout->addWidget(workspace, 1);


    setCentralWidget(root);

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
            auto *item = new QListWidgetItem(QFileInfo(path).completeBaseName(), trackLibrary);
            item->setData(Qt::UserRole, path);
            item->setToolTip(path);
        }
        persistLibrary();
        syncBrowseRange();
    }
    auto addLibraryFiles = [this, trackLibrary, persistLibrary, syncBrowseRange] {
        const QStringList files = QFileDialog::getOpenFileNames(this, "Añadir canciones a la biblioteca", QString(),
            "Audio (*.mp3 *.wav *.flac *.ogg *.m4a *.aac);;Todos los archivos (*)");
        for (const QString &path : files) {
            bool exists = false;
            for (int i = 0; i < trackLibrary->count(); ++i)
                if (trackLibrary->item(i)->data(Qt::UserRole).toString() == path) { exists = true; break; }
            if (exists) continue;
            auto *item = new QListWidgetItem(QFileInfo(path).completeBaseName(), trackLibrary);
            item->setData(Qt::UserRole, path);
            item->setToolTip(path);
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
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshMidiDevices);
    connect(midiDevices, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index >= 0) midi.openInput(index);
    });
    connect(&midi, &MidiManager::inputOpened, this, [this](const QString &name) {
        midiActivity->setText("Recibiendo MIDI: " + name + " — mueve un potenciómetro, fader, jog o pad.");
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
    const QStringList actionKeys = {"PLAY_A","CUE_A","PLAY_B","CUE_B","CROSSFADER","VOLUME_A","VOLUME_B","PITCH_A","PITCH_B","JOG_A","JOG_B","JOG_TOUCH_A","JOG_TOUCH_B","HOTCUE_A1","HOTCUE_A2","HOTCUE_A3","HOTCUE_A4","HOTCUE_B1","HOTCUE_B2","HOTCUE_B3","HOTCUE_B4","LEVEL_A","LEVEL_B","LOW_A","HIGH_A","FILTER_A","LOW_B","HIGH_B","FILTER_B","MASTER","CUE_MIX","CUE_VOLUME"};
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

    // No factory MIDI map is assumed: learn each control from the connected hardware.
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
    int preferredOutput = -1;
    for (int i = 0; i < outputPorts.size(); ++i) {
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
    if (preferredOutput >= 0 && !midi.openOutput(preferredOutput))
        midiActivity->setText("No se pudo abrir la salida MIDI: " + midi.lastError());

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
    int preferredIndex = -1;
    for (int i = 0; i < devices.size(); ++i) {
        const QString candidate = devices.at(i);
        if (candidate.contains("Party Mix", Qt::CaseInsensitive) ||
            candidate.contains("Numark", Qt::CaseInsensitive)) {
            preferredIndex = i;
            break;
        }
    }
    if (preferredIndex < 0 && devices.size() == 1)
        preferredIndex = 0;

    midiDevices->setCurrentIndex(preferredIndex);
    midiDevices->blockSignals(false);

    if (preferredIndex < 0) {
        midiActivity->setText(
            "Hay varias entradas MIDI. Selecciona la Numark Party Mix Live en la lista.");
        return;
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
    bpmDisplay->setToolTip("El análisis automático de BPM todavía no está implementado; no se muestra un tempo estimado como si fuera real.");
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
    if (deck == &leftDeck) leftJogWidget = jog; else rightJogWidget = jog;
    // The platter is placed beside its physical performance controls below,
    // rather than floating alone above them.

    // The hardware has no printed TRANSPORTE heading here; keep the
    // physical-style buttons visually grouped without an extra software label.
    auto *transportRow = new QHBoxLayout;
    transportRow->setSpacing(7);
    auto *play = new QPushButton("PLAY"); play->setObjectName("play"); play->setMinimumHeight(32); play->setCheckable(true); play->setIcon(style()->standardIcon(QStyle::SP_MediaPlay)); play->setIconSize(QSize(19,19));
    play->setIcon(QIcon());
    play->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:checked,QPushButton:hover,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
    auto *pause = new QPushButton("PAUSA"); pause->setIcon(style()->standardIcon(QStyle::SP_MediaPause)); pause->setIconSize(QSize(17,17));
    auto *cue = new QPushButton("CUE AURICULARES"); cue->setCheckable(true); cue->setIcon(style()->standardIcon(QStyle::SP_MediaSeekBackward)); cue->setIconSize(QSize(17,17));
    cue->setToolTip("Activa o desactiva la preescucha de este deck en auriculares");
    cue->setStyleSheet("QPushButton{background:#241522;color:#ff8cbd;border:1px solid #8e3b68;border-radius:5px;font-weight:900;} QPushButton:checked{background:#ed4b91;color:#190711;border:2px solid #ffb5d5;} QPushButton:pressed{background:#f0448a;color:#180711;}");
    auto *returnCue = new QPushButton("");
    returnCue->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:hover,QPushButton:pressed{background:transparent;color:transparent;border:0;}");
    returnCue->setToolTip("Detiene el deck y vuelve al punto CUE guardado");
    auto *sync = new QPushButton("SYNC");
    sync->setEnabled(false);
    sync->setToolTip("SYNC físico: función de sincronización pendiente de implementar");
    sync->setMinimumSize(66, 48);
    sync->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sync->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:disabled{background:transparent;color:transparent;border:0;}");
    auto *stop = new QPushButton("DETENER"); stop->setIcon(style()->standardIcon(QStyle::SP_MediaStop)); stop->setIconSize(QSize(17,17));
    auto *cueSet = new QPushButton("FIJAR CUE");
    cueSet->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    cueSet->setIconSize(QSize(15,15));
    // Match the three physical transport buttons. SYNC is shown honestly
    // as unavailable until its real beat-matching function is implemented.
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
    midiButtons.insert(deck == &leftDeck ? "PLAY_A" : "PLAY_B", play);
    midiButtons.insert(deck == &leftDeck ? "CUE_A" : "CUE_B", cue);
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
    pitch->setRange(-8, 8);
    pitch->setValue(0);
    pitch->setTickPosition(QSlider::TicksBelow);
    pitch->setTickInterval(2);
    pitch->setToolTip("Ajuste de velocidad de reproducción: −8 % a +8 %");
    pitch->setMinimumHeight(150);
    pitch->setTickPosition(QSlider::TicksBothSides);
    pitchRow->addWidget(pitch, 1, Qt::AlignHCenter);
    auto *pitchValue = new QLabel("0 %");
    pitchValue->setMinimumWidth(42);
    pitchValue->setAlignment(Qt::AlignHCenter);
    pitchValue->setStyleSheet("color:#ffb18f;font-size:10px;font-weight:900");
    pitchRow->addWidget(pitchValue);
    // Numeric pitch readout is software feedback, not a separate printed
    // element on the controller face. Keep its updates wired but hide it.
    pitchValue->hide();
    if (deck == &leftDeck) leftPitch = pitch; else rightPitch = pitch;
    connect(pitch, &QSlider::valueChanged, deck, [deck](int value){ deck->setPitch(value); });
    connect(pitch, &QSlider::valueChanged, pitchValue, [pitchValue](int value) {
        pitchValue->setText(QString("%1%2 %").arg(value > 0 ? "+" : "").arg(value));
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
    const QStringList modes = {"HOT CUE", "BUCLE AUTO", "BUCLE MANUAL"};
    auto currentPadMode = std::make_shared<QString>("HOT CUE");
    auto refreshPadLabels = std::make_shared<std::function<void()>>();
    // The PAD MODE indicator changes with the active pad bank mode.
    auto refreshPadModeIndicator = [currentPadMode, padModeButton] {
        QString background, foreground, border;
        if (*currentPadMode == "HOT CUE") {
            background = "#5a101b"; foreground = "#ff9aa7"; border = "#ff3048";
        } else if (*currentPadMode == "BUCLE AUTO") {
            background = "#50350f"; foreground = "#ffd48a"; border = "#f0a52e";
        } else {
            background = "#30204e"; foreground = "#d8c2ff"; border = "#a98bff";
        }
        padModeButton->setStyleSheet("QPushButton{background:transparent;color:transparent;border:0;padding:0;} QPushButton:pressed{background:transparent;color:transparent;border:0;}");
        padModeButton->setToolTip("Modo de pads activo: " + *currentPadMode + ". Pulsa para cambiar.");
    };
    connect(padModeButton, &QPushButton::clicked, this,
            [currentPadMode, modes, refreshPadLabels, refreshPadModeIndicator] {
        const int currentIndex = modes.indexOf(*currentPadMode);
        *currentPadMode = modes.at((currentIndex + 1) % modes.size());
        refreshPadModeIndicator();
        if (*refreshPadLabels) (*refreshPadLabels)();
    });
    refreshPadModeIndicator();

    auto *pads = new QGridLayout;
    // Four individual landscape-rectangle pads in a 2 × 2 bank, matching the physical face.
    pads->setSpacing(6);
    pads->setContentsMargins(2, 2, 2, 2);
    QList<QPushButton*> padButtons;
    for (int i=0; i<4; ++i) {
        auto *pad = new QPushButton(QString::number(i+1));
        pad->setCheckable(true);
        pad->setMinimumSize(58, 46);
        pad->setMaximumSize(92, 70);
        pad->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        pad->setStyleSheet("QPushButton{background:transparent;border:0;border-radius:0;color:transparent;padding:0;} QPushButton:hover,QPushButton:checked,QPushButton:pressed,QPushButton:disabled{background:transparent;border:0;color:transparent;}");
        pads->addWidget(pad, i / 2, i % 2);
        padButtons.append(pad);
        const QString padAction = QString("HOTCUE_%1%2").arg(deck == &leftDeck ? "A" : "B").arg(i + 1);
        midiButtons.insert(padAction, pad);
        connect(pad,&QPushButton::clicked,this,[deck,i,pad,currentPadMode,padButtons]{
            if (!deck->isLoaded()) {
                pad->setChecked(false);
                return;
            }
            if (*currentPadMode == "HOT CUE") {
                deck->triggerHotCue(i);
                pad->setText(QString::number(i+1));
                pad->setChecked(true); // Lit when this hot cue has been stored.
            } else if (*currentPadMode == "BUCLE AUTO") {
                static const double sizes[] = {1.0, 2.0, 4.0, 8.0};
                deck->toggleBeatLoop(sizes[i]);
                for (auto *otherPad : padButtons) otherPad->setChecked(false);
                if (deck->loopActive()) pad->setChecked(true);
            } else {
                if (i == 0) {
                    deck->setLoopIn();
                    pad->setChecked(true);
                } else if (i == 1) {
                    deck->setLoopOut();
                    pad->setChecked(true);
                } else if (i == 2) {
                    deck->toggleLoop();
                    pad->setChecked(deck->loopActive());
                }
            }
        });
    }
    // Keep pad legends honest: no pad should say HOT CUE while it is
    // actually setting a loop point or selecting a beat loop.
    *refreshPadLabels = [padButtons, currentPadMode] {
        for (int i = 0; i < padButtons.size(); ++i) {
            QString label;
            QString tip;
            bool enabled = true;
            if (*currentPadMode == "HOT CUE") {
                label = QString::number(i + 1);
                tip = QString("Guardar o disparar el punto HOT CUE %1").arg(i + 1);
            } else if (*currentPadMode == "BUCLE AUTO") {
                const int beats = 1 << i;
                label = QString::number(beats);
                tip = QString("Activar o cambiar el bucle de %1 beat%2").arg(beats).arg(beats == 1 ? "" : "s");
            } else {
                static const QStringList manualLabels = {"IN", "OUT", "LOOP", "—"};
                static const QStringList manualTips = {
                    "Marcar el punto inicial del bucle manual.",
                    "Marcar el punto final del bucle manual.",
                    "Activar o desactivar el bucle manual.",
                    "Este pad no tiene una acción asignada en modo manual."
                };
                label = manualLabels.at(i);
                tip = manualTips.at(i);
                enabled = i != 3;
            }
            padButtons.at(i)->setText(label);
            padButtons.at(i)->setToolTip(tip);
            padButtons.at(i)->setEnabled(enabled);
            if (*currentPadMode != "HOT CUE") padButtons.at(i)->setChecked(false);
        }
    };
    (*refreshPadLabels)();

    // A newly loaded track clears its hot-cue memory, so clear the pad LEDs too.
    connect(deck, &Deck::trackLoaded, box, [padButtons, refreshPadLabels](const QString &) {
        for (auto *pad : padButtons) pad->setChecked(false);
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
    jog->setMinimumSize(200, 200);

    // Keep each platter laterally aligned with the outside edge of its own deck:
    // left deck -> left side; right deck -> right side. Do not center the jog
    // inside the full deck area or drift it toward the central mixer.
    auto *platterRow = new QHBoxLayout;
    platterRow->setContentsMargins(0, 0, 0, 0);
    platterRow->setSpacing(0);
    if (deck == &leftDeck) {
        platterRow->addWidget(jog, 0, Qt::AlignLeft | Qt::AlignVCenter);
        platterRow->addStretch(1);
    } else {
        platterRow->addStretch(1);
        platterRow->addWidget(jog, 0, Qt::AlignRight | Qt::AlignVCenter);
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
    if (midiButtons.contains(action) && action != "CUE_A" && action != "CUE_B") {
        if (QPushButton *button = midiButtons.value(action)) {
            button->setDown(pressed);
        }
    }
    if (action == "PLAY_A" && pressed) leftDeck.play();
    else if (action == "CUE_A" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->setChecked(!button->isChecked());
    }
    else if (action == "PLAY_B" && pressed) rightDeck.play();
    else if (action == "CUE_B" && pressed) {
        if (QPushButton *button = midiButtons.value(action)) button->setChecked(!button->isChecked());
    }
    else if (action == "CROSSFADER") crossfader->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "MASTER") masterVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "CUE_MIX") cueMix->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "CUE_VOLUME") cueVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "VOLUME_A") leftVolume->setValue(value * 100 / 127);
    else if (action == "VOLUME_B") rightVolume->setValue(value * 100 / 127);
    else if (action == "PITCH_A") leftPitch->setValue(qBound(-8, (value-64)*8/63, 8));
    else if (action == "PITCH_B") rightPitch->setValue(qBound(-8, (value-64)*8/63, 8));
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
    // The controller face follows the real hardware's 325.5 × 199 mm
    // silhouette. Recompute after the layout has assigned the new height.
    QTimer::singleShot(0, this, [this] {
        if (!controllerShell || controllerShell->height() <= 0) return;
        const int proportionalWidth = qRound(controllerShell->height() * (325.5 / 199.0));
        // A maximum width alone lets the preferred size collapse below the
        // physical silhouette. Lock both bounds so the photo and hit zones
        // retain the same 325.5 × 199 proportion at every window size.
        if (controllerShell->minimumWidth() != proportionalWidth ||
            controllerShell->maximumWidth() != proportionalWidth) {
            controllerShell->setMinimumWidth(proportionalWidth);
            controllerShell->setMaximumWidth(proportionalWidth);
        }
    });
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
