// NewTabPage — yangi varaq: fon rasmi, logotip, qidiruv, tezkor havolalar,
// «Davom etish» qatori va pastki o'ng burchakdagi sozlash tugmasi.
// Soat, statistika yoki reklama yo'q.
// Ko'rinish tanlangan dizayndan (Theme::ntp) olinadi: bitta sahifa, 5 ta nusxa emas.
// Original'da avvalgi joylashuv saqlangan; Pearl — gorizontal tugmalar, Samarqand — doiralar,
// Eclipse — keng oynada chapdagi guruh.
#pragma once

#include <QPixmap>
#include <QWidget>

class QLineEdit;
class QLabel;
class QTimer;
class QFrame;
class QHBoxLayout;
class QVBoxLayout;
class QSpacerItem;
class QToolButton;
class QPushButton;

namespace robin {

class Suggestions;
class LiveBoard;
struct QuickLink;
struct NtpLook;
class QuickLinksArea;

class NewTabPage : public QWidget {
    Q_OBJECT
public:
    explicit NewTabPage(bool maxfiy, QWidget* parent = nullptr);
    ~NewTabPage() override;

    void focusSearch();
    QLineEdit* searchEdit() const { return edit_; }
    Suggestions* suggestions() const { return suggestions_; }
    LiveBoard* liveBoard() const { return live_; }

    // O'ng tomondagi yon panel egallagan kenglik: guruh qolgan bo'sh joyda joylashadi.
    void setReservedRight(int px);
    // Sinovlar uchun: logotip, qidiruv va havolalar guruhining joyi va havolalar soni.
    QRect groupGeometry() const;
    QuickLinksArea* linksArea() const { return links_; }
    QList<QWidget*> linkTiles() const;   // havola tugmalari (oxirgisi — «Qo'shish»)
    int linkRows() const;
    bool linksFit() const;               // havolalar maydoni to'liq ko'rinadi (nomlar kesilmagan)
    // C02: past oynada guruh joyga sig'masa — ko'rinib turgan qismi va aylantirish imkoni.
    QRect groupVisibleRect() const;
    int groupOverflow() const { return overflow_; }
    int groupScroll() const { return scrollY_; }
    QString wallpaperKey() const;   // hozir chizilayotgan fon (sinov va keshni tekshirish uchun)
    bool isLeftAligned() const { return chapda_; }   // Eclipse: guruh chapda
    // C09: sifatli masshtablash necha marta bajarilgani va keshdagi o'lchamlar soni.
    bool wallpaperReady() const;   // hozirgi o'lcham uchun sifatli fon tayyor (sinov uchun)
    static int wallpaperScaleCount();
    static int wallpaperCacheEntries();
    static constexpr int kEclipseLeftOn = 1100;    // shundan kengayganda chapga
    static constexpr int kEclipseLeftOff = 1060;   // shundan torayganda markazga

    // «Davom etish» qatori: faqat haqiqiy ma'lumot bo'lsa ko'rsatiladi.
    static void setResumeInfo(const QString& label, int tabCount);
    static void clearResumeInfo();

signals:
    void submitted(const QString& text);
    void openUrl(const QUrl& url);
    void tabRequested(int index); // Ctrl+K/taklifda ochiq varaq tanlandi
    void resumeRequested();
    void resumeDismissed();

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    QMetaObject::Connection focusConn_;
    void rebuildLinks();
    void restyle();
    void layoutOverlays();
    void showCustomizeMenu();
    void editLink(int index);
    bool saveLinks(const QList<QuickLink>& l);   // xatoda sababini aytadi, eski ro'yxat qoladi
    void updateResume();
    void relayout();
    void placeGroup();                    // aylantirish o'zgarganda guruhni joyiga qo'yadi
    void ensureVisibleInGroup(QWidget* w);
    NtpLook look() const;

    bool maxfiy_;
    QTimer* wallpaperTimer_ = nullptr;
    QWidget* group_;
    QVBoxLayout* groupLayout_;
    QWidget* brand_;
    QSpacerItem* gapBrand_;
    QSpacerItem* gapSearch_;
    QSpacerItem* gapLive_ = nullptr;
    int reservedRight_ = 0;
    bool chapda_ = false;     // guruh chapda (Eclipse, keng oyna)
    bool ixcham_ = false;
    int overflow_ = 0;        // guruh balandligidan ko'rinadigan joy qancha kam
    int scrollY_ = 0;         // guruh qancha yuqoriga surilgan
    QRect area_;              // guruh uchun ajratilgan hudud (yuqori va pastki chegaralar)
    int groupY_ = 0;          // aylantirishsiz guruh y koordinatasi
    bool relayoutQueued_ = false;     // past oyna: logotip va oraliqlar kichikroq
    int shape_ = -1;          // havolalar qaysi shaklda qurilgan
    QLabel* logo_;
    QLabel* wordmark_;
    QFrame* searchFrame_;
    QLabel* searchIcon_;
    QLineEdit* edit_;
    QLabel* hint_;
    QuickLinksArea* links_;
    QLabel* privateInfo_ = nullptr;
    QToolButton* customize_;
    QFrame* resume_;
    QLabel* resumeText_;
    QPushButton* resumeButton_;
    QToolButton* resumeClose_;
    Suggestions* suggestions_;
    LiveBoard* live_ = nullptr;
};

} // namespace robin
