#pragma once

#include <QPointF>
#include <QString>
#include <QVector>

// Suavização do traço à mão livre: reimplementação dos modos do Krita (KisToolFreehandHelper, GPL), com os mesmos padrões.
//  none: retas · basic: Bézier cúbica entre amostras (tangentes pela velocidade) · weighted: média gaussiana pela distância
//  · stabilizer: média no tempo (1 amostra/ms) com zona morta. Distâncias em px da tela, convertidas pelo zoom.

struct SmoothingOptions {
    QString mode = "basic";   // none | basic | weighted | stabilizer
    double distance = 50;     // weighted: alcance (px da tela); stabilizer: nº de amostras
    double tail = 0.15;       // weighted: poupa a ponta quando a pressão cai
    bool smoothPressure = false;
    bool delay = true;        // stabilizer: zona morta
    double delayDistance = 50;
    bool finishCurve = true;
    bool stabilizeSensors = true;
};

struct SPoint {
    double x = 0, y = 0, p = 0, t = 0;   // t em ms
};

class SmoothSink {
public:
    virtual ~SmoothSink() = default;
    virtual void line(const SPoint &a, const SPoint &b) = 0;
    virtual void bezier(const SPoint &a, const QPointF &c1, const QPointF &c2, const SPoint &b) = 0;
};

class FreehandSmoother {
public:
    FreehandSmoother(const SmoothingOptions &o, double zoom, SmoothSink *sink) : m_o(o), m_zoom(std::max(0.01, zoom)), m_sink(sink) {}

    void begin(const SPoint &pt);
    void add(SPoint info);
    void end();
    // relógio do estabilizador e fim por inatividade (chamado a cada ~15 ms com o tempo atual em ms)
    void tick(double nowMs);
    SPoint head() const { return m_prev; }

private:
    double effectiveDistance() const { return m_o.mode == "stabilizer" ? m_o.distance : m_o.distance / m_zoom; }
    bool curve(const SPoint &a, const SPoint &b, const QPointF &t1, const QPointF &t2);
    SPoint weighted(SPoint info);
    void flushPending();
    void poll(double nowMs, int finishing = 0);
    SPoint average(const SPoint &s) const;

    SmoothingOptions m_o;
    double m_zoom;
    SmoothSink *m_sink;
    SPoint m_prev, m_older;
    bool m_haveTangent = false;
    QPointF m_prevTangent;
    QVector<SPoint> m_history;
    QVector<double> m_distHistory;
    QVector<SPoint> m_deque, m_events;
    SPoint m_lastEvent;
    double m_lastPoll = 0, m_lastAdd = 0;
    bool m_started = false;
};

// Pontos de controle da Bézier entre p1 e p2 a partir das tangentes (paintBezierSegment do Krita); false = sem curva.
bool bezierControls(const QPointF &p1, const QPointF &p2, const QPointF &t1, const QPointF &t2, QPointF &c1, QPointF &c2);
