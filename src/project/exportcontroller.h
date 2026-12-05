#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QVariantMap>

#include "project/exporter.h"

class Project;

// Ponte do diálogo "Exportar…" com o exportador: junta os quadros na interface e grava em outra thread.
class ExportController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    explicit ExportController(Project *project, QObject *parent = nullptr);
    bool busy() const { return m_busy; }

    Q_INVOKABLE QString defaultOutDir() const;
    Q_INVOKABLE QStringList formats() const { return exportFormats(); }
    // opts: format, scale, trim, padding, columns, expandHolds, outDir, name, background ("#rrggbb" ou "")
    Q_INVOKABLE void run(const QString &charId, const QString &animId, const QVariantMap &opts);
    Q_INVOKABLE void openFolder(const QString &path) const;

signals:
    void busyChanged();
    void finished(bool ok, const QString &message, const QStringList &files);

private:
    Project *m_project;
    bool m_busy = false;
    QFutureWatcher<ExportResult> m_watcher;
};
