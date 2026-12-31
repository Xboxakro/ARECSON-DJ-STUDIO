#pragma once

#include <QObject>
#include <QStringList>

class MidiManager final : public QObject
{
    Q_OBJECT
public:
    explicit MidiManager(QObject *parent = nullptr);
    QStringList availableInputs() const;
    bool isAvailable() const;

private:
    QStringList inputs;
    bool backendAvailable = false;
};
