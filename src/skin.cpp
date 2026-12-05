#include "skin.h"

#include <QSettings>

#include "theme.h"

Skin::Skin(Theme *theme, QObject *parent) : QObject(parent), m_theme(theme) {
    m_mode = QSettings().value("themeMode", "system").toString();
    connect(theme, &Theme::changed, this, &Skin::changed);
}

bool Skin::dark() const { return m_mode == "dark" || (m_mode == "system" && !m_theme->light()); }

void Skin::setMode(const QString &m) {
    if (m == m_mode) return;
    m_mode = m;
    QSettings().setValue("themeMode", m);
    emit changed();
}

QVariantMap Skin::colors() const {
    auto a = [](double r, double g, double b, double al) { return QColor::fromRgbF(r, g, b, al); };
    QVariantMap m;
    m["accent"] = QColor("#d9b84c");      // amarelo fosco (mostarda suave)
    m["onAccent"] = QColor("#2b2410");    // texto e ícones sobre o amarelo
    m["danger"] = QColor("#ff453a");
    m["ok"] = QColor("#30d158");
    m["warn"] = QColor("#ff9f0a");
    if (dark()) {
        m["accentSoft"] = a(217 / 255.0, 184 / 255.0, 76 / 255.0, 0.26);
        m["bgWindow"] = QColor("#1c1c1e"); m["bgToolbar"] = QColor("#2c2c2e"); m["bgNav"] = QColor("#232325");
        m["bgEditor"] = QColor("#1a1a1c"); m["bgPanel"] = QColor("#262628"); m["bgInput"] = QColor("#1c1c1e");
        m["bgHover"] = a(1, 1, 1, 0.08); m["bgActive"] = a(1, 1, 1, 0.14);
        m["border"] = a(1, 1, 1, 0.12); m["borderStrong"] = a(1, 1, 1, 0.24);
        m["text"] = QColor("#f2f2f7"); m["textDim"] = QColor("#a1a1a6"); m["textFaint"] = QColor("#6e6e73");
        m["canvasBg"] = QColor("#141416");
        m["checkA"] = QColor("#3a3a3c"); m["checkB"] = QColor("#2c2c2e");
    } else {
        m["accentSoft"] = a(217 / 255.0, 184 / 255.0, 76 / 255.0, 0.22);
        m["bgWindow"] = QColor("#ececee"); m["bgToolbar"] = QColor("#f6f6f8"); m["bgNav"] = QColor("#f1f1f3");
        m["bgEditor"] = QColor("#e4e4e8"); m["bgPanel"] = QColor("#f6f6f8"); m["bgInput"] = QColor("#ffffff");
        m["bgHover"] = a(0, 0, 0, 0.06); m["bgActive"] = a(0, 0, 0, 0.1);
        m["border"] = a(0, 0, 0, 0.14); m["borderStrong"] = a(0, 0, 0, 0.26);
        m["text"] = QColor("#1d1d1f"); m["textDim"] = QColor("#6e6e73"); m["textFaint"] = QColor("#98989d");
        m["canvasBg"] = QColor("#d8d8dc");
        m["checkA"] = QColor("#ffffff"); m["checkB"] = QColor("#ececef");
    }
    return m;
}
