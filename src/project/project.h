#pragma once

#include <QDir>
#include <QJsonObject>
#include <QMap>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include "engine/animdoc.h"

// Um projeto = pasta `nome.butureart/` com JSON e PNG (FORMATO.md). Abre e grava no mesmo formato do app antigo.
struct Character {
    QString id, name;
    int w = 1024, h = 1024;
    QPointF pivot{512, 922};
    QVector<LayerDef> layers;
    QVector<GroupDef> groups;
    QVector<ViewDef> views;
    QStringList animations;
    QJsonValue rig;                     // preservado como está até o rig ser portado
    QMap<QString, AnimDoc *> docs;      // animações abertas (carregadas sob demanda)
    QMap<QString, QString> animNames;   // id -> nome exibido (vem do animacao.json)
};

class Project : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isOpen READ isOpen NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString path READ path NOTIFY changed)
    Q_PROPERTY(QString saveStatus READ saveStatus NOTIFY saveChanged)
    Q_PROPERTY(QString saveError READ saveError NOTIFY saveChanged)
    Q_PROPERTY(QVariantList tree READ tree NOTIFY changed)
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)
    Q_PROPERTY(QString projectsDir READ projectsDir CONSTANT)
    Q_PROPERTY(QVariantList references READ references NOTIFY referencesChanged)
    Q_PROPERTY(QString selectedRef READ selectedRef WRITE setSelectedRef NOTIFY referencesChanged)

public:
    explicit Project(QObject *parent = nullptr);
    ~Project() override;

    bool isOpen() const { return !m_path.isEmpty(); }
    QString name() const { return m_json.value("name").toString(); }
    QString path() const { return m_path; }
    QString saveStatus() const { return m_status; }
    QString saveError() const { return m_error; }
    // Árvore para o navegador: personagens › animações, mapas, tilesets.
    QVariantList tree() const;
    QVariantList recent() const;
    // Referências: imagens de guia (não entram nos quadros) em referencias/, descritas em project.json.
    QVariantList references() const;
    QString selectedRef() const { return m_selRef; }
    void setSelectedRef(const QString &id) { if (id != m_selRef) { m_selRef = id; emit referencesChanged(); } }
    Q_INVOKABLE QString importReference(const QString &path, int fitW, int fitH);
    QString importReferenceImage(QImage img, const QString &name, int fitW, int fitH);
    Q_INVOKABLE QString pasteReference(int fitW, int fitH);   // imagem da área de transferência (print, foto copiada)
    Q_INVOKABLE QVariantMap refHit(double x, double y, double tol) const;   // {id, kind}: kind 1 mover, 2..5 cantos (escalar)
    Q_INVOKABLE void setReferenceGeometry(const QString &id, double x, double y, double scale);
    Q_INVOKABLE void scaleReferenceFromCorner(const QString &id, int corner, double x0, double y0, double ox, double oy, double oscale, double x, double y);
    Q_INVOKABLE void updateReference(const QString &id, const QString &key, const QVariant &value);
    Q_INVOKABLE void deleteReference(const QString &id);
    QImage referenceImage(const QString &id);   // carregada sob demanda do disco
    QString projectsDir() const;

    Q_INVOKABLE bool openProject(const QString &path);
    Q_INVOKABLE bool createProject(const QString &name, int canvasW = 1024, int canvasH = 1024);
    Q_INVOKABLE void closeProject();
    Q_INVOKABLE void saveNow();
    Q_INVOKABLE QVariantList listProjects() const;
    Q_INVOKABLE QString addCharacter(const QString &name);
    Q_INVOKABLE QString addAnimation(const QString &charId, const QString &name);
    Q_INVOKABLE void renameAnimation(const QString &charId, const QString &animId, const QString &name);
    Q_INVOKABLE void renameCharacter(const QString &charId, const QString &name);
    // Tamanho da tela de um personagem (todas as animações dele). Faz uma cópia de segurança antes e não dá para desfazer.
    Q_INVOKABLE bool resizeCanvas(const QString &charId, int w, int h, const QString &mode, double anchorX, double anchorY);
    Q_INVOKABLE QSize canvasSize(const QString &charId) const;
    Q_INVOKABLE void deleteAnimation(const QString &charId, const QString &animId);
    Q_INVOKABLE QString charName(const QString &charId) const;
    Q_INVOKABLE QString animName(const QString &charId, const QString &animId) const;
    Q_INVOKABLE int fps() const { return m_json.value("fps").toInt(12); }

    AnimDoc *animation(const QString &charId, const QString &animId);
    Character *character(const QString &id) { return m_chars.contains(id) ? &m_chars[id] : nullptr; }
    QString docChar(const AnimDoc *d) const;
    QString docAnim(const AnimDoc *d) const;
    // Camadas são do personagem: uma mudança numa animação vale para todas as abertas.
    void syncLayers(AnimDoc *from);

    static QString slugify(const QString &s);
    static QString uniqueSlug(const QString &name, const QStringList &taken);
    static QString frameName(int index) { return QString("%1").arg(index + 1, 4, 10, QChar('0')); }

    void touch(AnimDoc *doc);   // marca para salvar (agenda o salvamento automático)

signals:
    void changed();
    void saveChanged();
    void recentChanged();
    void referencesChanged();
    void toast(const QString &text);
    void aboutToSave();   // para o editor aplicar o que ainda está flutuando
    void closing();   // antes de descartar os documentos

private:
    void load();
    AnimDoc *loadAnim(Character &c, const QString &animId);
    void writeProjectJson();
    void writeCharacter(const Character &c);
    void doSave();
    void backup();
    void pushRecent();
    void setStatus(const QString &s, const QString &err = {});
    QString animDir(const QString &charId, const QString &animId) const;

    QString m_path;
    QJsonObject m_json;
    QMap<QString, Character> m_chars;
    QStringList m_charOrder;
    QSet<AnimDoc *> m_dirtyDocs, m_structDocs;
    QSet<QString> m_dirtyChars;
    bool m_dirtyProject = false;
    QTimer m_timer;
    QString m_status = "idle", m_error;
    qint64 m_lastBackup = 0;
    QHash<QString, QImage> m_refImages;
    QString m_selRef;
    bool m_savingNow = false;
};
