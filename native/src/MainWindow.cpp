#include "MainWindow.h"
#include <QFileDialog>
#include <QHBoxLayout>
#include <QBoxLayout>
#include <QFrame>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QStatusBar>
#include <QFileInfo>
#include <climits>
#include <QSettings>
#include <QTimer>
#include <QScrollArea>
#include <QtGlobal>
#include <utility>

static QString timeText(qint64 ms)
{
    const qint64 seconds = qMax<qint64>(0, ms / 1000);
    return QString("%1:%2").arg(seconds / 60, 2, 10, QLatin1Char('0'))
                           .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), leftDeck(&engine, 0), rightDeck(&engine, 1)
{
    setWindowTitle("ARECSON DJ STUDIO — Native Edition");
#if defined(Q_OS_ANDROID)
    resize(800, 1280);
    setMinimumSize(320, 480);
#else
    resize(1180, 760);
    setMinimumSize(900, 620);
#endif
    setStyleSheet(R"(
        QMainWindow, QWidget { background:#10141d; color:#e8edf7; }
        QGroupBox { border:1px solid #30394b; border-radius:12px; margin-top:14px; padding:16px; font-weight:700; }
        QGroupBox::title { subcontrol-origin:margin; left:14px; padding:0 6px; color:#58d6c8; }
        QPushButton { background:#202a3a; border:1px solid #3b4960; border-radius:8px; padding:10px 16px; font-weight:600; }
        QPushButton:hover { background:#2b3a50; }
        QPushButton#play { background:#087f78; border-color:#18b8a9; }
        QPushButton#load { background:#263c58; }
        QLabel#track { background:#080c13; border:1px solid #293449; border-radius:6px; padding:12px; color:#58d6c8; }
        QLabel#activity { background:#080c13; border:1px solid #293449; border-radius:6px; padding:8px; color:#58d6c8; }
        QSlider::groove:horizontal { height:6px; background:#30394b; border-radius:3px; }
        QSlider::handle:horizontal { background:#58d6c8; width:15px; margin:-5px 0; border-radius:7px; }
        QSlider::groove:vertical { width:6px; background:#30394b; border-radius:3px; }
        QSlider::handle:vertical { background:#58d6c8; height:15px; margin:0 -5px; border-radius:7px; }
        QComboBox { background:#202a3a; border:1px solid #3b4960; padding:8px; border-radius:6px; }
    )");

    auto *root = new QWidget;
    auto *layout = new QVBoxLayout(root);
    auto *header = new QHBoxLayout;
    auto *brand = new QLabel("ARECSON  /  DJ STUDIO");
    brand->setStyleSheet("font-size:22px;font-weight:900;color:#58d6c8;letter-spacing:2px");
    header->addWidget(brand);
    header->addStretch();
    header->addWidget(new QLabel("NATIVE EDITION  •  NUMARK PARTY MIX LIVE"));
    layout->addLayout(header);

#if defined(Q_OS_ANDROID)
    auto *decks = new QBoxLayout(QBoxLayout::TopToBottom);
#else
    auto *decks = new QBoxLayout(QBoxLayout::LeftToRight);
#endif
    decks->addWidget(buildDeck("DECK A", &leftDeck, &leftTrack, &leftVolume, &leftSeek, &leftTime), 1);
    decks->addWidget(buildDeck("DECK B", &rightDeck, &rightTrack, &rightVolume, &rightSeek, &rightTime), 1);
    layout->addLayout(decks, 1);

    auto *mixer = new QGroupBox("MASTER MIXER");
    auto *mixLayout = new QHBoxLayout(mixer);
    auto *masterBox = new QVBoxLayout;
    masterBox->addWidget(new QLabel("MASTER"));
    masterVolume = new QSlider(Qt::Vertical);
    masterVolume->setRange(0,100); masterVolume->setValue(85); masterVolume->setMinimumHeight(110);
    masterBox->addWidget(masterVolume, 0, Qt::AlignHCenter);
    mixLayout->addLayout(masterBox);
    auto *crossBox = new QVBoxLayout;
    crossBox->addWidget(new QLabel("CROSSFADER"));
    crossfader = new QSlider(Qt::Horizontal);
    crossfader->setRange(0,100); crossfader->setValue(50);
    crossBox->addWidget(crossfader);
    crossBox->addWidget(new QLabel("A  ◀                                  ▶  B"));
    mixLayout->addLayout(crossBox, 1);
    layout->addWidget(mixer);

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
        {"HOTCUE_B3", "Learn B PAD 3"}, {"HOTCUE_B4", "Learn B PAD 4"}
    };
    for (int i = 0; i < learnItems.size(); ++i) {
        const auto item = learnItems.at(i);
        auto *learn = new QPushButton(item.second);
        learnRow->addWidget(learn, i / 5, i % 5);
        connect(learn, &QPushButton::clicked, this, [this, item] {
            beginMidiLearn(item.first, item.second);
        });
    }
    midiLayout->addLayout(learnRow);
    layout->addWidget(midiBox);

#if defined(Q_OS_ANDROID)
    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(root);
    setCentralWidget(scrollArea);
#else
    setCentralWidget(root);
#endif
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
        const qint64 leftPosition = leftDeck.position();
        const qint64 rightPosition = rightDeck.position();
        refreshDeck(&leftDeck, leftSeek, leftTime, leftPosition);
        refreshDeck(&rightDeck, rightSeek, rightTime, rightPosition);
        const qint64 leftDuration = leftDeck.duration();
        const qint64 rightDuration = rightDeck.duration();
        if (leftSeek->maximum() != leftDuration) leftSeek->setRange(0, int(qMin<qint64>(leftDuration, INT_MAX)));
        if (rightSeek->maximum() != rightDuration) rightSeek->setRange(0, int(qMin<qint64>(rightDuration, INT_MAX)));
    });
    positionTimer->start(40);
    QSettings settings("ARECSON", "DJ STUDIO");
    const QStringList actionKeys = {"PLAY_A","CUE_A","PLAY_B","CUE_B","CROSSFADER","VOLUME_A","VOLUME_B","PITCH_A","PITCH_B","JOG_A","JOG_B","JOG_TOUCH_A","JOG_TOUCH_B","HOTCUE_A1","HOTCUE_A2","HOTCUE_A3","HOTCUE_A4","HOTCUE_B1","HOTCUE_B2","HOTCUE_B3","HOTCUE_B4"};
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
    auto *box = new QGroupBox(name);
    auto *v = new QVBoxLayout(box);
    *trackLabel = new QLabel("Load a music file");
    (*trackLabel)->setObjectName("track");
    (*trackLabel)->setMinimumHeight(64);
    (*trackLabel)->setWordWrap(true);
    v->addWidget(*trackLabel);
    auto *load = new QPushButton("LOAD TRACK");
    load->setObjectName("load");
    v->addWidget(load);
    connect(load, &QPushButton::clicked, this, [this,deck]() {
        const QString file = QFileDialog::getOpenFileName(this, "Load audio", QString(),
            "Audio files (*.mp3 *.wav *.flac *.ogg *.m4a *.aac);;All files (*)");
        if (!file.isEmpty()) {
            deck->load(QUrl::fromLocalFile(file));
        }
    });
    connect(deck, &Deck::trackLoaded, *trackLabel, &QLabel::setText);
    auto *controls = new QHBoxLayout;
    auto *play = new QPushButton("▶  PLAY"); play->setObjectName("play");
    auto *pause = new QPushButton("Ⅱ  PAUSE");
    auto *cue = new QPushButton("CUE");
    auto *stop = new QPushButton("STOP");
    controls->addWidget(play); controls->addWidget(pause); controls->addWidget(cue); controls->addWidget(stop);
    v->addLayout(controls);
    connect(play,&QPushButton::clicked,deck,&Deck::play);
    connect(pause,&QPushButton::clicked,deck,&Deck::pause);
    connect(cue,&QPushButton::clicked,deck,&Deck::returnToCue);
    connect(stop,&QPushButton::clicked,deck,&Deck::stop);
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
    volRow->addWidget(new QLabel("CHANNEL LEVEL"));
    *volume = new QSlider(Qt::Horizontal);
    (*volume)->setRange(0,100); (*volume)->setValue(85);
    volRow->addWidget(*volume,1);
    v->addLayout(volRow);
    connect(*volume,&QSlider::valueChanged,this,[this](int){ updateMix(); });
    auto *eqBox = new QGroupBox("3-BAND EQ / FILTER");
    auto *eqLayout = new QGridLayout(eqBox);
    auto makeEqSlider = [eqBox](const QString &name, int initial) {
        auto *row = new QHBoxLayout;
        auto *label = new QLabel(name);
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(-24, 12);
        slider->setValue(initial);
        row->addWidget(label);
        row->addWidget(slider, 1);
        return std::pair<QHBoxLayout*, QSlider*>(row, slider);
    };
    auto low = makeEqSlider("LOW", 0);
    auto mid = makeEqSlider("MID", 0);
    auto high = makeEqSlider("HIGH", 0);
    eqLayout->addLayout(low.first, 0, 0);
    eqLayout->addLayout(mid.first, 1, 0);
    eqLayout->addLayout(high.first, 2, 0);
    auto *filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel("FILTER  LP ◀  ▶ HP"));
    auto *filter = new QSlider(Qt::Horizontal);
    filter->setRange(-100, 100);
    filter->setValue(0);
    filterRow->addWidget(filter, 1);
    eqLayout->addLayout(filterRow, 3, 0);
    v->addWidget(eqBox);
    auto applyEq = [deck, lowSlider=low.second, midSlider=mid.second, highSlider=high.second] {
        deck->setEq(lowSlider->value(), midSlider->value(), highSlider->value());
    };
    connect(low.second, &QSlider::valueChanged, this, [applyEq](int){ applyEq(); });
    connect(mid.second, &QSlider::valueChanged, this, [applyEq](int){ applyEq(); });
    connect(high.second, &QSlider::valueChanged, this, [applyEq](int){ applyEq(); });
    connect(filter, &QSlider::valueChanged, this, [deck](int value) {
        deck->setFilter(value / 100.0f);
    });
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
    auto *pads = new QHBoxLayout;
    for (int i=0; i<4; ++i) { auto *pad = new QPushButton(QString("HOT CUE %1").arg(i+1)); pads->addWidget(pad); connect(pad,&QPushButton::clicked,this,[deck,i]{ deck->setHotCue(i); }); }
    v->addLayout(pads);
    return box;
}

void MainWindow::beginMidiLearn(const QString &action, const QString &label)
{
    learningAction = action;
    midiActivity->setText(label + ": press or move the desired control on your Numark Party Mix Live now.");
}
void MainWindow::handleMidiMessage(int status, int data1, int data2)
{
    const QString eventKey = QString("%1:%2").arg(status).arg(data1);
    if (!learningAction.isEmpty()) {
        midiMap.insert(learningAction, eventKey);
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.setValue("midi/" + learningAction, eventKey);
        midiActivity->setText("Learned " + learningAction + " = MIDI " + eventKey + " (including channel). Saved.");
        learningAction.clear();
    } else {
        for (auto it = midiMap.cbegin(); it != midiMap.cend(); ++it) {
            if (it.value() == eventKey) activateMidiAction(it.key(), data2);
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
    else if (action == "VOLUME_A") leftVolume->setValue(value * 100 / 127);
    else if (action == "VOLUME_B") rightVolume->setValue(value * 100 / 127);
    else if (action == "PITCH_A") leftPitch->setValue(qBound(-8, (value-64)*8/63, 8));
    else if (action == "PITCH_B") rightPitch->setValue(qBound(-8, (value-64)*8/63, 8));
    else if (action == "JOG_TOUCH_A") leftDeck.setJogTouch(pressed);
    else if (action == "JOG_TOUCH_B") rightDeck.setJogTouch(pressed);
    else if (action == "JOG_A" || action == "JOG_B") {
        // Relative MIDI jog: values 1..63 move forward, 65..127 move backward.
        const int delta = value > 64 ? value - 128 : value;
        if (delta != 0) {
            Deck *target = action == "JOG_A" ? &leftDeck : &rightDeck;
            const qint64 next = qBound<qint64>(0, target->position() + delta * 12,
                                                target->duration());
            target->seek(next);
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
