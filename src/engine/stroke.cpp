#include "stroke.h"

#include <algorithm>
#include <cmath>

namespace {
inline int div255(int x) { x += 128; return (x + (x >> 8)) >> 8; }
}

StrokeSession::StrokeSession(AnimDoc *doc, int frame, const LayerDef &layer, const BrushDef &brush, const QColor &color,
                             bool erase, double sizeOverride, const SmoothingOptions &smoothing, double zoom)
    : m_doc(doc), m_frame(frame), m_layerId(layer.id), m_brush(brush), m_color(color),
      m_erase(erase || brush.kind == BrushDef::Eraser), m_walker(brush), m_smoother(smoothing, zoom, this) {
    if (sizeOverride > 0) m_brush.size = sizeOverride;
    m_walker = StampWalker(m_brush);
    m_before = doc->ensureCel(frame, layer.id).copy();   // cópia profunda: o estado antes do traço
    m_mask = QImage(doc->width(), doc->height(), QImage::Format_Alpha8);
    m_mask.fill(0);
    m_rec.layer = layer.id;
    m_rec.brush = m_brush.id;
    m_rec.size = m_brush.size;
    m_rec.color = color.name();
    m_rec.erase = m_erase;
}

void StrokeSession::emit_(const QVector<Stamp> &stamps) {
    for (const Stamp &s : stamps) {
        const QRect r = stampMask(m_mask, s, m_brush.hardness);
        if (!r.isEmpty()) m_pending = m_pending.united(r);
    }
}

void StrokeSession::begin(double x, double y, double p, double t) {
    m_rec.points.push_back({x, y, p});
    m_began = true;
    emit_(m_walker.start({x, y, p}));
    m_smoother.begin({x, y, p, t});
    if (!m_pending.isEmpty()) apply(m_pending);
}

// Saídas do suavizador: a reta e a Bézier viram carimbos igualmente espaçados (pressão linear em t).
void StrokeSession::line(const SPoint &, const SPoint &b) {
    emit_(m_walker.move({b.x, b.y, b.p}));
}

void StrokeSession::bezier(const SPoint &a, const QPointF &c1, const QPointF &c2, const SPoint &b) {
    const double chord = std::hypot(b.x - a.x, b.y - a.y);
    const int n = std::clamp(int(std::ceil(chord / 1.5)), 1, 96);
    for (int i = 1; i <= n; ++i) {
        const double t = double(i) / n, u = 1 - t;
        const double x = u * u * u * a.x + 3 * u * u * t * c1.x() + 3 * u * t * t * c2.x() + t * t * t * b.x;
        const double y = u * u * u * a.y + 3 * u * u * t * c1.y() + 3 * u * t * t * c2.y() + t * t * t * b.y;
        emit_(m_walker.move({x, y, a.p + (b.p - a.p) * t}));
    }
}

void StrokeSession::add(double x, double y, double p, double t) {
    m_rec.points.push_back({x, y, p});
    if (!m_began) { begin(x, y, p, t); return; }
    m_smoother.add({x, y, p, t});
    if (!m_pending.isEmpty()) apply(m_pending);
}

QRect StrokeSession::takeDirty() {
    const QRect r = m_pending;
    m_total = m_total.united(r);
    m_pending = QRect();
    return r;
}

void StrokeSession::apply(const QRect &rect) {
    const QRect r = rect.intersected(QRect(QPoint(0, 0), m_doc->size()));
    if (r.isEmpty()) return;
    QImage &cel = m_doc->ensureCel(m_frame, m_layerId);
    const int cr = m_color.red(), cg = m_color.green(), cb = m_color.blue();
    const int opa = int(std::lround(std::clamp(m_brush.opacity, 0.0, 1.0) * 255));
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const QRgb *src = reinterpret_cast<const QRgb *>(m_before.constScanLine(y));
        const uchar *mk = m_mask.constScanLine(y);
        QRgb *dst = reinterpret_cast<QRgb *>(cel.scanLine(y));
        for (int x = r.left(); x <= r.right(); ++x) {
            const int m = mk[x];
            if (!m) { dst[x] = src[x]; continue; }
            const int a = div255(m * opa);
            const int ia = 255 - a;
            const QRgb d = src[x];
            if (m_erase) {
                dst[x] = qRgba(div255(qRed(d) * ia), div255(qGreen(d) * ia), div255(qBlue(d) * ia), div255(qAlpha(d) * ia));
            } else {
                dst[x] = qRgba(div255(cr * a) + div255(qRed(d) * ia), div255(cg * a) + div255(qGreen(d) * ia),
                               div255(cb * a) + div255(qBlue(d) * ia), a + div255(qAlpha(d) * ia));
            }
        }
    }
    m_doc->markDirty(m_frame);
}

QRect StrokeSession::end() {
    // fecha a curva até a última amostra, para o traço terminar onde a caneta levantou
    if (m_began) {
        m_smoother.end();
        if (!m_pending.isEmpty()) apply(m_pending);
    }
    m_tail = m_pending;
    takeDirty();
    if (m_total.isEmpty()) return {};
    AnimDoc *doc = m_doc;
    const QString uid = doc->frames[m_frame].uid;
    const int frame = m_frame;
    const QString layer = m_layerId;
    const QRect rect = m_total;
    const QImage beforePatch = m_before.copy(rect);
    const QImage afterPatch = doc->ensureCel(frame, layer).copy(rect);
    const StrokeRec rec = m_rec;
    Command c;
    c.label = m_erase ? "Apagar" : "Traço";
    c.bytes = beforePatch.sizeInBytes() * 2;
    c.undo = [=] {
        const int f = doc->frameIndex(uid);
        if (f < 0) return;
        putPatch(doc->ensureCel(f, layer), beforePatch, rect.topLeft());
        auto &list = doc->frames[f].strokes;
        if (!list.isEmpty()) list.removeLast();
        doc->notifyPainted(f, rect);
        doc->notifyEdited(f);
    };
    c.redo = [=] {
        const int f = doc->frameIndex(uid);
        if (f < 0) return;
        putPatch(doc->ensureCel(f, layer), afterPatch, rect.topLeft());
        doc->frames[f].strokes.push_back(rec);
        doc->notifyPainted(f, rect);
        doc->notifyEdited(f);
    };
    doc->frames[frame].strokes.push_back(rec);
    doc->history.push(std::move(c));
    doc->notifyEdited(frame);
    return rect;
}
