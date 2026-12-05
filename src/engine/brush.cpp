#include "brush.h"

#include <algorithm>
#include <cmath>

QVector<BrushDef> defaultBrushes() {
    auto mk = [](const char *id, const char *name, BrushDef::Kind k, double size, double minSize, double hard, double op,
                 double spacing, bool ps, bool po, double gamma) {
        BrushDef b;
        b.id = id; b.name = name; b.kind = k; b.size = size; b.minSize = minSize; b.hardness = hard; b.opacity = op;
        b.spacing = spacing; b.pressureSize = ps; b.pressureOpacity = po; b.gamma = gamma;
        return b;
    };
    return {
        mk("pencil", "Lápis", BrushDef::Pencil, 8, 0.25, 0.8, 0.9, 0.08, true, true, 0.8),
        mk("ink", "Nanquim", BrushDef::Ink, 10, 0.08, 1, 1, 0.05, true, false, 0.9),
        mk("paint", "Pincel", BrushDef::Paint, 40, 0.4, 0.55, 1, 0.1, true, false, 1),
        mk("eraser", "Borracha", BrushDef::Eraser, 30, 0.3, 0.9, 1, 0.08, true, false, 1),
    };
}

double pressureCurve(double p, double gamma) {
    return std::pow(std::clamp(p, 0.0, 1.0), gamma);
}

Dynamics dynamics(const BrushDef &b, double pressure) {
    const double p = pressureCurve(pressure, b.gamma);
    const double k = b.pressureSize ? b.minSize + (1 - b.minSize) * p : 1;
    const double alpha = b.pressureOpacity ? 0.15 + 0.85 * p : 1;
    return {std::max(0.35, b.size * k / 2), alpha};
}

double StampWalker::step(double p) const {
    return std::max(0.5, dynamics(m_brush, p).radius * 2 * m_brush.spacing);
}

QVector<Stamp> StampWalker::start(const StrokePoint &pt) {
    m_last = pt;
    m_has = true;
    m_next = step(pt.p);
    const Dynamics d = dynamics(m_brush, pt.p);
    return {{pt.x, pt.y, d.radius, d.alpha}};
}

QVector<Stamp> StampWalker::move(const StrokePoint &pt) {
    if (!m_has)
        return start(pt);
    const double dist = std::hypot(pt.x - m_last.x, pt.y - m_last.y);
    if (dist == 0)
        return {};
    QVector<Stamp> out;
    double pos = m_next;
    while (pos <= dist) {
        const double t = pos / dist;
        const double p = m_last.p + (pt.p - m_last.p) * t;
        const Dynamics d = dynamics(m_brush, p);
        out.push_back({m_last.x + (pt.x - m_last.x) * t, m_last.y + (pt.y - m_last.y) * t, d.radius, d.alpha});
        pos += step(p);
    }
    m_next = pos - dist;
    m_last = pt;
    return out;
}

QRect stampMask(QImage &mask, const Stamp &s, double hardness) {
    const int w = mask.width(), h = mask.height();
    const double r = s.radius;
    const int x0 = std::max(0, int(std::floor(s.x - r - 1))), x1 = std::min(w - 1, int(std::ceil(s.x + r + 1)));
    const int y0 = std::max(0, int(std::floor(s.y - r - 1))), y1 = std::min(h - 1, int(std::ceil(s.y + r + 1)));
    if (x0 > x1 || y0 > y1)
        return {};
    const double amax = std::clamp(s.alpha, 0.0, 1.0) * 255.0;
    const bool hard = hardness >= 0.98;
    const double hh = std::clamp(hardness, 0.0, 0.98);
    for (int y = y0; y <= y1; ++y) {
        uchar *row = mask.scanLine(y);
        const double dy = y + 0.5 - s.y;
        for (int x = x0; x <= x1; ++x) {
            const double dx = x + 0.5 - s.x;
            const double d = std::sqrt(dx * dx + dy * dy);
            double cov;
            if (hard) {
                cov = std::clamp(r - d + 0.5, 0.0, 1.0);          // borda dura com meio pixel de antialias
            } else {
                const double t = d / r;
                if (t <= hh) cov = 1;
                else if (t >= 1) cov = 0;
                else { const double u = (t - hh) / (1 - hh); cov = 1 - u * u * (3 - 2 * u); }   // smoothstep
            }
            const uchar v = uchar(std::lround(cov * amax));
            if (v > row[x]) row[x] = v;
        }
    }
    return QRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}
