#include "input/filepicker.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusMetaType>
#include <QRandomGenerator>
#include <QUrl>

using Filter = QPair<QString, QList<QPair<uint, QString>>>;
Q_DECLARE_METATYPE(Filter)
Q_DECLARE_METATYPE(QList<Filter>)

FilePicker::FilePicker(QObject *parent) : QObject(parent) {
    qDBusRegisterMetaType<QPair<uint, QString>>();
    qDBusRegisterMetaType<QList<QPair<uint, QString>>>();
    qDBusRegisterMetaType<Filter>();
    qDBusRegisterMetaType<QList<Filter>>();
}

void FilePicker::pick(const QString &title, const QVariantMap &filters, bool multiple, bool folder) {
    if (m_busy) return;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) { emit failed(tr("Sem barramento de sessão (D-Bus): não dá para abrir o seletor de arquivos.")); return; }
    // o portal responde num objeto de pedido cujo caminho dá para calcular antes da chamada: assim nenhum sinal se perde
    const QString token = QString("butureart%1").arg(QRandomGenerator::global()->generate());
    QString sender = bus.baseService();
    sender.remove(0, 1).replace('.', '_');
    m_handle = QString("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);
    bus.connect("org.freedesktop.portal.Desktop", m_handle, "org.freedesktop.portal.Request", "Response", this, SLOT(onResponse(uint, QVariantMap)));

    QVariantMap opts{{"handle_token", token}, {"multiple", multiple}, {"directory", folder}};
    if (!filters.isEmpty()) {
        QList<Filter> fl;
        for (auto it = filters.cbegin(); it != filters.cend(); ++it) {
            QList<QPair<uint, QString>> globs;
            for (const QString &g : it.value().toString().split(' ', Qt::SkipEmptyParts)) globs.append({0u, g});
            fl.append({it.key(), globs});
        }
        opts["filters"] = QVariant::fromValue(fl);
    }
    QDBusMessage msg = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                                      "org.freedesktop.portal.FileChooser", "OpenFile");
    msg << QString() << title << opts;
    m_busy = true;
    emit busyChanged();
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(msg, 5000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        QDBusPendingReply<QDBusObjectPath> r = *w;
        w->deleteLater();
        if (r.isError()) {
            QDBusConnection::sessionBus().disconnect("org.freedesktop.portal.Desktop", m_handle, "org.freedesktop.portal.Request", "Response", this, SLOT(onResponse(uint, QVariantMap)));
            m_busy = false;
            emit busyChanged();
            emit failed(tr("O portal de arquivos não respondeu: %1").arg(r.error().message()));
        }
    });
}

void FilePicker::cancel() {
    if (!m_busy) return;
    QDBusConnection::sessionBus().call(QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", m_handle, "org.freedesktop.portal.Request", "Close"));
    finish({});
}

void FilePicker::onResponse(uint response, const QVariantMap &results) {
    QStringList paths;
    if (response == 0)
        for (const QString &u : results.value("uris").toStringList()) paths << QUrl(u).toLocalFile();
    finish(paths);
}

void FilePicker::finish(const QStringList &paths) {
    QDBusConnection::sessionBus().disconnect("org.freedesktop.portal.Desktop", m_handle, "org.freedesktop.portal.Request", "Response", this, SLOT(onResponse(uint, QVariantMap)));
    m_busy = false;
    emit busyChanged();
    emit picked(paths);
}
