#include "input/penconfig.h"

#include <QSettings>
#include <algorithm>
#include <cmath>

QStringList PenConfig::actions() { return {"none", "pan", "erase", "rotate", "picker", "undo"}; }

PenConfig::PenConfig(QObject *parent) : QObject(parent) {
    QSettings s;
    m_middle = s.value("pen/middle", "pan").toString();
    m_right = s.value("pen/right", "erase").toString();
    m_min = std::clamp(s.value("pen/min", 0.0).toDouble(), 0.0, 0.4);
    const QStringList c = s.value("pen/curve", QStringList{"0.25", "0.25", "0.75", "0.75"}).toStringList();
    if (c.size() == 4)
        for (int i = 0; i < 4; ++i) m_c[i] = std::clamp(c[i].toDouble(), 0.0, 1.0);
    if (!actions().contains(m_middle)) m_middle = "pan";
    if (!actions().contains(m_right)) m_right = "erase";
    rebuild();
}

void PenConfig::save() const {
    QSettings s;
    s.setValue("pen/middle", m_middle);
    s.setValue("pen/right", m_right);
    s.setValue("pen/min", m_min);
    s.setValue("pen/curve", QStringList{QString::number(m_c[0]), QString::number(m_c[1]), QString::number(m_c[2]), QString::number(m_c[3])});
}

void PenConfig::setMiddle(const QString &a) {
    if (a == m_middle || !actions().contains(a)) return;
    m_middle = a;
    save();
    emit changed();
}

void PenConfig::setRight(const QString &a) {
    if (a == m_right || !actions().contains(a)) return;
    m_right = a;
    save();
    emit changed();
}

void PenConfig::setMinPressure(double v) {
    v = std::clamp(v, 0.0, 0.4);
    if (qFuzzyCompare(v + 1, m_min + 1)) return;
    m_min = v;
    rebuild();
    save();
    emit changed();
}

void PenConfig::setCurveList(const QVariantList &l) {
    if (l.size() != 4) return;
    for (int i = 0; i < 4; ++i) m_c[i] = std::clamp(l[i].toDouble(), 0.0, 1.0);
    rebuild();
    save();
    emit changed();
}

void PenConfig::reset() {
    m_c = {0.25, 0.25, 0.75, 0.75};
    m_min = 0;
    rebuild();
    save();
    emit changed();
}

// Tabela de 257 entradas: x(t) cresce com t (x1, x2 em [0,1]), então y(x) sai por interpolação.
void PenConfig::rebuild() {
    const int N = 1024;
    std::array<double, N + 1> xs{}, ys{};
    for (int i = 0; i <= N; ++i) {
        const double t = double(i) / N, u = 1 - t;
        xs[i] = 3 * u * u * t * m_c[0] + 3 * u * t * t * m_c[2] + t * t * t;
        ys[i] = 3 * u * u * t * m_c[1] + 3 * u * t * t * m_c[3] + t * t * t;
    }
    int j = 0;
    for (int k = 0; k <= 256; ++k) {
        const double x = double(k) / 256;
        while (j < N - 1 && xs[j + 1] < x) ++j;
        const double span = xs[j + 1] - xs[j];
        const double f = span > 1e-9 ? std::clamp((x - xs[j]) / span, 0.0, 1.0) : 0;
        m_lut[k] = float(std::clamp(ys[j] + (ys[j + 1] - ys[j]) * f, 0.0, 1.0));
    }
    // monótona: uma curva com y que recua nunca pode fazer a linha afinar ao apertar mais
    for (int k = 1; k <= 256; ++k) m_lut[k] = std::max(m_lut[k], m_lut[k - 1]);
}

double PenConfig::map(double p) const {
    p = std::clamp(p, 0.0, 1.0);
    if (p <= 0) return 0;
    if (m_min > 0) p = std::clamp((p - m_min) / (1 - m_min), 0.0, 1.0);
    const double x = p * 256;
    const int i = std::min(255, int(x));
    return m_lut[i] + (m_lut[i + 1] - m_lut[i]) * (x - i);
}
