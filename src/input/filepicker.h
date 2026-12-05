#pragma once

#include <QDBusObjectPath>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

// Seletor de arquivos nativo pelo xdg-desktop-portal (org.freedesktop.portal.FileChooser), nunca QFileDialog:
// o diálogo é o do desktop do usuário. Sem o portal, avisa em vez de fazer outra coisa em silêncio.
class FilePicker : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    explicit FilePicker(QObject *parent = nullptr);
    bool busy() const { return m_busy; }

    // `filters`: pares nome → padrões, ex. {"Imagens": "*.png *.jpg"}. `folder` escolhe pastas.
    Q_INVOKABLE void pick(const QString &title, const QVariantMap &filters = {}, bool multiple = false, bool folder = false);
    Q_INVOKABLE void cancel();

signals:
    void picked(const QStringList &paths);   // caminhos locais (vazio = cancelou)
    void failed(const QString &reason);
    void busyChanged();

private slots:
    void onResponse(uint response, const QVariantMap &results);

private:
    void finish(const QStringList &paths);
    bool m_busy = false;
    QString m_handle;
};
