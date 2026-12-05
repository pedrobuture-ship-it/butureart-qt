#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <functional>

// Pilha de desfazer/refazer. Cada comando guarda só o que mudou (retângulos de pixels), com um orçamento de memória.
struct Command {
    QString label;
    std::function<void()> undo, redo;
    qint64 bytes = 0;
};

class History : public QObject {
    Q_OBJECT
public:
    explicit History(QObject *parent = nullptr) : QObject(parent) {}
    void push(Command c);
    bool canUndo() const { return m_index > 0; }
    bool canRedo() const { return m_index < m_stack.size(); }
    QString undoLabel() const { return canUndo() ? m_stack[m_index - 1].label : QString(); }
    QString redoLabel() const { return canRedo() ? m_stack[m_index].label : QString(); }
    void undo();
    void redo();
    void clear();
    int size() const { return m_stack.size(); }
    void setBudget(qint64 bytes) { m_budget = bytes; }

signals:
    void changed();

private:
    QVector<Command> m_stack;
    int m_index = 0;
    qint64 m_budget = 768LL << 20;
    qint64 m_bytes = 0;
};
