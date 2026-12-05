#include "items/animpreview.h"

#include <QPainter>
#include <algorithm>

#include "engine/playback.h"

AnimPreview::AnimPreview(QQuickItem *parent) : QQuickPaintedItem(parent) {
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &AnimPreview::onTick);
}

void AnimPreview::setEditor(Editor *e) {
    if (e == m_editor) return;
    if (m_editor) m_editor->disconnect(this);
    m_editor = e;
    if (m_editor) {
        // trocar de animação, estrutura ou edição: recalcula a sequência e redesenha
        connect(m_editor, &Editor::docChanged, this, [this] { rebuildSequence(); m_tick = 0; show(0); restartTimer(); });
        connect(m_editor, &Editor::framesChanged, this, [this] { rebuildSequence(); show(m_follow && m_editor ? m_editor->frame() : m_index); });
        connect(m_editor, &Editor::layersChanged, this, [this] { m_imgFrame = -1; show(m_index); });
        connect(m_editor, &Editor::animChanged, this, [this] { rebuildSequence(); restartTimer(); });
        connect(m_editor, &Editor::frameChanged, this, [this] { if (m_follow && m_editor) show(m_editor->frame()); });
    }
    rebuildSequence();
    show(0);
    restartTimer();
    emit editorChanged();
}

void AnimPreview::rebuildSequence() {
    if (!m_editor || !m_editor->doc()) { m_seq.clear(); return; }
    m_seq = playbackSequence(m_editor->doc()->frames, m_editor->doc()->loop);
}

void AnimPreview::restartTimer() {
    m_timer.stop();
    if (!m_playing || m_follow || !m_editor || !m_editor->doc() || m_seq.isEmpty()) return;
    m_timer.start(std::max(1, int(1000.0 / (m_editor->doc()->fps * m_speed))));
}

void AnimPreview::onTick() {
    if (!m_editor || !m_editor->doc() || m_seq.isEmpty()) return;
    ++m_tick;
    show(indexAtTick(m_seq, m_tick, m_editor->doc()->loop));
}

void AnimPreview::setPlaying(bool v) {
    if (v == m_playing) return;
    m_playing = v;
    restartTimer();
    emit playingChanged();
}

void AnimPreview::setSpeed(double v) {
    v = std::clamp(v, 0.1, 4.0);
    if (qFuzzyCompare(v, m_speed)) return;
    m_speed = v;
    restartTimer();
    emit speedChanged();
}

void AnimPreview::setBackground(const QString &b) {
    if (b == m_bg) return;
    m_bg = b;
    update();
    emit backgroundChanged();
}

void AnimPreview::setFollowEditor(bool v) {
    if (v == m_follow) return;
    m_follow = v;
    if (m_follow && m_editor) show(m_editor->frame());
    restartTimer();
    emit followChanged();
}

void AnimPreview::show(int index) {
    AnimDoc *d = m_editor ? m_editor->doc() : nullptr;
    if (!d || d->frames.isEmpty()) { m_img = QImage(); m_imgFrame = -1; update(); return; }
    index = std::clamp(index, 0, int(d->frames.size()) - 1);
    const int rev = d->frames[index].rev;
    if (index != m_imgFrame || rev != m_imgRev || m_img.size() != d->size()) {
        if (m_img.size() != d->size()) m_img = QImage(d->size(), QImage::Format_ARGB32_Premultiplied);
        composeFrame(*d, index, QRect(), m_img, {ComposeOpts::Playback});
        m_imgFrame = index;
        m_imgRev = rev;
    }
    if (index != m_index) { m_index = index; emit frameChanged(); }
    update();
}

void AnimPreview::paint(QPainter *p) {
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF all(0, 0, width(), height());
    if (m_img.isNull()) { p->fillRect(all, QColor("#111113")); return; }
    const double s = std::min(width() / m_img.width(), height() / m_img.height());
    const QRectF r(0, 0, m_img.width() * s, m_img.height() * s);
    const QRectF dst = QRectF(QPointF((width() - r.width()) / 2, (height() - r.height()) / 2), r.size());
    p->fillRect(all, m_bg == "light" ? QColor("#f2f2f4") : QColor("#111113"));
    if (m_bg == "checker") {
        p->save();
        p->setClipRect(dst);
        const int cs = 12;
        for (int y = 0; y * cs < dst.height(); ++y)
            for (int x = 0; x * cs < dst.width(); ++x)
                p->fillRect(QRectF(dst.x() + x * cs, dst.y() + y * cs, cs, cs), (x + y) % 2 ? QColor("#d9d9de") : QColor("#f2f2f4"));
        p->restore();
    }
    p->drawImage(dst, m_img);
}
