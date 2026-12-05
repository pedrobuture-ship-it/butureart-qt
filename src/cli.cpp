#include "cli.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <cstdio>

#include "engine/animdoc.h"
#include "project/exporter.h"
#include "project/project.h"

namespace {

void out(const QString &s) { std::fputs((s + "\n").toUtf8().constData(), stdout); }
void err(const QString &s) { std::fputs((s + "\n").toUtf8().constData(), stderr); }

const char *kHelp =
    "butureart — estúdio 2D para personagens, animações e mapas\n\n"
    "Uso:\n"
    "  butureart [pasta.butureart]              abre a janela\n"
    "  butureart check <projeto> [--json]       confere o projeto (arquivos, animações, quadros)\n"
    "  butureart export <projeto> [opções]      exporta para jogos, sem abrir janela\n"
    "  butureart skill install                  instala a skill para agentes (Claude Code)\n\n"
    "Opções do export:\n"
    "  --character <id>      personagem (padrão: o primeiro)\n"
    "  --animation <id>      só esta animação (pode repetir; padrão: todas)\n"
    "  --format <f>          sheet | godot | sequence | gif | apng | webp | mp4 | webm   (padrão: sheet)\n"
    "  --out <pasta>         pasta de saída (padrão: <projeto>/exportados)\n"
    "  --name <nome>         nome-base dos arquivos (padrão: o personagem)\n"
    "  --scale <n>           escala (padrão 1)\n"
    "  --no-trim             não corta o espaço vazio\n"
    "  --padding <px>        folga entre quadros da spritesheet (padrão 2)\n"
    "  --columns <n>         quebra a linha da spritesheet a cada n quadros\n"
    "  --expand-holds        repete o quadro em vez de usar a duração\n"
    "  --background <#rgb>   fundo para mp4/webm/gif\n"
    "  --json                resposta em JSON\n";

const char *kSkill =
    "---\n"
    "name: butureart\n"
    "description: Confere e exporta projetos do ButureArt (.butureart): spritesheet + JSON, SpriteFrames do Godot, GIF, MP4. Use quando precisar gerar assets de jogo a partir de um projeto do ButureArt.\n"
    "---\n\n"
    "Um projeto do ButureArt é uma pasta `nome.butureart/` (veja `FORMATO.md` dentro dela). Sem abrir janela:\n\n"
    "- `butureart check <projeto> --json` lista personagens, animações e problemas.\n"
    "- `butureart export <projeto> --format godot --out <pasta do jogo>/assets --json` gera `<nome>.png` + `<nome>.tres`.\n"
    "- Formatos: `sheet` (PNG + JSON no estilo Aseprite, com pivô por quadro), `godot`, `sequence`, `gif`, `apng`, `webp`, `mp4`, `webm`.\n"
    "- Códigos de saída: 0 deu certo, 1 erro (mensagem no stderr; com `--json` também no JSON).\n";

QString opt(const QStringList &a, const QString &name, const QString &def = {}) {
    const int i = a.indexOf(name);
    return i >= 0 && i + 1 < a.size() ? a[i + 1] : def;
}
QStringList optAll(const QStringList &a, const QString &name) {
    QStringList l;
    for (int i = 0; i + 1 < a.size(); ++i) if (a[i] == name) l << a[i + 1];
    return l;
}

int fail(bool json, const QString &msg) {
    if (json) out(QString::fromUtf8(QJsonDocument(QJsonObject{{"ok", false}, {"error", msg}}).toJson(QJsonDocument::Compact)));
    err(msg);
    return 1;
}

int cmdCheck(const QStringList &a) {
    const bool json = a.contains("--json");
    const QString path = a.value(1);
    if (path.isEmpty() || path.startsWith("--")) return fail(json, "Informe a pasta do projeto: butureart check <projeto>");
    Project p;
    if (!p.openProject(path)) return fail(json, "Não foi possível abrir o projeto: " + path);
    QJsonArray chars;
    QStringList errors, warnings;
    for (const QVariant &cv : p.tree()) {
        const QVariantMap c = cv.toMap();
        QJsonArray anims;
        for (const QVariant &av : c.value("animations").toList()) {
            const QVariantMap an = av.toMap();
            AnimDoc *d = p.animation(c.value("id").toString(), an.value("id").toString());
            if (!d) { errors << QString("animação %1/%2 não carregou").arg(c.value("id").toString(), an.value("id").toString()); continue; }
            QJsonArray empty;
            for (int i = 0; i < d->frames.size(); ++i) {
                bool any = false;
                for (const LayerDef &l : d->layers) any |= d->cel(i, l.id) != nullptr;
                if (!any) empty.append(i + 1);
            }
            if (!empty.isEmpty()) warnings << QString("%1/%2: %3 quadro(s) sem desenho").arg(c.value("id").toString(), an.value("id").toString()).arg(empty.size());
            anims.append(QJsonObject{{"id", an.value("id").toString()}, {"name", d->name}, {"frames", int(d->frames.size())}, {"fps", d->fps},
                                     {"loop", d->loop}, {"emptyFrames", empty}});
        }
        chars.append(QJsonObject{{"id", c.value("id").toString()}, {"name", c.value("name").toString()}, {"animations", anims}});
    }
    const QJsonObject res{{"ok", errors.isEmpty()}, {"project", p.name()}, {"characters", chars},
                          {"errors", QJsonArray::fromStringList(errors)}, {"warnings", QJsonArray::fromStringList(warnings)}};
    if (json) out(QString::fromUtf8(QJsonDocument(res).toJson(QJsonDocument::Indented)));
    else {
        out(QString("Projeto “%1”: %2 personagem(ns)").arg(p.name()).arg(chars.size()));
        for (const QString &w : warnings) out("  aviso: " + w);
        for (const QString &e : errors) err("  erro: " + e);
        if (errors.isEmpty()) out("ok");
    }
    return errors.isEmpty() ? 0 : 1;
}

int cmdExport(const QStringList &a) {
    const bool json = a.contains("--json");
    const QString path = a.value(1);
    if (path.isEmpty() || path.startsWith("--")) return fail(json, "Informe a pasta do projeto: butureart export <projeto> [opções]");
    Project p;
    if (!p.openProject(path)) return fail(json, "Não foi possível abrir o projeto: " + path);
    const QVariantList tree = p.tree();
    if (tree.isEmpty()) return fail(json, "O projeto não tem personagens.");
    const QString charId = opt(a, "--character", tree.first().toMap().value("id").toString());
    if (!p.character(charId)) return fail(json, "Personagem não encontrado: " + charId);
    ExportOptions o;
    o.format = opt(a, "--format", "sheet");
    o.outDir = opt(a, "--out", p.path() + "/exportados");
    o.baseName = opt(a, "--name");
    bool ok = true;
    o.scale = opt(a, "--scale", "1").toDouble(&ok);
    if (!ok || o.scale <= 0) return fail(json, "--scale inválido");
    o.trim = !a.contains("--no-trim");
    o.padding = opt(a, "--padding", "2").toInt();
    o.columns = opt(a, "--columns", "0").toInt();
    o.expandHolds = a.contains("--expand-holds");
    if (a.contains("--background")) o.background = QColor(opt(a, "--background"));
    if (!exportFormats().contains(o.format)) return fail(json, "Formato desconhecido: " + o.format + " (use " + exportFormats().join(", ") + ")");
    const ExportInput in = collectExport(p, charId, optAll(a, "--animation"));
    const ExportResult r = runExport(in, o);
    if (!r.ok) return fail(json, r.error);
    if (json) out(QString::fromUtf8(QJsonDocument(QJsonObject{{"ok", true}, {"files", QJsonArray::fromStringList(r.files)}}).toJson(QJsonDocument::Indented)));
    else for (const QString &f : r.files) out(f);
    return 0;
}

int cmdSkill(const QStringList &a) {
    if (a.value(1) != "install") { err("Uso: butureart skill install"); return 1; }
    const QString dir = QDir::homePath() + "/.claude/skills/butureart";
    QDir().mkpath(dir);
    QFile f(dir + "/SKILL.md");
    if (!f.open(QIODevice::WriteOnly)) { err("Não foi possível gravar " + f.fileName()); return 1; }
    f.write(kSkill);
    out("Skill instalada em " + f.fileName());
    return 0;
}

} // namespace

bool isCliCommand(const QStringList &args) {
    if (args.isEmpty()) return false;
    static const QStringList cmds{"export", "check", "skill", "--help", "-h", "--version", "-v"};
    return cmds.contains(args.first());
}

int runCli(const QStringList &a) {
    if (a.first() == "--help" || a.first() == "-h") { out(QString::fromUtf8(kHelp)); return 0; }
    if (a.first() == "--version" || a.first() == "-v") { out("butureart " + QCoreApplication::applicationVersion()); return 0; }
    if (a.first() == "check") return cmdCheck(a);
    if (a.first() == "export") return cmdExport(a);
    return cmdSkill(a);
}
