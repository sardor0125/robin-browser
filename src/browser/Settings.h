// Settings — foydalanuvchi sozlamalari (QSettings, INI fayl).
// Fayl joyi: <profil papkasi>/robin.ini. Sinovlarda ROBIN_PROFILE_DIR muhit
// o'zgaruvchisi bilan vaqtinchalik papka berish mumkin.
#pragma once

#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>

namespace robin {

struct SearchEngine {
    QString key;
    QString name;
    QString urlTemplate;   // %1 o'rniga UTF-8 bo'yicha kodlangan so'rov qo'yiladi
};

class Settings : public QObject {
    Q_OBJECT
public:
    static Settings& instance();

    // Profil papkasi (SQLite, sessiya, INI shu yerda).
    static QString profileDir();

    // Qidiruv tizimlari
    static QList<SearchEngine> searchEngines();
    SearchEngine searchEngine() const;
    void setSearchEngine(const QString& key);

    // Boshlanish: "newtab" yoki "restore"
    QString startup() const;
    void setStartup(const QString& v);
    bool saveSession() const;
    void setSaveSession(bool on);

    QString theme() const;          // system / light / dark
    void setTheme(const QString& v);
    // Dizayn: "original" (standart), "aurora", "pearl", "eclipse", "samarqand".
    // Rang rejimidan (theme) alohida saqlanadi; noma'lum qiymat "original" deb o'qiladi.
    QString design() const;
    void setDesign(const QString& v);
    bool reduceMotion() const;
    void setReduceMotion(bool on);

    double defaultZoom() const;     // 1.0 = 100%
    void setDefaultZoom(double z);

    QString language() const;       // "uz" (boshqalari tarjima tayyor bo'lganda)
    void setLanguage(const QString& v);

    QString downloadDir() const;
    void setDownloadDir(const QString& v);

    bool sidebarCollapsed() const;
    void setSidebarCollapsed(bool on);

    QString ntpBackground() const;  // "wallpaper" yoki "gradient"
    void setNtpBackground(const QString& v);
    // C07: yangi varaqda tezkor havolalar. O'zgarsa changed("ntp/showLinks") — barcha oynalar yangilanadi.
    bool ntpShowLinks() const;
    void setNtpShowLinks(bool on);
    // Asboblar qatoridagi «Kids» tugmasi. O'zgarsa changed("toolbar/kidsButton") — barcha oynalar yangilanadi.
    bool kidsButton() const;
    void setKidsButton(bool on);

    bool smoothScroll() const;      // silliq (animatsiyali) aylantirish; standart o'chiq — sekin kompyuterlarda qotiradi
    void setSmoothScroll(bool on);

    // Video karta: "auto" (Chromium tanlaydi, tavsiya), "force" (ro'yxatga qaramay), "opengl" (muqobil usul) yoki "off".
    // O'zgarishi Robin qayta ochilganda kuchga kiradi.
    QString graphicsMode() const;
    void setGraphicsMode(const QString& v);   // yangi rejim tanlansa, zaxira holati ham tozalanadi
    bool graphicsFallback() const;            // majburlab yoqish oldin ishlamagan — xavfsiz yo'lda
    void setGraphicsFallback(bool on);
    bool graphicsProbePending() const;        // shu ishga tushish hali «sinovda»
    void setGraphicsProbePending(bool on);

    // Xotira kam qolganda (kompyuter xotirasining 85%+ band) eski fon varaqlarini uxlatish.
    // «Uzoq ishlatilmagan varaqlarni uxlatish» o'chiq bo'lsa ham ishlaydi; standart yoqilgan.
    bool lowMemorySleep() const;
    void setLowMemorySleep(bool on);

    void sync();

    bool compactTitleBar() const;   // tajribaviy: o'z sarlavha paneli
    void setCompactTitleBar(bool on);

    // Robin Focus
    bool focusDefaultOn() const;    // yangi saytlarda avtomatik yoqish
    void setFocusDefaultOn(bool on);
    QStringList focusEnabledDomains() const;
    void setFocusEnabledDomains(const QStringList& d);
    QStringList focusDisabledDomains() const;   // standart yoqilgan bo'lsa ham o'chirilganlar
    void setFocusDisabledDomains(const QStringList& d);
    bool focusOption(const QString& key, bool def = true) const;   // masalan "youtube/recommendations"
    void setFocusOption(const QString& key, bool on);
    void clearFocusOptions();      // hamma saytdagi tanlovlarni boshlang'ich holatga

    // Lug'at: sahifada lug'atdagi so'zlarni belgilash
    bool dictHighlight() const;
    void setDictHighlight(bool on);

    // Tejamkorlik: uzoq ishlatilmagan varaqlarni uxlatish (faqat foydalanuvchi yoqsa).
    bool tabSleepEnabled() const;
    void setTabSleepEnabled(bool on);
    int tabSleepMinutes() const;    // 15 / 30 / 60 / 120
    void setTabSleepMinutes(int m);

    // Brauzer xotirasi (faqat foydalanuvchi yoqsa; saytlar alohida ruxsat bilan).
    bool memoryEnabled() const;
    void setMemoryEnabled(bool on);
    int memoryDays() const;         // 0 — cheklanmagan; standart 90
    void setMemoryDays(int d);
    int memoryMaxMB() const;        // standart 200
    void setMemoryMaxMB(int mb);

    // Jonli bosh sahifa: tekshiruvlarni vaqtincha to'xtatish va tizim bildirishnomalari.
    bool livePaused() const;
    void setLivePaused(bool on);
    bool liveSystemNotify() const;   // standart: yoqilgan (faqat foydalanuvchi belgilagan qiymatlar uchun)
    void setLiveSystemNotify(bool on);

    QSettings& raw() { return s_; }

signals:
    void changed(const QString& key);

private:
    Settings();
    void set(const QString& key, const QVariant& v);
    QSettings s_;
};

} // namespace robin
