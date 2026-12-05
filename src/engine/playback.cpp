#include "playback.h"

#include <algorithm>

QVector<int> playbackSequence(const QVector<Frame> &frames, const QString &loop) {
    QVector<int> seq;
    for (int i = 0; i < frames.size(); ++i)
        for (int k = 0; k < std::max(1, frames[i].hold); ++k) seq << i;
    if (loop == "pingpong" && frames.size() > 2)
        for (int i = frames.size() - 2; i >= 1; --i)
            for (int k = 0; k < std::max(1, frames[i].hold); ++k) seq << i;
    return seq;
}

int indexAtTick(const QVector<int> &seq, qint64 tick, const QString &loop) {
    if (seq.isEmpty()) return 0;
    if (loop == "once") return seq[std::min<qint64>(tick, seq.size() - 1)];
    return seq[((tick % seq.size()) + seq.size()) % seq.size()];
}
