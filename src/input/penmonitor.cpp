#include "penmonitor.h"

#include <cmath>

QVariantList PenMonitor::trail() const {
    QVariantList l;
    for (double v : m_trail) l << v;
    return l;
}

void PenMonitor::tipChanged(bool down) {
    if (down == m_tip) return;
    m_tip = down;
    if (down) m_levels.clear();   // contamos os níveis por traço
    emit changed();
}

void PenMonitor::proximity(bool in) {
    m_inRange = in;
    if (!in) { m_tip = false; m_buttons = 0; }
    emit changed();
}

void PenMonitor::sample(double pressure, int buttons, bool tip, bool eraser, const QString &device) {
    if (!m_clock.isValid()) m_clock.start();
    const qint64 now = m_clock.nsecsElapsed() / 1000;   // µs
    m_times.push_back(now);
    while (m_times.size() > 2 && now - m_times.front() > 500000) m_times.pop_front();   // janela de 0,5 s
    if (m_times.size() > 2) m_rate = (m_times.size() - 1) * 1e6 / double(m_times.back() - m_times.front());
    m_pressure = pressure;
    m_buttons = buttons;
    m_eraserEnd = eraser;
    m_device = device;
    m_inRange = true;
    ++m_count;
    if (tip) m_levels.insert(int(std::lround(pressure * 8192)));
    m_trail.push_back(pressure);
    if (m_trail.size() > 120) m_trail.pop_front();
    if (tip != m_tip) { m_tip = tip; if (tip) { m_levels.clear(); m_levels.insert(int(std::lround(pressure * 8192))); } }
    emit changed();
}
