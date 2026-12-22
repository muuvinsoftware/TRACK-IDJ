#include "util/filewarmup.h"

#include <QFile>
#include <QFileInfo>
#include <QRunnable>
#include <QThreadPool>
#include <QtDebug>
#include <vector>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mixxx {

namespace {

// Faixas maiores (gravacoes longas) ficam de fora para nao ocupar memoria
constexpr qint64 kMaxWarmUpBytes = 400LL * 1024 * 1024;
constexpr qint64 kChunkBytes = 1024 * 1024;

class FileWarmUpTask : public QRunnable {
  public:
    explicit FileWarmUpTask(QString location)
            : m_location(std::move(location)) {
        setAutoDelete(true);
    }

    void run() override {
#ifdef Q_OS_WIN
        // Prioridade de fundo do Windows: o disco e o processador atendem
        // primeiro o som e a interface
        const bool background = SetThreadPriority(
                GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
#endif
        QFile file(m_location);
        qint64 total = 0;
        if (file.open(QIODevice::ReadOnly)) {
            std::vector<char> buffer(kChunkBytes);
            while (true) {
                const qint64 read = file.read(buffer.data(), kChunkBytes);
                if (read <= 0) {
                    break;
                }
                total += read;
            }
        }
#ifdef Q_OS_WIN
        if (background) {
            SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
        }
#endif
        qDebug() << "Faixa na memoria:" << total / 1024 << "KB de" << m_location;
    }

  private:
    const QString m_location;
};

QThreadPool* warmUpPool() {
    // Um fio so, separado do resto do app
    static QThreadPool* pPool = [] {
        auto* pNewPool = new QThreadPool();
        pNewPool->setMaxThreadCount(1);
        pNewPool->setExpiryTimeout(30000);
        return pNewPool;
    }();
    return pPool;
}

} // namespace

void warmUpFileInBackground(const QString& location) {
    if (location.isEmpty()) {
        return;
    }
    const QFileInfo info(location);
    if (!info.isFile() || info.size() <= 0 || info.size() > kMaxWarmUpBytes) {
        return;
    }
    warmUpPool()->start(new FileWarmUpTask(location));
}

} // namespace mixxx
