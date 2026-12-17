// NavigationController — bitta varaqning orqaga/oldinga tarixi.
//
// HistoryModel (std::list + iterator) — haqiqat manbai: tugmalar holati,
// ro'yxat menyusi va sessiya shundan olinadi. Chromium tarixi (QWebEngineHistory)
// faqat yordamchi: undan olingan surat HistorySync orqali modelga tushiriladi.
//
// Barcha kirishlar (tugmalar, Alt+←/→, sichqonchaning yon tugmalari, ro'yxat
// menyusi, Ctrl+K) faqat shu klassning back()/forward()/goToEntry() funksiyalarini
// chaqiradi — boshqa joyda history()->back() yo'q.
#pragma once

#include "HistoryModel.h"
#include "HistorySync.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVector>

#include <memory>

class QWebEnginePage;

namespace robin {

struct NavEntry {
    quint64 id = 0;
    QString url;
    QString title;
};

class NavigationController : public QObject {
    Q_OBJECT
public:
    explicit NavigationController(QObject* parent = nullptr);

    void attach(QWebEnginePage* page);
    // Varaq uxlaganda: sahifa yopiladi, model (yozuvlar) qoladi.
    void detach();
    QWebEnginePage* page() const { return page_; }

    const HistoryModel& model() const { return model_; }
    bool canBack() const { return model_.canBack(); }
    bool canForward() const { return model_.canForward(); }
    bool isEmpty() const { return model_.bosh(); }

    bool back();
    bool forward();
    bool goToEntry(quint64 id);

    // WebPage::acceptNavigationRequest dan: navigatsiya turi haqida ishora.
    void hint(NavHint h);

    // Dvigatel suratini o'qib modelni yangilash. Har signalda chaqirilsa ham xavfsiz.
    SyncNatija sync();

    QVector<NavEntry> backEntries(int n) const;
    QVector<NavEntry> forwardEntries(int n) const;
    QVector<NavEntry> entries() const;
    int currentIndex() const;
    quint64 currentId() const;

    // Uxlab turgan varaq uchun: model sessiya yozuvlaridan.
    void restoreModel(const QVector<NavEntry>& entries, int current);
    // Dvigatel tarixi tiklangandan keyin: model dvigateldan qayta quriladi.
    void adoptEngine();

signals:
    void changed();
    void synced(robin::SyncNatija natija, quint64 entryId);

private:
    EngineSnapshot snapshot() const;

    QPointer<QWebEnginePage> page_;
    HistoryModel model_;
    std::unique_ptr<HistorySync> sync_;
};

} // namespace robin
