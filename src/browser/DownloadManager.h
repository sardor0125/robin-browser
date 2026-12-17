// DownloadManager — profil yuklamalari ro'yxati.
// Fayllar hech qachon avtomatik ishga tushirilmaydi: foydalanuvchi faqat
// «Papkada ko'rsatish» tugmasi bilan joylashuvni ochishi mumkin.
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWebEngineDownloadRequest>

class QWebEngineProfile;
class QWebEnginePage;
class QWebEngineDownloadRequest;

namespace robin {

struct DownloadItem {
    enum class State { Kutilmoqda, Yuklanmoqda, Pauza, Tugadi, BekorQilindi, Xato };
    int id = 0;
    QString fileName;
    QString directory;
    QString url;
    qint64 received = 0;
    qint64 total = -1;
    State state = State::Kutilmoqda;
    QString error;
    QDateTime started;
    QPointer<QWebEngineDownloadRequest> request;
};

class DownloadManager : public QObject {
    Q_OBJECT
public:
    DownloadManager(QWebEngineProfile* profile, bool maxfiy, QObject* parent = nullptr);

    const QList<DownloadItem>& items() const { return items_; }
    int activeCount() const;
    // Shu sahifadan boshlangan, hali tugamagan yuklama bormi (Tejamkorlik uchun).
    bool hasActiveFor(const QWebEnginePage* page) const;
    bool isPrivate() const { return maxfiy_; }

    void cancel(int id);
    void pause(int id);
    void resume(int id);
    void removeFinished();
    void showInFolder(int id) const;
    void cancelActive();

signals:
    void changed();
    void started(const QString& fileName);
    void finished(const QString& fileName, bool ok);

private:
    void onRequested(QWebEngineDownloadRequest* req);
    DownloadItem* find(int id);
    void refresh(int id);

    bool maxfiy_;
    int nextId_ = 1;
    QList<DownloadItem> items_;
};

} // namespace robin
