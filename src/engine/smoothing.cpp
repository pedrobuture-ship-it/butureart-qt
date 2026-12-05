#include "engine/smoothing.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace {

double len(const QPointF &a) { return std::hypot(a.x(), a.y()); }

struct Cross { QPointF pt; bool bounded; };

// Interseção de retas (infinitas) e se cai dentro dos dois segmentos, como QLineF::intersects.
std::optional<Cross> intersect(const QPointF &p1, const QPointF &p2, const QPointF &p3, const QPointF &p4) {
    const QPointF d1 = p2 - p1, d2 = p4 - p3;
    const double den = d1.x() * d2.y() - d1.y() * d2.x();
    if (std::abs(den) < 1e-12) return std::nullopt;
    const QPointF w = p3 - p1;
    const double t = (w.x() * d2.y() - w.y() * d2.x()) / den;
    const double u = (w.x() * d1.y() - w.y() * d1.x()) / den;
    return Cross{p1 + d1 * t, t >= 0 && t <= 1 && u >= 0 && u <= 1};
}

} // namespace

bool bezierControls(const QPointF &p1, const QPointF &p2, const QPointF &t1, const QPointF &t2, QPointF &c1, QPointF &c2) {
    if (t1.isNull() || t2.isNull()) return false;
    const QPointF dir1 = p1 + t1, dir2 = p2 - t2;
    QPointF target1, target2;
    const auto cross = intersect(dir1, dir2, p1, p2);
    if (cross && cross->bounded) {
        const double half = len(p2 - p1) / 2;
        target1 = p1 + t1 * (half / len(t1));
        target2 = p2 + t2 * (-half / len(t2));
    } else {
        const auto it = intersect(p1, dir1, p2, dir2);
        QPointF pt = it ? it->pt : QPointF();
        if (!it || std::abs(pt.x()) + std::abs(pt.y()) > 1e6) pt = (p1 + p2) * 0.5;
        target1 = target2 = pt;
    }
    double coeff = 0.8;
    double v1 = len(t1), v2 = len(t2);
    if (v1 == 0 || v2 == 0) v1 = v2 = 1e-6;
    const double similarity = std::max(std::min(v1 / v2, v2 / v1), 0.5);
    coeff *= 1 - std::max(0.0, similarity - 0.8);
    if (v1 > v2) {
        c1 = p1 * (1 - coeff) + target1 * coeff;
        coeff *= similarity;
        c2 = p2 * (1 - coeff) + target2 * coeff;
    } else {
        c2 = p2 * (1 - coeff) + target2 * coeff;
        coeff *= similarity;
        c1 = p1 * (1 - coeff) + target1 * coeff;
    }
    return true;
}

void FreehandSmoother::begin(const SPoint &pt) {
    m_prev = m_older = pt;
    m_haveTangent = false;
    m_prevTangent = QPointF();
    m_history.clear();
    m_distHistory.clear();
    m_started = true;
    m_lastAdd = pt.t;
    if (m_o.mode == "stabilizer") {
        const int n = std::max(3, int(std::lround(effectiveDistance())));
        m_deque = QVector<SPoint>(n, pt);
        m_events = {pt};
        m_lastEvent = pt;
        m_lastPoll = pt.t;
    }
}

void FreehandSmoother::add(SPoint info) {
    m_lastAdd = info.t;
    if (m_o.mode == "stabilizer") { m_events.push_back(info); return; }
    if (m_o.mode == "none") { m_sink->line(m_prev, info); m_prev = info; return; }
    if (m_o.mode == "weighted" && m_o.distance > 0) info = weighted(info);
    auto vel = [](const SPoint &a, const SPoint &b) {
        const double dt = std::max(1.0, b.t - a.t);
        return QPointF((b.x - a.x) / dt, (b.y - a.y) / dt);
    };
    if (!m_haveTangent) {
        m_haveTangent = true;
        m_prevTangent = vel(m_prev, info);
    } else {
        const QPointF nt = vel(m_older, info);
        if (!curve(m_older, m_prev, m_prevTangent, nt)) m_sink->line(m_older, m_prev);
        m_prevTangent = nt;
    }
    m_older = m_prev;
    m_prev = info;
}

bool FreehandSmoother::curve(const SPoint &a, const SPoint &b, const QPointF &t1, const QPointF &t2) {
    QPointF c1, c2;
    if (!bezierControls(QPointF(a.x, a.y), QPointF(b.x, b.y), t1, t2, c1, c2)) return false;
    m_sink->bezier(a, c1, c2, b);
    return true;
}

