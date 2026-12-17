// BrowserTab — bitta varaq: yangi varaq sahifasi, veb ko'rinish yoki xato sahifasi.
//
// Varaq «uxlab» turishi mumkin (sessiyadan tiklanganda): unda Chromium sahifasi
// yaratilmaydi, faqat sarlavha va tarix yozuvlari saqlanadi. Foydalanuvchi
// varaqni ochganda wake() sahifani yaratadi va tarixni tiklaydi.
#pragma once

#include "NavigationController.h"
#include "Suggestions.h"
#include "WebView.h"
#include "NewTabPage.h"
#include "ErrorView.h"

#include <QIcon>
#include <QPointer>
#include <QSet>
#include <QUrl>
#include <QWebEngineFullScreenRequest>
#include <QWidget>

#include <deque>
#include <functional>
#include <optional>

class QStackedLayout;
class QWebEngineFullScreenRequest;
class QWebEngineNewWindowRequest;
class QWebEngineLoadingInfo;
class QAuthenticator;

namespace robin {

class WebView;
class WebPage;
class NewTabPage;
class ErrorView;

// Ruxsat so'rovi (Qt versiyasidan mustaqil ko'rinishda).
struct PermissionRequest {
    QUrl origin;
    QString what;                 // "joylashuvingiz", "kamerangiz" ...
    std::function<void()> grant;
    std::function<void()> deny;
};

// Sessiya uchun varaq holati.
struct TabState {
    QString url;
    QString title;
    bool pinned = false;
    bool muted = false;
    QString group;
    double zoom = 1.0;
    QByteArray history;           // QWebEngineHistory oqimi (bo'lsa)
    QVector<NavEntry> entries;    // zaxira: yozuvlar ro'yxati
    int current = -1;
};

class BrowserTab : public QWidget {
    Q_OBJECT
public:
    explicit BrowserTab(bool maxfiy, QWidget* parent = nullptr);
    ~BrowserTab() override;

    bool isPrivate() const { return maxfiy_; }
    bool isNewTab() const;
    bool isDormant() const { return dormant_; }

    QString title() const;
    QUrl url() const;
    QIcon icon() const { return icon_; }
    bool isLoading() const { return loading_; }
    int progress() const { return progress_; }
    bool isAudible() const { return audible_; }
    bool isMuted() const { return muted_; }
    void setMuted(bool on);
    bool isPinned() const { return pinned_; }
    void setPinned(bool on) { pinned_ = on; emit changed(); }
    QString group() const { return group_; }
    void setGroup(const QString& g) { group_ = g; emit changed(); }
    double zoom() const { return zoom_; }
    void setZoom(double z);
    bool hasError() const { return errorShown_; }

    WebView* view() const { return view_; }
    WebPage* page() const;
    NavigationController* nav() { return &nav_; }
    const NavigationController* nav() const { return &nav_; }
    NewTabPage* newTabPage() const { return ntp_; }

    // Harakatlar
    void load(const QUrl& url);
    void navigateInput(const QString& text);
    void reload();
    bool isErrorShown() const { return errorShown_; }
    void stop();
    void back();
    void forward();
    void goToEntry(quint64 id);
    void wake();
    void focusContent();

    // Tejamkorlik. Sahifani yopib, varaqni «uxlatadi» (sarlavha, tarix, masshtab qoladi).
    // Chaqirishdan oldin sleepCandidate() va hasUnsavedInput() bilan tekshiring.
    void goToSleep();
    // Foydalanuvchi shu varaqdan oxirgi marta qachon chiqqan (ms, epoch).
    qint64 lastActiveMs() const { return lastActiveMs_; }
    void markActive(qint64 nowMs) { lastActiveMs_ = nowMs; }
    bool isCapturing() const { return capturing_; }
    // Formada foydalanuvchi o'zi yozgan va hali yuborilmagan matn bormi (asinxron).
    // Qiymatlarning o'zi o'qilmaydi, faqat «bor/yo'q».
    void hasUnsavedInput(std::function<void(bool)> done) const;

