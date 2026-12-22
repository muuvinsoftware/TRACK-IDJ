#pragma once

#include <QString>

namespace mixxx {

/// Le o arquivo da faixa inteiro uma vez, em segundo plano e com prioridade
/// baixa de disco, para o Windows guarda-lo na memoria. Durante o set as
/// leituras da faixa vem da memoria: um disco lento, um HD que dormiu ou o
/// antivirus nao atrasam o som. Nao mexe no audio e nao trava a interface.
void warmUpFileInBackground(const QString& location);

} // namespace mixxx