SPoint FreehandSmoother::weighted(SPoint info) {
    const SPoint prevPos = m_history.isEmpty() ? m_prev : m_history.last();
    m_distHistory.push_back(std::hypot(info.x - prevPos.x, info.y - prevPos.y));
    m_history.push_back(info);
    if (m_history.size() > 4096) { m_history.remove(0, 2048); m_distHistory.remove(0, 2048); }
    if (m_history.size() <= 3) return info;
    const double sigma = effectiveDistance() / 3;
    const double gw = 1 / (std::sqrt(2 * M_PI) * sigma);
    const double gw2 = sigma * sigma;
    double distanceSum = 0, scaleSum = 0, x = 0, y = 0, pressure = 0, baseRate = 0;
    const QVector<SPoint> &H = m_history;
    for (int i = H.size() - 1; i >= 0; --i) {
        const SPoint &next = H[i];
        double distance = m_distHistory[i];
        if (i < H.size() - 1) {
            double grad = next.p - H[i + 1].p;
            if (grad > 0) {
                grad *= 40 * m_o.tail * (1 - next.p);
                distance += grad * 3 * sigma;
            }
        }
        double rate = 0;
        if (gw2 != 0) {
            distanceSum += distance;
            rate = gw * std::exp(-distanceSum * distanceSum / (2 * gw2));
        }
        if (H.size() - i == 1) baseRate = rate;
        else if (rate == 0 || baseRate / rate > 100) break;
        scaleSum += rate;
        x += rate * next.x;
        y += rate * next.y;
        if (m_o.smoothPressure) pressure += rate * next.p;
    }
    if (scaleSum == 0) return info;
    SPoint out = info;
    out.x = x / scaleSum;
    out.y = y / scaleSum;
    out.p = m_o.smoothPressure ? pressure / scaleSum : info.p;
    m_history.last() = out;
    return out;
}

void FreehandSmoother::flushPending() {
    if (!m_haveTangent) return;
    m_haveTangent = false;
    const double dt = std::max(1.0, m_prev.t - m_older.t);
    const QPointF nt((m_prev.x - m_older.x) / dt, (m_prev.y - m_older.y) / dt);
    if (!curve(m_older, m_prev, m_prevTangent, nt)) m_sink->line(m_older, m_prev);
    m_older = m_prev;
}

SPoint FreehandSmoother::average(const SPoint &s) const {
    double x = s.x, y = s.y, p = s.p;
    for (int j = 1; j < m_deque.size(); ++j) {
        const int i = j + 1;
        const double k = double(i - 1) / i;
        x = k * x + (1 - k) * m_deque[j].x;
        y = k * y + (1 - k) * m_deque[j].y;
        if (m_o.stabilizeSensors) p = k * p + (1 - k) * m_deque[j].p;
    }
    return {x, y, p, s.t};
}

void FreehandSmoother::poll(double nowMs, int finishing) {
    if (m_o.mode != "stabilizer" || !m_started) return;
    const int elapsed = int(std::floor(nowMs - m_lastPoll)) + finishing;   // 1 amostra por ms
    m_lastPoll = nowMs;
    const double alpha = elapsed > 0 ? double(m_events.size()) / elapsed : 0;
    const double R = m_o.delay ? m_o.delayDistance / m_zoom : 0;
    for (int i = 0; i < elapsed; ++i) {
        const int k = int(std::floor(alpha * i));
        const SPoint sampled = k < m_events.size() ? m_events[k] : m_lastEvent;
        const bool canPaint = !(m_o.delay && std::hypot(sampled.x - m_prev.x, sampled.y - m_prev.y) <= R);
        if (canPaint) {
            const SPoint info = average(sampled);
            m_sink->line(m_prev, info);
            m_prev = info;
            m_deque.remove(0);
            m_deque.push_back(sampled);
        } else if (m_deque.first().x != m_prev.x || m_deque.first().y != m_prev.y) {
            m_deque.fill(m_prev);   // dentro da zona morta a média recomeça do ponto já desenhado
        }
    }
    if (!m_events.isEmpty()) m_lastEvent = m_events.last();
    m_events.clear();
}

void FreehandSmoother::tick(double nowMs) {
    if (!m_started) return;
    if (m_o.mode == "stabilizer") { poll(nowMs); return; }
    // caneta parada: fecha a curva que esperava a próxima amostra (strokeTimeoutTimer do Krita)
    if (m_o.mode != "none" && m_haveTangent && nowMs - m_lastAdd > 100) flushPending();
}

void FreehandSmoother::end() {
    if (!m_started) return;
    if (m_o.mode == "stabilizer") {
        if (m_o.finishCurve) {
            poll(m_lastPoll);
            poll(m_lastPoll, m_deque.size());   // a média alcança a caneta
        }
        return;
    }
    if (m_o.mode != "none") flushPending();
}
