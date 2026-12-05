#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QSet>
#include <QVariantList>
#include <deque>

// Diagnóstico ao vivo da caneta (o "quadro de teste" dos Ajustes da mesa): pressão, taxa de amostras,
// níveis de pressão distintos no último traço, botões e nome do dispositivo.
class PenMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(double pressure READ pressure NOTIFY changed)
    Q_PROPERTY(double rate READ rate NOTIFY changed)
    Q_PROPERTY(int levels READ levels NOTIFY changed)
    Q_PROPERTY(int buttons READ buttons NOTIFY changed)
    Q_PROPERTY(bool tipDown READ tipDown NOTIFY changed)
    Q_PROPERTY(bool inRange READ inRange NOTIFY changed)
    Q_PROPERTY(bool eraserEnd READ eraserEnd NOTIFY changed)
    Q_PROPERTY(QString device READ device NOTIFY changed)
    Q_PROPERTY(qint64 samples READ samples NOTIFY changed)
    Q_PROPERTY(QVariantList trail READ trail NOTIFY changed)

public:
    explicit PenMonitor(QObject *parent = nullptr) : QObject(parent) {}
    double pressure() const { return m_pressure; }
    double rate() const { return m_rate; }
    int levels() const { return m_levels.size(); }
    int buttons() const { return m_buttons; }
    bool tipDown() const { return m_tip; }
    bool inRange() const { return m_inRange; }
    bool eraserEnd() const { return m_eraserEnd; }
    QString device() const { return m_device; }
    qint64 samples() const { return m_count; }
    QVariantList trail() const;

    void sample(double pressure, int buttons, bool tip, bool eraser, const QString &device);
    void proximity(bool in);
    void tipChanged(bool down);

signals:
    void changed();

private:
    double m_pressure = 0, m_rate = 0;
    int m_buttons = 0;
    bool m_tip = false, m_inRange = false, m_eraserEnd = false;
    QString m_device;
    qint64 m_count = 0;
    QSet<int> m_levels;
    std::deque<double> m_trail;
    QElapsedTimer m_clock;
    std::deque<qint64> m_times;
};
