#pragma once

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QSize>
#include <QStringList>
#include <QVector>

#include "project/types.h"

class Project;

// Exportação para jogos: spritesheet + JSON (formato do Aseprite, com pivôs), SpriteFrames do Godot,
// sequência de PNG e GIF/APNG/WebP/MP4/WebM (via ffmpeg). Sempre usa as camadas marcadas para "exportação".

struct ExportOptions {
    QString format = "sheet";   // sheet | godot | sequence | gif | apng | webp | mp4 | webm
    QString outDir;
    QString baseName;           // vazio = nome do personagem
    double scale = 1;
    bool trim = true;           // corta o espaço vazio (o mesmo corte para todos os quadros, para o pivô não pular)
    int padding = 2;
    int columns = 0;            // 0 = uma linha por animação
    bool expandHolds = false;   // repete o quadro em vez de usar a duração
    QColor background;          // vídeo/GIF sem transparência; inválida = transparente (ou preto em mp4)
    QString godotRes;           // caminho "res://..." da pasta de saída; vazio = deduz do project.godot mais próximo
};

struct ExportAnim {
    QString id, name;
    int fps = 12;
    QString loop = "loop";
    QVector<QImage> frames;
    QVector<int> holds;
    QVector<QPointF> pivots;
    QVector<QVector<BoxDef>> boxes;   // por quadro, em coordenadas do desenho
};

struct ExportInput {
    QString charId, charName;
    QSize canvas;
    QVector<ExportAnim> anims;
};

struct ExportResult {
    bool ok = false;
    QStringList files;
    QString error;
};

// Junta os quadros finais das animações (na thread da interface: carrega documentos e compõe).
// animIds vazio = todas as animações do personagem.
ExportInput collectExport(Project &project, const QString &charId, const QStringList &animIds);
// Faz o trabalho pesado (pode rodar em outra thread).
ExportResult runExport(const ExportInput &in, const ExportOptions &opts);
QStringList exportFormats();
