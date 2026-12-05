#pragma once

#include <QColor>
#include <QObject>
#include <QVariantMap>

class Theme;

// A paleta do app antigo (cinzas neutros e um azul só, estilo Xcode), claro ou escuro. Segue o tema do Omarchy
// (claro/escuro) a não ser que o usuário force um dos dois no menu de tema.
class Skin : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap c READ colors NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(int radius READ radius CONSTANT)

public:
    explicit Skin(Theme *theme, QObject *parent = nullptr);
    QVariantMap colors() const;
    bool dark() const;
    QString mode() const { return m_mode; }
    void setMode(const QString &m);
    int radius() const { return 6; }

signals:
    void changed();

private:
    Theme *m_theme;
    QString m_mode = "system";
};
