#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantMap>

// Seletor de arquivos nativo. No Linux é o do xdg-desktop-portal (org.freedesktop.portal.FileChooser), nunca QFileDialog:
// o diálogo é o do desktop do usuário, e sem o portal o app avisa em vez de fazer outra coisa em silêncio.
// No Windows e no macOS não há portal: o pedido vai para o QML (NativeDialogs.qml), que abre o FileDialog/FolderDialog
// nativo do sistema e devolve o resultado por deliver().
class FilePicker : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool useQmlDialogs READ useQmlDialogs CONSTANT)
public:
    explicit FilePicker(QObject *parent = nullptr);
    bool busy() const { return m_busy; }
#ifdef Q_OS_LINUX
    static constexpr bool kPortal = true;
#else
    static constexpr bool kPortal = false;
#endif
    bool useQmlDialogs() const { return !kPortal; }

    // `filters`: pares nome → padrões, ex. {"Imagens": "*.png *.jpg"}. `folder` escolhe pastas.
    Q_INVOKABLE void pick(const QString &title, const QVariantMap &filters = {}, bool multiple = false, bool folder = false);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void deliver(const QStringList &pathsOrUrls);   // resposta do diálogo do QML (vazio = cancelou)

signals:
    void picked(const QStringList &paths);   // caminhos locais (vazio = cancelou)
    void failed(const QString &reason);
    void busyChanged();
    void dialogRequested(const QString &title, const QVariantMap &filters, bool multiple, bool folder);   // para o QML

private slots:
#ifdef Q_OS_LINUX
    void onResponse(uint response, const QVariantMap &results);
#endif

private:
    void finish(const QStringList &paths);
    bool m_busy = false;
    QString m_handle;
};
