// FocusController — Robin Focus rejimi.
//
// Ishlash tartibi:
//   1. Qoidalar :/robin/focus/rules.json dan o'qiladi (sayt -> variantlar -> CSS tanlovchilar).
//   2. Profilga izolyatsiya qilingan dunyoda (ApplicationWorld) ishlaydigan bitta
//      skript qo'shiladi. U sahifa ochilishi bilanoq yoqilgan saytlarda uslubni qo'yadi.
//   3. Tugma bosilganda sahifa QAYTA YUKLANMAYDI: o'sha skript joriy sahifada
//      runJavaScript bilan ishga tushadi va uslubni qo'shadi yoki olib tashlaydi.
//   4. Holat har domen uchun saqlanadi. Maxfiy profilda holat faqat xotirada.
#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>

class QWebEngineProfile;
class QWebEnginePage;

namespace robin {

struct FocusOption {
    QString key;
    QString label;
    QString hint;
    QStringList selectors;
    bool byDefault = true;
    bool available = true;
};

struct FocusSite {
    QString id;
    QString name;
    QStringList domains;
    QList<FocusOption> options;
};

class FocusController : public QObject {
    Q_OBJECT
public:
    FocusController(QWebEngineProfile* profile, bool maxfiy, QObject* parent = nullptr);

    const QList<FocusSite>& sites() const { return sites_; }

    // Sahifa manziliga mos sayt qoidasi (yo'q bo'lsa nullptr).
    const FocusSite* siteFor(const QUrl& url) const;
    // Qoida qaysi domen bo'yicha mos keldi ("m.youtube.com" -> "youtube.com").
    QString ruleDomain(const QUrl& url) const;

    bool isEnabled(const QUrl& url) const;
    void setEnabled(const QUrl& url, bool on);

    bool option(const QString& siteId, const QString& key) const;
    void setOption(const QString& siteId, const QString& key, bool on);
    void resetOptions(const QString& siteId);
    // Hamma saytlar: yoqilgan/o'chirilgan ro'yxati va tanlovlar boshlang'ich holatga.
    void resetAll();

    // Joriy holatni sahifaga qo'llash (qayta yuklamasdan).
    void applyTo(QWebEnginePage* page) const;

    // Sahifada har variant bo'yicha nechta blok topilganini sanaydi (yashirilgan bo'lsa ham).
    // Ichma-ich mos kelgan elementlar bitta hisoblanadi. Natija: variant kaliti -> son.
    void countBlocks(QWebEnginePage* page, const QString& siteId,
                     const std::function<void(const QHash<QString, int>&)>& done) const;

    // Sinovlar uchun: sayt uchun yig'ilgan CSS.
    QString cssFor(const QString& siteId) const;

signals:
    void changed();

private:
    void loadRules();
    void updateBootScript();
    QString script(const QString& mode) const;
    QString mapJson() const;

    QWebEngineProfile* profile_;
    bool maxfiy_;
    QList<FocusSite> sites_;
    QString template_;
    // Xotiradagi holat (doimiy profilda Settings bilan sinxron).
    QSet<QString> enabled_;
    QSet<QString> disabled_;
    QHash<QString, bool> options_;
};

} // namespace robin
