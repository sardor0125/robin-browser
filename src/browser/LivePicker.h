// LivePicker — joriy varaqda «Bosh sahifaga qo'shish» uchun element tanlash rejimi.
// Skript ApplicationWorld'da ishlaydi; natija 150 ms da bir so'rab olinadi (sahifa C++ ga
// to'g'ridan-to'g'ri murojaat qila olmaydi). Varaq yopilsa yoki boshqa sahifaga o'tilsa — bekor.
#pragma once

#include "LiveStore.h"

#include <QJsonArray>
#include <QObject>
#include <QPointer>
#include <QUrl>

class QTimer;

namespace robin {

class BrowserTab;

struct LivePick {
    QUrl url;
    QString pageTitle;
    QString selector;         // LiveItem::selector uchun tayyor JSON
    QString text;             // tanlangan elementning matni
    bool inTable = false;     // element jadval ichida (yoki jadvalning o'zi)
    bool wholeTable = false;  // jadvalning o'zi bosilgan
    QJsonArray rows;          // jadval qatorlari
};

class LivePicker : public QObject {
    Q_OBJECT
public:
    explicit LivePicker(BrowserTab* tab, QObject* parent = nullptr);
    ~LivePicker() override;

    // Sahifa kuzatishga yaroqlimi (http/https, maxfiy emas, kirish/to'lov sahifasi emas).
    static QString refusal(const QUrl& url, bool privateWindow);

    void start();
    void cancel();
    BrowserTab* tab() const;

signals:
    void picked(const robin::LivePick& pick);
    void refused(const QString& why);   // tanlangan joyni kuzatib bo'lmaydi (rejim davom etadi)
    void finished();                    // tanlandi yoki bekor qilindi — obyekt o'chirilishi mumkin

private:
    void poll();
    void stop();

    QPointer<BrowserTab> tab_;
    QUrl url_;
    QTimer* timer_ = nullptr;
    bool active_ = false;
};

// Tanlovdan LiveItem tayyorlaydi (sarlavha, tur, boshlang'ich qiymat). table=true — butun jadval.
LiveItem liveItemFromPick(const LivePick& pick, bool table);

} // namespace robin
