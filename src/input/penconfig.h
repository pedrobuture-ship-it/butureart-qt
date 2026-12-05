#pragma once

#include <QObject>
#include <QVariantList>
#include <array>

// Ajustes da caneta: o que cada botão lateral faz e a curva de pressão (Bézier cúbica de (0,0) a (1,1)).
class PenConfig : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString middle READ middle WRITE setMiddle NOTIFY changed)       // botão 1 da caneta (Qt: botão do meio)
    Q_PROPERTY(QString right READ right WRITE setRight NOTIFY changed)         // botão 2 (Qt: botão direito)
    Q_PROPERTY(QVariantList curve READ curveList WRITE setCurveList NOTIFY changed)   // [x1, y1, x2, y2]
    Q_PROPERTY(double minPressure READ minPressure WRITE setMinPressure NOTIFY changed)
public:
    explicit PenConfig(QObject *parent = nullptr);

    // ações possíveis: none, pan, erase, rotate, picker, undo
    static QStringList actions();
    QString middle() const { return m_middle; }
    QString right() const { return m_right; }
    void setMiddle(const QString &a);
    void setRight(const QString &a);
    double minPressure() const { return m_min; }
    void setMinPressure(double v);
    QVariantList curveList() const { return {m_c[0], m_c[1], m_c[2], m_c[3]}; }
    void setCurveList(const QVariantList &l);

    // A pressão depois do limiar mínimo e da curva (0..1 -> 0..1; monótona).
    double map(double pressure) const;
    Q_INVOKABLE double preview(double pressure) const { return map(pressure); }
    Q_INVOKABLE void reset();

signals:
    void changed();

private:
    void rebuild();
    void save() const;

    QString m_middle = "pan", m_right = "erase";
    double m_min = 0;
    std::array<double, 4> m_c{0.25, 0.25, 0.75, 0.75};
    std::array<float, 257> m_lut{};
};
