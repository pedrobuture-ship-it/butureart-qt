#pragma once

#include <QStringList>

// Comandos sem janela: `butureart export …`, `butureart check …`, `butureart skill install`.
// Devolve true se `args` (sem o nome do programa) era um comando e já o executou; `exitCode` é o código de saída.
bool isCliCommand(const QStringList &args);
int runCli(const QStringList &args);
