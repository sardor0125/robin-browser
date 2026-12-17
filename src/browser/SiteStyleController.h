// SiteStyleController — saqlangan «Saytni moslash» qoidalarini profil sahifalariga qo'llaydi.
// Har profil (oddiy va maxfiy) uchun bitta. Maxfiy oyna qoidalarni faqat o'qiydi.
#pragma once

#include "SiteStyleStore.h"

#include <QObject>

class QWebEnginePage;
class QWebEngineProfile;

namespace robin {

class SiteStyleController : public QObject {
    Q_OBJECT
public:
    explicit SiteStyleController(QWebEngineProfile* profile, QObject* parent = nullptr);

    // Joriy sahifaga qoidalarni darhol qo'llash (sahifa qayta yuklanmaydi). done — natija JSON.
    static void applyRules(QWebEnginePage* page, const QList<SiteRule>& rules,
                           const std::function<void(const QString&)>& done = {});
    static QString rulesJson(const QList<SiteRule>& rules);

private:
    void updateBootScript();
    QWebEngineProfile* profile_;
};

} // namespace robin
