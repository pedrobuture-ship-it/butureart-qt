// butureart — one line on what it does.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#include <cstdio>
#endif

#include "cli.h"
#include "engine/editor.h"
#include "input/filepicker.h"
#include "items/framethumbs.h"
#include "project/exportcontroller.h"
#include "project/project.h"
#include "skin.h"
#include "registertypes.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    // comandos sem janela (export, check…): o QGuiApplication aborta sem display, então decide antes
    QStringList cliArgs;
    for (int i = 1; i < argc; ++i) cliArgs << QString::fromLocal8Bit(argv[i]);
    const bool cli = isCliCommand(cliArgs);
    if (cli) qputenv("QT_QPA_PLATFORM", "offscreen");
#ifdef Q_OS_WIN
    // O .exe é de janela (sem console): para os comandos de terminal, usa o console de quem chamou, se houver.
    if (cli && AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
    }
#endif

    QGuiApplication app(argc, argv);
    app.setApplicationName("butureart");
    app.setApplicationVersion(BUTUREART_VERSION);
    app.setOrganizationName("butureart");
    if (cli) return runCli(cliArgs);

    // Matches the window to butureart.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("butureart");
    app.setWindowIcon(QIcon::fromTheme("butureart", QIcon(":/butureart.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    registerTypes();
    Theme theme;
    Skin skin(&theme);
    Project project;
    Editor editor(&project);

    // `butureart pasta.butureart` abre o projeto direto (e a primeira animação)
    if (app.arguments().size() > 1 && project.openProject(app.arguments().at(1))) {
        const QVariantList tree = project.tree();
        if (!tree.isEmpty()) {
            const QVariantMap ch = tree.first().toMap();
            const QVariantList anims = ch.value("animations").toList();
            if (!anims.isEmpty()) editor.openAnim(ch.value("id").toString(), anims.first().toMap().value("id").toString());
        }
    }

    ExportController exporter(&project);
    FilePicker picker;
    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("editor", &editor);
    engine.rootContext()->setContextProperty("project", &project);
    engine.rootContext()->setContextProperty("exporter", &exporter);
    engine.rootContext()->setContextProperty("picker", &picker);
    engine.rootContext()->setContextProperty("ui", &skin);
    engine.addImageProvider("frame", new FrameThumbs(&editor));
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
