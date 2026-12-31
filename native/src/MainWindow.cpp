#include "MainWindow.h"
#include <QFileDialog>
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
#include <QSettings>
#include <QTimer>
#include <QProgressBar>
#include <QDial>
#include <QDialog>
#include <QTextBrowser>
#include <QMenuBar>
#include <QAction>
#include <QKeySequence>
#include "WaveformWidget.h"
#include <utility>
#include <functional>

static QString timeText(qint64 ms)
{
    const qint64 seconds = qMax<qint64>(0, ms / 1000);
    return QString("%1:%2").arg(seconds / 60, 2, 10, QLatin1Char('0'))
                           .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), leftDeck(&engine, 0), rightDeck(&engine, 1)
{
    setWindowTitle("ARECSON DJ STUDIO");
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
        action->setShortcut(shortcut);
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

    auto *guideAction = menuBar()->addAction("GUÍA PARA APRENDER");
    connect(guideAction, &QAction::triggered, this, [this] {
        auto *dialog = new QDialog(this);
        dialog->setWindowTitle("ARECSON DJ STUDIO — Manual de iniciación");
        dialog->resize(980, 760);
        auto *dialogLayout = new QVBoxLayout(dialog);
        auto *browser = new QTextBrowser(dialog);
        browser->setOpenExternalLinks(true);
        browser->setSource(QUrl("qrc:/guide/index.html"));
        dialogLayout->addWidget(browser);
        dialog->exec();
        dialog->deleteLater();
    });
    resize(1440, 900);
    setMinimumSize(1024, 680);
    setAcceptDrops(true);
    setStyleSheet(R"(
        QMainWindow, QWidget { background:#10131b; color:#edf0fa; }
        QGroupBox { border:1px solid #46506b; border-radius:12px; margin-top:14px; padding:10px; font-weight:700; }
        QGroupBox::title { subcontrol-origin:margin; left:14px; padding:0 7px; color:#a99bff; }
        QGroupBox#deckA, QGroupBox#deckB { background:#151a27; border:2px solid #414a64; }
        QGroupBox#deckA::title, QGroupBox#deckB::title { color:#c3b9ff; }
        QPushButton { background:#242a3d; border:1px solid #414968; border-radius:8px; padding:10px 16px; font-weight:600; }
        QPushButton:hover { background:#343b56; }
        QPushButton#play { background:#d65b36; border-color:#ff946e; }
        QPushButton#load { background:#303b58; }
        QLabel#track { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:12px; color:#a99bff; }
        QLabel#activity { background:#0b0e16; border:1px solid #343b52; border-radius:6px; padding:8px; color:#a99bff; }
        QSlider::groove:horizontal { height:6px; background:#343b52; border-radius:3px; }
        QSlider::handle:horizontal { background:#a99bff; width:15px; margin:-5px 0; border-radius:7px; }
        QSlider::groove:vertical { width:6px; background:#343b52; border-radius:3px; }
        QSlider::handle:vertical { background:#a99bff; height:15px; margin:0 -5px; border-radius:7px; }
        QComboBox { background:#242a3d; border:1px solid #414968; padding:8px; border-radius:6px; }
        QDial { background:#171c29; }
    )");

    auto *root = new QWidget;
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(18, 14, 18, 14);
    layout->setSpacing(12);
    auto *header = new QHBoxLayout;
    auto *brand = new QLabel("ARECSON  /  DJ STUDIO");
    brand->setStyleSheet("font-size:27px;font-weight:900;color:#c3b9ff;letter-spacing:3px;padding:8px 0");
    header->addWidget(brand);
    header->addStretch();
    auto *hardware = new QLabel("DUAL DECK  /  CENTRAL MIXER  /  MIDI STATUS BELOW");
    hardware->setStyleSheet("color:#8992aa;font-size:12px;font-weight:700;letter-spacing:1px");
    header->addWidget(hardware);
    layout->addLayout(header);

    // Three-column console: left player, physical-style centre mixer, right player.
    // The arrangement mirrors the Party Mix Live's two-deck / central-mixer layout.
    auto *console = new QHBoxLayout;
    console->setSpacing(10);
    auto *deckA = buildDeck("DECK A", &leftDeck, &leftTrack, &leftVolume, &leftSeek, &leftTime);
    auto *deckB = buildDeck("DECK B", &rightDeck, &rightTrack, &rightVolume, &rightSeek, &rightTime);
    console->addWidget(deckA, 10);
    auto *mixer = new QGroupBox("MIXER");
    auto *mixLayout = new QHBoxLayout(mixer);
    mixLayout->setContentsMargins(10, 18, 10, 12);
    mixLayout->setSpacing(8);
    auto *masterBox = new QVBoxLayout;
    auto *masterLabel = new QLabel("MASTER");
    masterLabel->setAlignment(Qt::AlignHCenter);
    masterLabel->setStyleSheet("color:#ffb18f;font-weight:900;letter-spacing:1px");
    masterBox->addWidget(masterLabel);
    masterVolume = new QSlider(Qt::Vertical);
    masterVolume->setRange(0,100); masterVolume->setValue(85); masterVolume->setMinimumHeight(130);
    masterBox->addWidget(masterVolume, 0, Qt::AlignHCenter);
    masterBox->addWidget(new QLabel("LEVEL"), 0, Qt::AlignHCenter);
    mixLayout->addLayout(masterBox);
    auto *crossBox = new QVBoxLayout;
    auto *crossTitle = new QLabel("CROSSFADER");
    crossTitle->setAlignment(Qt::AlignHCenter);
    crossTitle->setStyleSheet("color:#c3b9ff;font-weight:900;letter-spacing:1px");
    crossBox->addWidget(crossTitle);
    crossfader = new QSlider(Qt::Horizontal);
    crossfader->setRange(0,100);
    crossfader->setValue(50);
    crossfader->setMinimumWidth(150);
    crossBox->addWidget(crossfader);
    auto *crossLabels = new QLabel("A  ◀      ▶  B");
    crossLabels->setAlignment(Qt::AlignHCenter);
    crossLabels->setStyleSheet("color:#8992aa;font-size:10px;font-weight:800");
    crossBox->addWidget(crossLabels);
    mixLayout->addLayout(crossBox, 1);
    mixer->setMinimumWidth(210);
    mixer->setMaximumWidth(280);
    console->addWidget(mixer, 3);
    console->addWidget(deckB, 10);
    layout->addLayout(console, 1);

    auto *midiBox = new QGroupBox("PARTY MIX LIVE — MIDI LEARN / EVENT MONITOR");
    auto *midiLayout = new QVBoxLayout(midiBox);
    auto *audioRow = new QHBoxLayout;
    audioOutputs = new QComboBox;
    audioRow->addWidget(new QLabel("Audio output:"));
    audioRow->addWidget(audioOutputs, 1);
    midiLayout->addLayout(audioRow);
    connect(audioOutputs, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0) return;
        const bool ok = engine.start(index - 1);
        statusBar()->showMessage(ok
            ? (engine.hasIndependentCueOutput() ? "Audio ready — independent 4-channel headphone CUE available." : "Audio ready — stereo output; independent headphone CUE unavailable on this device.")
            : "Could not open selected audio output. Try another device.");
    });
    auto *deviceRow = new QHBoxLayout;
    midiDevices = new QComboBox;
    deviceRow->addWidget(new QLabel("MIDI input:"));
    deviceRow->addWidget(midiDevices, 1);
    auto *refresh = new QPushButton("Refresh");
    deviceRow->addWidget(refresh);
    midiLayout->addLayout(deviceRow);
    midiActivity = new QLabel("Connect the Numark, select its MIDI input and move one control.");
    midiActivity->setObjectName("activity");
    midiLayout->addWidget(midiActivity);
    auto *learnRow = new QGridLayout;
    const QList<QPair<QString, QString>> learnItems = {
        {"PLAY_A", "Learn PLAY A"}, {"CUE_A", "Learn CUE A"},
        {"PLAY_B", "Learn PLAY B"}, {"CUE_B", "Learn CUE B"},
        {"CROSSFADER", "Learn CROSSFADER"},
        {"VOLUME_A", "Learn VOLUME A"}, {"VOLUME_B", "Learn VOLUME B"},
        {"PITCH_A", "Learn PITCH A"}, {"PITCH_B", "Learn PITCH B"},
        {"JOG_A", "Learn JOG A"}, {"JOG_B", "Learn JOG B"},
        {"JOG_TOUCH_A", "Learn JOG TOUCH A"}, {"JOG_TOUCH_B", "Learn JOG TOUCH B"},
        {"HOTCUE_A1", "Learn A PAD 1"}, {"HOTCUE_A2", "Learn A PAD 2"},
        {"HOTCUE_A3", "Learn A PAD 3"}, {"HOTCUE_A4", "Learn A PAD 4"},
        {"HOTCUE_B1", "Learn B PAD 1"}, {"HOTCUE_B2", "Learn B PAD 2"},
        {"HOTCUE_B3", "Learn B PAD 3"}, {"HOTCUE_B4", "Learn B PAD 4"},
        {"LOW_A", "Learn A LOW EQ"}, {"MID_A", "Learn A MID EQ"},
        {"HIGH_A", "Learn A HIGH EQ"}, {"FILTER_A", "Learn A FILTER"},
        {"LOW_B", "Learn B LOW EQ"}, {"MID_B", "Learn B MID EQ"},
        {"HIGH_B", "Learn B HIGH EQ"}, {"FILTER_B", "Learn B FILTER"},
        {"MASTER", "Learn MASTER"}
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
    layout->addWidget(midiBox);

    setCentralWidget(root);
    setWindowState(windowState() | Qt::WindowMaximized);
    connect(masterVolume, &QSlider::valueChanged, this, [this](int v){ masterGain = v / 100.0f; updateMix(); });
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
        midiActivity->setText("Listening: " + name + " — move a knob, fader, jog or pad.");
        statusBar()->showMessage("MIDI input connected: " + name);
    });
    connect(&midi, &MidiManager::inputError, this, [this](const QString &message) {
        midiActivity->setText("MIDI error: " + message);
    });
    connect(&midi, &MidiManager::midiMessage, this, &MainWindow::handleMidiMessage);
    auto *positionTimer = new QTimer(this);
    connect(positionTimer, &QTimer::timeout, this, [this] {
        leftDeck.updateLoop();
        rightDeck.updateLoop();
        const qint64 leftPosition = leftDeck.position();
        const qint64 rightPosition = rightDeck.position();
        refreshDeck(&leftDeck, leftSeek, leftTime, leftPosition);
        refreshDeck(&rightDeck, rightSeek, rightTime, rightPosition);
        if (leftWaveform) leftWaveform->setPosition(leftPosition, leftDeck.duration());
        if (rightWaveform) rightWaveform->setPosition(rightPosition, rightDeck.duration());
        if (leftMeter) leftMeter->setValue(int(engine.deckPeak(0) * 1000.0f));
        if (rightMeter) rightMeter->setValue(int(engine.deckPeak(1) * 1000.0f));
        const qint64 leftDuration = leftDeck.duration();
        const qint64 rightDuration = rightDeck.duration();
        if (leftSeek->maximum() != leftDuration) leftSeek->setRange(0, int(qMin<qint64>(leftDuration, INT_MAX)));
        if (rightSeek->maximum() != rightDuration) rightSeek->setRange(0, int(qMin<qint64>(rightDuration, INT_MAX)));
    });
    positionTimer->start(40);
    QSettings settings("ARECSON", "DJ STUDIO");
    const QStringList actionKeys = {"PLAY_A","CUE_A","PLAY_B","CUE_B","CROSSFADER","VOLUME_A","VOLUME_B","PITCH_A","PITCH_B","JOG_A","JOG_B","JOG_TOUCH_A","JOG_TOUCH_B","HOTCUE_A1","HOTCUE_A2","HOTCUE_A3","HOTCUE_A4","HOTCUE_B1","HOTCUE_B2","HOTCUE_B3","HOTCUE_B4","LOW_A","MID_A","HIGH_A","FILTER_A","LOW_B","MID_B","HIGH_B","FILTER_B","MASTER"};
    for (const QString &key : actionKeys) midiMap.insert(key, settings.value("midi/" + key).toString());
    refreshAudioDevices();
    refreshMidiDevices();
    updateMix();
    statusBar()->showMessage(engine.hasIndependentCueOutput()
        ? "Ready — 4-channel output detected. Set the Numark as the system audio output for headphone CUE."
        : "Ready — stereo output only. Headphone CUE needs a 4-channel USB audio device; select the Numark as system output.");
}

void MainWindow::refreshAudioDevices()
{
    audioOutputs->blockSignals(true);
    audioOutputs->clear();
    audioOutputs->addItem("System default output");
    const auto devices = engine.outputDevices();
    for (const auto &device : devices) {
        QString label = QString::fromStdString(device.name);
        if (device.isDefault) label += " (system default)";
        audioOutputs->addItem(label);
    }
    audioOutputs->blockSignals(false);
    audioOutputs->setCurrentIndex(0);
    const bool ok = engine.start(-1);
    statusBar()->showMessage(ok
        ? (engine.hasIndependentCueOutput() ? "Audio ready — 4-channel output detected." : "Audio ready — stereo output. Choose a 4-channel device for headphone CUE.")
        : "No audio output could be opened.");
}

void MainWindow::refreshMidiDevices()
{
    midi.refresh();
    midiDevices->blockSignals(true);
    midiDevices->clear();
    const QStringList devices = midi.availableInputs();
    midiDevices->addItems(devices);
    if (devices.isEmpty()) midiDevices->addItem("No MIDI input detected");
    midiDevices->blockSignals(false);
    if (!devices.isEmpty()) {
        midiDevices->setCurrentIndex(0);
        midi.openInput(0);
    } else {
        midiActivity->setText("No MIDI input found. Check the USB cable and MIDI device connection.");
    }
}

QWidget *MainWindow::buildDeck(const QString &name, Deck *deck, QLabel **trackLabel,
                               QSlider **volume, QSlider **seek, QLabel **timeLabel)
{
    auto *box = new QGroupBox(name == "DECK A" ? "PLAYER 1  /  LEFT DECK" : "PLAYER 2  /  RIGHT DECK");
    box->setObjectName(name == "DECK A" ? "deckA" : "deckB");
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(12, 14, 12, 12);
    v->setSpacing(8);
    auto *deckTopBar = new QHBoxLayout;
    auto *deckIdentity = new QLabel(name == "DECK A" ? "A  /  PLAYER" : "B  /  PLAYER");
    deckIdentity->setStyleSheet("font-size:13px;font-weight:900;color:#c3b9ff;letter-spacing:2px");
    auto *bpmDisplay = new QLabel("JOG  •  CUE  •  HOT CUE");
    bpmDisplay->setStyleSheet("font-size:11px;font-weight:800;color:#ffb18f;background:#0b0e16;border:1px solid #343b52;border-radius:5px;padding:7px");
    auto *quickLoad = new QPushButton("＋  OPEN");
    quickLoad->setObjectName("load");
    quickLoad->setToolTip("Open a music file for this deck");
    deckTopBar->addWidget(deckIdentity);
    deckTopBar->addStretch(1);
    deckTopBar->addWidget(bpmDisplay);
    deckTopBar->addWidget(quickLoad);
    v->addLayout(deckTopBar);
    *trackLabel = new QLabel("Drop a song here or press OPEN");
    (*trackLabel)->setObjectName("track");
    (*trackLabel)->setMinimumHeight(64);
    (*trackLabel)->setWordWrap(true);
    v->addWidget(*trackLabel);
    auto *waveform = new WaveformWidget;
    waveform->setMinimumHeight(150);
    waveform->setMaximumHeight(190);
    v->addWidget(waveform);
    if (deck == &leftDeck) leftWaveform = waveform; else rightWaveform = waveform;

    // Interactive jog wheel with relative track nudging.
    auto *jogRow = new QHBoxLayout;
    auto *jogColumn = new QVBoxLayout;
    auto *jogTitle = new QLabel(deck == &leftDeck ? "PLATTER  /  DECK A" : "PLATTER  /  DECK B");
    jogTitle->setAlignment(Qt::AlignHCenter);
    jogTitle->setStyleSheet("color:#aeb6ca;font-size:11px;font-weight:800;letter-spacing:1px");
    auto *jog = new QDial;
    jog->setRange(0,127);
    jog->setWrapping(true);
    jog->setNotchesVisible(true);
    jog->setFixedSize(154,154);
    jog->setToolTip("Drag the virtual jog wheel to nudge the playing track");
    jog->setStyleSheet("QDial{background:qradialgradient(cx:0.45,cy:0.38,radius:0.72,stop:0 #454b5c,stop:0.18 #252b39,stop:0.55 #10141e,stop:0.78 #343b4b,stop:1 #090c12);color:#ff946e;} QDial::groove{background:#a99bff;}");
    jogColumn->addWidget(jogTitle);
    jogColumn->addWidget(jog,0,Qt::AlignHCenter);
    auto *jogHint = new QLabel("TOUCH PLATTER  •  ROTATE TO SCRATCH");
    jogHint->setAlignment(Qt::AlignHCenter);
    jogHint->setStyleSheet("color:#78839b;font-size:10px;font-weight:700");
    jogColumn->addWidget(jogHint);
    jogRow->addStretch(1);
    jogRow->addLayout(jogColumn);
    jogRow->addStretch(1);
    v->addLayout(jogRow);
    auto *lastJogValue = new int(0);
    connect(jog, &QAbstractSlider::sliderPressed, this, [deck] {
        deck->setJogTouch(true);
    });
    connect(jog, &QAbstractSlider::sliderReleased, this, [deck] {
        deck->setJogRate(0.0f);
        deck->setJogTouch(false);
    });
    connect(jog, &QDial::valueChanged, this, [deck,lastJogValue](int value) {
        int delta = value - *lastJogValue;
        if (delta > 63) delta -= 128;
        if (delta < -63) delta += 128;
        *lastJogValue = value;
        if (delta != 0)
            deck->setJogRate(static_cast<float>(delta) * 0.35f);
    });

    connect(quickLoad, &QPushButton::clicked, this, [this,deck,waveform]() { loadTrackIntoDeck(deck, waveform); });
    connect(deck, &Deck::trackLoaded, *trackLabel, &QLabel::setText);
    auto *controls = new QHBoxLayout;
    auto *play = new QPushButton("▶  PLAY"); play->setObjectName("play"); play->setMinimumHeight(54); play->setCheckable(true);
    auto *pause = new QPushButton("Ⅱ  PAUSE");
    auto *cue = new QPushButton("CUE");
    auto *stop = new QPushButton("STOP");
    controls->addWidget(play); controls->addWidget(pause); controls->addWidget(cue); controls->addWidget(stop);
    v->addLayout(controls);
    connect(play,&QPushButton::clicked,deck,&Deck::play);
    connect(pause,&QPushButton::clicked,deck,&Deck::pause);
    connect(cue,&QPushButton::clicked,deck,&Deck::returnToCue);
    connect(stop,&QPushButton::clicked,deck,&Deck::stop);
    // Keep the software transport indicator synchronized with playback,
    // regardless of whether PLAY/PAUSE came from mouse or physical MIDI.
    connect(deck, &Deck::playbackChanged, play, [play](bool playing) {
        play->setChecked(playing);
        play->setText(playing ? "▶  PLAYING" : "▶  PLAY");
    });
    auto *cueSet = new QPushButton("SET CUE HERE");
    v->addWidget(cueSet);
    connect(cueSet,&QPushButton::clicked,deck,&Deck::setCue);

    *seek = new QSlider(Qt::Horizontal);
    (*seek)->setRange(0,0);
    v->addWidget(*seek);
    *timeLabel = new QLabel("00:00 / 00:00");
    v->addWidget(*timeLabel);
    connect(*seek,&QSlider::sliderMoved,deck,&Deck::seek);

    auto *volRow = new QHBoxLayout;
    auto *volumeTitle = new QLabel("CHANNEL VOLUME  (0–100%)");
    volumeTitle->setMinimumWidth(190);
    volRow->addWidget(volumeTitle);
    *volume = new QSlider(Qt::Horizontal);
    (*volume)->setRange(0,100); (*volume)->setValue(85);
    volRow->addWidget(*volume,1);
    auto *volumeValue = new QLabel("85%");
    volumeValue->setMinimumWidth(42);
    volRow->addWidget(volumeValue);
    connect(*volume, &QSlider::valueChanged, volumeValue, [volumeValue](int value){ volumeValue->setText(QString::number(value)+"%"); });
    v->addLayout(volRow);
    auto *meterRow = new QHBoxLayout;
    auto *meterTitle = new QLabel("VU METER  /  AUDIO SIGNAL");
    meterTitle->setMinimumWidth(190);
    meterRow->addWidget(meterTitle);
    auto *meter = new QProgressBar;
    meter->setRange(0,1000); meter->setTextVisible(true); meter->setFormat("VU  %p%"); meter->setMinimumHeight(20);
    meter->setStyleSheet("QProgressBar{background:#202638;border:1px solid #414968;border-radius:5px;color:#edf0fa;text-align:center;} QProgressBar::chunk{background:#ff946e;border-radius:4px;}");
    meterRow->addWidget(meter,1);
    if (deck == &leftDeck) leftMeter = meter; else rightMeter = meter;
    v->addLayout(meterRow);
    connect(*volume,&QSlider::valueChanged,this,[this](int){ updateMix(); });
    auto *eqBox = new QGroupBox("CHANNEL EQ  /  FILTER — ROTARY CONTROLS");
    auto *eqLayout = new QHBoxLayout(eqBox);
    eqLayout->setSpacing(12);
    auto makeEqDial = [eqBox, eqLayout](const QString &name, const QString &description) {
        auto *column = new QVBoxLayout;
        auto *label = new QLabel(name);
        label->setAlignment(Qt::AlignHCenter);
        label->setStyleSheet("font-size:12px;font-weight:900;color:#c3b9ff;letter-spacing:1px");
        auto *dial = new QDial;
        dial->setRange(1,10);
        dial->setValue(5);
        dial->setNotchesVisible(true);
        dial->setWrapping(false);
        dial->setFixedSize(82,82);
        dial->setToolTip(description);
        dial->setStyleSheet("QDial{background:#171c29;color:#c3b9ff;} QDial::groove{background:#343b52;}");
        auto *scale = new QLabel("1  2  3  4  5  6  7  8  9  10");
        scale->setAlignment(Qt::AlignHCenter);
        scale->setStyleSheet("font-size:10px;color:#aeb6ca;font-weight:700");
        auto *value = new QLabel("5 / 10");
        value->setAlignment(Qt::AlignHCenter);
        value->setStyleSheet("color:#f2f3fa;font-weight:800");
        QObject::connect(dial, &QDial::valueChanged, value, [value](int v){ value->setText(QString::number(v)+" / 10"); });
        column->addWidget(label);
        column->addWidget(dial,0,Qt::AlignHCenter);
        column->addWidget(scale);
        column->addWidget(value);
        column->addWidget(new QLabel(description),0,Qt::AlignHCenter);
        eqLayout->addLayout(column,1);
        return dial;
    };
    auto *low = makeEqDial("LOW", "Bass frequencies");
    auto *mid = makeEqDial("MID", "Middle frequencies");
    auto *high = makeEqDial("HIGH", "Treble frequencies");
    auto *filter = makeEqDial("FILTER", "Low-pass / high-pass filter");
    const QString deckSuffix = deck == &leftDeck ? "_A" : "_B";
    midiDials.insert("LOW" + deckSuffix, low);
    midiDials.insert("MID" + deckSuffix, mid);
    midiDials.insert("HIGH" + deckSuffix, high);
    midiDials.insert("FILTER" + deckSuffix, filter);
    auto applyEq = [deck, low, mid, high] {
        const auto gain = [](int v) { return v <= 5 ? (v - 5) * 6 : int((v - 5) * 2.4f); };
        deck->setEq(gain(low->value()), gain(mid->value()), gain(high->value()));
    };
    connect(low, &QDial::valueChanged, this, [applyEq](int){ applyEq(); });
    connect(mid, &QDial::valueChanged, this, [applyEq](int){ applyEq(); });
    connect(high, &QDial::valueChanged, this, [applyEq](int){ applyEq(); });
    connect(filter, &QDial::valueChanged, this, [deck](int value) {
        deck->setFilter((value - 5) / 5.0f);
    });
    v->addWidget(eqBox);
    auto *pitchRow = new QHBoxLayout;
    pitchRow->addWidget(new QLabel("PITCH ±8%"));
    QSlider *pitch = new QSlider(Qt::Horizontal);
    pitch->setRange(-8, 8); pitch->setValue(0); pitchRow->addWidget(pitch, 1);
    v->addLayout(pitchRow);
    if (deck == &leftDeck) leftPitch = pitch; else rightPitch = pitch;
    connect(pitch, &QSlider::valueChanged, deck, [deck](int value){ deck->setPitch(value); });
    auto *cueMonitor = new QCheckBox("CUE TO HEADPHONES");
    v->addWidget(cueMonitor);
    connect(cueMonitor, &QCheckBox::toggled, deck, [deck](bool enabled){ deck->setCueMonitor(enabled); });
    auto *padModeRow = new QHBoxLayout;
    const QStringList modes = {"HOT CUE", "AUTO LOOP", "MANUAL LOOP"};
    auto *modeGroup = new QButtonGroup(box);
    modeGroup->setExclusive(true);
    auto *currentPadMode = new QString("HOT CUE");
    for (const QString &mode : modes) {
        auto *modeButton = new QPushButton(mode);
        modeButton->setMinimumHeight(30);
        modeButton->setStyleSheet("QPushButton{background:#252b3a;color:#aeb6ca;border:1px solid #414968;border-radius:5px;font-size:10px;font-weight:800;padding:6px;} QPushButton:checked{background:#594b8f;color:white;}");
        modeButton->setCheckable(true);
        modeGroup->addButton(modeButton);
        if (mode == "HOT CUE") modeButton->setChecked(true);
        connect(modeButton, &QPushButton::clicked, this, [currentPadMode, mode] { *currentPadMode = mode; });
        padModeRow->addWidget(modeButton);
    }
    v->addLayout(padModeRow);
    auto *pads = new QGridLayout;
    pads->setSpacing(8);
    for (int i=0; i<4; ++i) {
        auto *pad = new QPushButton(QString("HOT CUE %1").arg(i+1));
        pad->setMinimumHeight(54);
        pad->setStyleSheet(QString("QPushButton{background:%1;border:1px solid %2;border-radius:9px;color:#fff;font-size:11px;font-weight:900;} QPushButton:pressed{background:#ff946e;}").arg(i%2==0 ? "#493d70" : "#303b58", i%2==0 ? "#8f7bd4" : "#63769e"));
        pads->addWidget(pad, i/2, i%2);
        connect(pad,&QPushButton::clicked,this,[deck,i,pad,currentPadMode]{
            if (*currentPadMode == "HOT CUE") {
                deck->triggerHotCue(i);
                pad->setText(QString("HOT CUE %1").arg(i+1));
            } else if (*currentPadMode == "AUTO LOOP") {
                static const double sizes[] = {1.0, 2.0, 4.0, 8.0};
                deck->toggleBeatLoop(sizes[i]);
            } else {
                if (i == 0) deck->setLoopIn();
                else if (i == 1) deck->setLoopOut();
                else if (i == 2) deck->toggleLoop();
            }
        });
    }
    v->addLayout(pads);
    auto *loopRow = new QHBoxLayout;
    const QList<QPair<QString, double>> loopSizes = {
        {"1/2", 0.5}, {"1", 1.0}, {"2", 2.0}, {"4", 4.0}, {"8", 8.0}
    };
    for (const auto &loop : loopSizes) {
        auto *loopButton = new QPushButton(loop.first + " BEAT");
        loopButton->setCheckable(true);
        loopButton->setMinimumHeight(28);
        loopButton->setStyleSheet("QPushButton{background:#202638;color:#c3b9ff;border:1px solid #414968;border-radius:5px;font-size:10px;font-weight:800;padding:5px;} QPushButton:checked{background:#5b477e;color:#fff;border-color:#c3b9ff;}");
        loopRow->addWidget(loopButton);
        connect(loopButton, &QPushButton::clicked, this, [deck, loopButton, beats=loop.second](bool checked) {
            if (checked) {
                deck->toggleBeatLoop(beats);
                if (!deck->loopActive()) loopButton->setChecked(false);
            } else if (deck->loopActive()) {
                deck->toggleBeatLoop(beats);
            }
        });
    }
    v->addLayout(loopRow);
    return box;
}

void MainWindow::beginMidiLearn(const QString &action, const QString &label)
{
    learningAction = action;
    midiActivity->setText(label + ": press or move the desired control on your Numark Party Mix Live now.");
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

    if (!learningAction.isEmpty()) {
        // Do not accidentally learn the release half of a button press.
        // Continuous controllers (CC) can legitimately send a value of zero.
        const bool learnable = (messageType == 0xB0) || noteOn ||
                               (messageType != 0x80 && messageType != 0x90 && data2 > 0);
        if (!learnable) return;
        midiMap.insert(learningAction, eventKey);
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.setValue("midi/" + learningAction, eventKey);
        midiActivity->setText("Learned " + learningAction + " = MIDI " + eventKey + " (including channel). Saved.");
        learningAction.clear();
    } else {
        // Note Off is delivered as value zero so touch/release actions work.
        // Ignore zero-velocity events for all other message types.
        if (noteOff || noteOn || messageType == 0xB0) {
            for (auto it = midiMap.cbegin(); it != midiMap.cend(); ++it) {
                if (it.value() == eventKey) activateMidiAction(it.key(), noteOff ? 0 : data2);
            }
        }
        midiActivity->setText(QString("MIDI %1   DATA 1 %2   VALUE %3")
            .arg(status,2,16,QLatin1Char('0')).arg(data1).arg(data2).toUpper());
    }
}
void MainWindow::activateMidiAction(const QString &action, int value)
{
    const bool pressed = value > 0;
    if (action == "PLAY_A" && pressed) leftDeck.play();
    else if (action == "CUE_A" && pressed) leftDeck.returnToCue();
    else if (action == "PLAY_B" && pressed) rightDeck.play();
    else if (action == "CUE_B" && pressed) rightDeck.returnToCue();
    else if (action == "CROSSFADER") crossfader->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "MASTER") masterVolume->setValue(qBound(0, value * 100 / 127, 100));
    else if (action == "VOLUME_A") leftVolume->setValue(value * 100 / 127);
    else if (action == "VOLUME_B") rightVolume->setValue(value * 100 / 127);
    else if (action == "PITCH_A") leftPitch->setValue(qBound(-8, (value-64)*8/63, 8));
    else if (action == "PITCH_B") rightPitch->setValue(qBound(-8, (value-64)*8/63, 8));
    else if (midiDials.contains(action)) {
        const int dialValue = qBound(1, 1 + (value * 9 / 127), 10);
        midiDials.value(action)->setValue(dialValue);
    }
    else if (action == "JOG_TOUCH_A") leftDeck.setJogTouch(pressed);
    else if (action == "JOG_TOUCH_B") rightDeck.setJogTouch(pressed);
    else if (action == "JOG_A" || action == "JOG_B") {
        // Relative encoders send short signed increments. Apply each increment
        // as a brief scrub impulse and return to normal speed when movement stops;
        // otherwise the last encoder value would keep the deck running fast.
        static quint64 jogASequence = 0;
        static quint64 jogBSequence = 0;
        const bool deckA = action == "JOG_A";
        quint64 &sequence = deckA ? jogASequence : jogBSequence;
        const int delta = value > 64 ? value - 128 : value;
        Deck *target = deckA ? &leftDeck : &rightDeck;
        if (delta != 0) {
            target->setJogRate(static_cast<float>(delta) * 0.35f);
            const quint64 thisImpulse = ++sequence;
            quint64 *sequencePtr = &sequence;
            QTimer::singleShot(45, this, [target, sequencePtr, thisImpulse] {
                if (*sequencePtr == thisImpulse) target->setJogRate(0.0f);
            });
        }
    }
    else if (action.startsWith("HOTCUE_A") && pressed) leftDeck.triggerHotCue(action.right(1).toInt()-1);
    else if (action.startsWith("HOTCUE_B") && pressed) rightDeck.triggerHotCue(action.right(1).toInt()-1);
}
void MainWindow::refreshDeck(Deck *deck, QSlider *seek, QLabel *label, qint64 position)
{
    if (!seek->isSliderDown()) seek->setValue(int(position));
    label->setText(timeText(position) + " / " + timeText(deck->duration()));
}
void MainWindow::updateMix()
{
    const float x = crossfader ? crossfader->value()/100.0f : 0.5f;
    const float a = leftVolume ? leftVolume->value()/100.0f : 0.85f;
    const float b = rightVolume ? rightVolume->value()/100.0f : 0.85f;
    engine.setMasterGain(masterGain);
    engine.setCrossfader(x);
    leftDeck.setGain(a);
    rightDeck.setGain(b);
}

void MainWindow::loadTrackIntoDeck(Deck *deck, WaveformWidget *waveform)
{
    const QString file = QFileDialog::getOpenFileName(this, "Open music file", QString(),
        "Audio files (*.mp3 *.wav *.flac *.ogg *.m4a *.aac);;All files (*)");
    if (file.isEmpty()) return;
    if (waveform) waveform->loadFile(file);
    if (deck) deck->load(QUrl::fromLocalFile(file));
    statusBar()->showMessage("Loaded: " + QFileInfo(file).fileName(), 4000);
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
        statusBar()->showMessage(QString("Deck %1 loaded: %2").arg(deckA ? "A" : "B", QFileInfo(file).fileName()), 5000);
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}
