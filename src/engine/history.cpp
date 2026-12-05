#include "history.h"

void History::push(Command c) {
    while (m_stack.size() > m_index) {
        m_bytes -= m_stack.back().bytes;
        m_stack.pop_back();
    }
    m_bytes += c.bytes;
    m_stack.push_back(std::move(c));
    m_index = m_stack.size();
    while (m_stack.size() > 1 && m_bytes > m_budget) {
        m_bytes -= m_stack.front().bytes;
        m_stack.pop_front();
        --m_index;
    }
    emit changed();
}

void History::undo() {
    if (!canUndo()) return;
    m_stack[--m_index].undo();
    emit changed();
}

void History::redo() {
    if (!canRedo()) return;
    m_stack[m_index++].redo();
    emit changed();
}

void History::clear() {
    m_stack.clear();
    m_index = 0;
    m_bytes = 0;
    emit changed();
}
