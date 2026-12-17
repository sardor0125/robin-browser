#include "DownloadManager.h"

#include "Settings.h"

#include <algorithm>

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QWebEngineDownloadRequest>
#include <QWebEngineProfile>

namespace robin {

DownloadManager::DownloadManager(QWebEngineProfile* profile, bool maxfiy, QObject* parent)
    : QObject(parent), maxfiy_(maxfiy)
{
    connect(profile, &QWebEngineProfile::downloadRequested, this, &DownloadManager::onRequested);
}

void DownloadManager::onRequested(QWebEngineDownloadRequest* req)
{
    if (req->state() != QWebEngineDownloadRequest::DownloadRequested) {
        return;
    }
    // Saqlanadigan sahifalar (Ctrl+S) ham shu yerdan o'tadi; papka — sozlamalardagi.
    const QString dir = Settings::instance().downloadDir();
    QDir().mkpath(dir);
    req->setDownloadDirectory(dir);

    // Bir xil nomli fayl bo'lsa, ustiga yozmaymiz: "nom (1).ext".
    QString name = req->downloadFileName();
    if (name.isEmpty()) {
        name = QStringLiteral("yuklama");
    }
    const QFileInfo fi(name);
    int n = 1;
    while (QFileInfo::exists(QDir(dir).filePath(name))) {
        const QString suffix = fi.completeSuffix();
        name = fi.baseName() + QStringLiteral(" (%1)").arg(n++) + (suffix.isEmpty() ? QString() : QLatin1Char('.') + suffix);
    }
    req->setDownloadFileName(name);

    DownloadItem item;
    item.id = nextId_++;
    item.fileName = name;
    item.directory = dir;
    item.url = req->url().toDisplayString();
    item.total = req->totalBytes();
    item.state = DownloadItem::State::Yuklanmoqda;
    item.started = QDateTime::currentDateTime();
    item.request = req;
    const int id = item.id;
    items_.prepend(item);

    connect(req, &QWebEngineDownloadRequest::receivedBytesChanged, this, [this, id] { refresh(id); });
    connect(req, &QWebEngineDownloadRequest::totalBytesChanged, this, [this, id] { refresh(id); });
    connect(req, &QWebEngineDownloadRequest::isPausedChanged, this, [this, id] { refresh(id); });
    connect(req, &QWebEngineDownloadRequest::stateChanged, this, [this, id] { refresh(id); });

    req->accept();
    emit started(name);
    emit changed();
}

DownloadItem* DownloadManager::find(int id)
{
    for (auto& it : items_) {
        if (it.id == id) {
            return &it;
        }
    }
    return nullptr;
}

void DownloadManager::refresh(int id)
{
    DownloadItem* it = find(id);
    if (!it || !it->request) {
        return;
    }
    QWebEngineDownloadRequest* r = it->request;
    it->received = r->receivedBytes();
    it->total = r->totalBytes();
    const auto oldState = it->state;
    switch (r->state()) {
    case QWebEngineDownloadRequest::DownloadRequested:
        it->state = DownloadItem::State::Kutilmoqda;
        break;
    case QWebEngineDownloadRequest::DownloadInProgress:
        it->state = r->isPaused() ? DownloadItem::State::Pauza : DownloadItem::State::Yuklanmoqda;
        break;
    case QWebEngineDownloadRequest::DownloadCompleted:
        it->state = DownloadItem::State::Tugadi;
        break;
    case QWebEngineDownloadRequest::DownloadCancelled:
        it->state = DownloadItem::State::BekorQilindi;
        break;
    case QWebEngineDownloadRequest::DownloadInterrupted:
        it->state = DownloadItem::State::Xato;
        it->error = r->interruptReasonString();
        break;
    }
    if (oldState != it->state
        && (it->state == DownloadItem::State::Tugadi || it->state == DownloadItem::State::Xato)) {
        emit finished(it->fileName, it->state == DownloadItem::State::Tugadi);
    }
    emit changed();
}

int DownloadManager::activeCount() const
{
    int n = 0;
    for (const auto& it : items_) {
        if (it.state == DownloadItem::State::Yuklanmoqda || it.state == DownloadItem::State::Pauza
            || it.state == DownloadItem::State::Kutilmoqda) {
            ++n;
        }
    }
    return n;
}

bool DownloadManager::hasActiveFor(const QWebEnginePage* page) const
{
    if (!page) {
        return false;
    }
    for (const auto& it : items_) {
        const bool active = it.state == DownloadItem::State::Yuklanmoqda || it.state == DownloadItem::State::Pauza
            || it.state == DownloadItem::State::Kutilmoqda;
        if (active && it.request && it.request->page() == page) {
            return true;
        }
    }
    return false;
}

void DownloadManager::cancel(int id)
{
    if (DownloadItem* it = find(id); it && it->request) {
        it->request->cancel();
    }
}

void DownloadManager::pause(int id)
{
    if (DownloadItem* it = find(id); it && it->request) {
        it->request->pause();
    }
}

void DownloadManager::resume(int id)
{
    if (DownloadItem* it = find(id); it && it->request) {
        it->request->resume();
    }
}

void DownloadManager::removeFinished()
{
    items_.erase(std::remove_if(items_.begin(), items_.end(),
                                [](const DownloadItem& it) {
                                    return it.state == DownloadItem::State::Tugadi
                                        || it.state == DownloadItem::State::BekorQilindi
                                        || it.state == DownloadItem::State::Xato;
                                }),
                 items_.end());
    emit changed();
}

void DownloadManager::showInFolder(int id) const
{
    for (const auto& it : items_) {
        if (it.id == id) {
            // Faylni ochmaymiz (ishga tushirmaymiz) — faqat papkani.
            QDesktopServices::openUrl(QUrl::fromLocalFile(it.directory));
            return;
        }
    }
}

void DownloadManager::cancelActive()
{
    for (auto& it : items_) {
        if (it.request && (it.state == DownloadItem::State::Yuklanmoqda || it.state == DownloadItem::State::Pauza)) {
            it.request->cancel();
        }
    }
}

} // namespace robin
