#include "registertypes.h"

#include <QtQml>

#include "engine/animdoc.h"
#include "engine/editor.h"
#include "input/penmonitor.h"
#include "items/animpreview.h"
#include "items/paintcanvas.h"
#include "project/project.h"

void registerTypes() {
    static bool done = false;
    if (done) return;
    done = true;
    qmlRegisterType<PaintCanvas>("ButureArt", 1, 0, "PaintCanvas");
    qmlRegisterUncreatableType<Editor>("ButureArt", 1, 0, "Editor", "criado em C++");
    qmlRegisterUncreatableType<AnimDoc>("ButureArt", 1, 0, "AnimDoc", "criado em C++");
    qmlRegisterUncreatableType<Project>("ButureArt", 1, 0, "Project", "criado em C++");
    qmlRegisterType<AnimPreview>("ButureArt", 1, 0, "AnimPreview");
    qmlRegisterUncreatableType<PenConfig>("ButureArt", 1, 0, "PenConfig", "criado em C++");
    qmlRegisterUncreatableType<PenMonitor>("ButureArt", 1, 0, "PenMonitor", "criado em C++");
}