    // Yangi oyna so'rovi uchun: sahifani darhol yaratib beradi.
    WebPage* ensurePage();

    // Yangi varaq qidiruvida ochiq varaqlarni ham taklif qilish uchun (oyna beradi).
    void setTabProvider(std::function<QList<Suggestion>()> f);

    TabState state() const;
    void restore(const TabState& st, bool lazy);

    // Joriy so'rov (oyna ruxsat panelida ko'rsatadi).
    // A08: hozirgi hujjatning javob kutayotgan ruxsat so'rovlari navbati. Birinchisi
    // ko'rsatiladi; javob berilgach keyingisi chiqadi. Sahifa almashsa hammasi rad etiladi.
    const PermissionRequest* pendingPermission() const { return permissions_.empty() ? nullptr : &permissions_.front(); }
    int pendingPermissionCount() const { return static_cast<int>(permissions_.size()); }
    void answerPermission(bool grant);
    // Navbatdagi barcha so'rovlarni rad etadi (sahifa almashganda, uxlashda, yopilishda).
    void denyAllPermissions();
    static constexpr int kMaxPendingPermissions = 4;
    // So'rovni navbatga qo'yadi (sahifa signallaridan; sinovlar ham shu orqali).
    void setPermission(PermissionRequest req);

signals:
    void changed();
    void loadProgress(int percent);
    void loadSucceeded(const QUrl& url);   // sahifa to'liq yuklandi (Brauzer xotirasi uchun)
    void loadAbandoned(const QUrl& url);   // yuklash to'xtatildi yoki xato bilan tugadi
    void linkHovered(const QString& url);
    void newWindowRequested(QWebEngineNewWindowRequest& req);
    void fullScreenRequested(QWebEngineFullScreenRequest req);
    void permissionChanged();
    void message(const QString& text);
    void ntpResumeRequested();
    void ntpResumeDismissed();
    void closeRequested();
    void tabSwitchRequested(int index);
    void liveAddRequested();
    void siteEditRequested();
    void dictAddRequested(const QString& selected);
    void captureRequested();

private:
    void createView();
    void setupPage(WebPage* p);
    void askAuth(const QUrl& url, QAuthenticator* auth, const QString& proxyHost);
    void showNewTab();
    void showWeb();
    void showError(const QString& title, const QString& text, const QUrl& url);
    void onLoading(const QWebEngineLoadingInfo& info);
    void onSynced(SyncNatija r, quint64 id);
    void saveFavicon(const QIcon& icon);
    void startCapture(const QUrl& origin);
    void installEditTracker(QWebEnginePage* p);

    bool maxfiy_;
    bool dormant_ = false;
    QStackedLayout* stack_ = nullptr;
    NavigationController nav_;
    QPointer<WebView> view_;
    QPointer<NewTabPage> ntp_;
    QPointer<ErrorView> error_;
    bool errorShown_ = false;

    QIcon icon_;
    bool loading_ = false;
    int progress_ = 0;
    bool audible_ = false;
    bool capturing_ = false;      // kamera/mikrofon/ekran ruxsati berilgan (sahifa almashguncha)
    QUrl capturedOrigin_;
    qint64 lastActiveMs_ = 0;
    bool muted_ = false;
    bool pinned_ = false;
    QString group_;
    double zoom_ = 1.0;
    QString dormantTitle_;
    QUrl dormantUrl_;
    TabState dormantState_;
    QUrl pendingUrl_;             // yangi varaqdan birinchi yuklanayotgan manzil

    qint64 lastVisitId_ = 0;
    quint64 lastVisitEntry_ = 0;
    QSet<quint64> postEntries_;
    QString authKey_;             // oxirgi login so'ragan sayt + izoh
    int authAttempts_ = 0;
    static constexpr int kMaxAuthAttempts = 3;   // forma natijasi bo'lgan yozuvlar
    std::deque<PermissionRequest> permissions_;
    std::function<QList<Suggestion>()> tabProvider_;
};

} // namespace robin
