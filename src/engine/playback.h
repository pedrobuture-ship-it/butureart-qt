#pragma once

#include <QString>
#include <QVector>

#include "engine/animdoc.h"

// Sequência de índices de quadro, um por "tick" (1/fps), respeitando a duração de cada quadro (porta de playback.ts).
QVector<int> playbackSequence(const QVector<Frame> &frames, const QString &loop);
int indexAtTick(const QVector<int> &seq, qint64 tick, const QString &loop);
