#include "project/exportcontroller.h"

#include <QDesktopServices>
#include <QEventLoopLocker>
#include <QUrl>
#include <QtConcurrent>

#include "project/project.h"

ExportController::ExportController(Project *project, QObject *parent) : QObject(parent), m_project(project) {
    connect(&m_watcher, &QFutureWatcher<ExportResult>::finished, this, [this] {
        const ExportResult r = m_watcher.result();
        m_busy = false;
        emit busyChanged();
        if (r.ok) emit finished(true, tr("%1 arquivo(s) gravado(s).").arg(r.files.size()), r.files);
        else emit finished(false, r.error, {});
    });
}

QString ExportController::defaultOutDir() const { return m_project && m_project->isOpen() ? m_project->path() + "/exportados" : QString(); }

void ExportController::run(const QString &charId, const QString &animId, const QVariantMap &v) {
    if (m_busy || !m_project || !m_project->isOpen()) return;
    ExportOptions o;
    o.format = v.value("format", "sheet").toString();
    o.outDir = v.value("outDir").toString().trimmed();
    if (o.outDir.isEmpty()) o.outDir = defaultOutDir();
    o.baseName = v.value("name").toString().trimmed();
    o.scale = v.value("scale", 1).toDouble();
    o.trim = v.value("trim", true).toBool();
    o.padding = v.value("padding", 2).toInt();
    o.columns = v.value("columns", 0).toInt();
    o.expandHolds = v.value("expandHolds", false).toBool();
    if (const QString bg = v.value("background").toString(); !bg.isEmpty()) o.background = QColor(bg);
    m_project->saveNow();   // o que sai é o que está no disco
    const ExportInput in = collectExport(*m_project, charId, animId.isEmpty() ? QStringList() : QStringList{animId});
    m_busy = true;
    emit busyChanged();
    // o app continua vivo até o ffmpeg terminar, mesmo que a janela feche
    m_watcher.setFuture(QtConcurrent::run([in, o] {
        QEventLoopLocker keepAlive;
        return runExport(in, o);
    }));
}

void ExportController::openFolder(const QString &path) const { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }
