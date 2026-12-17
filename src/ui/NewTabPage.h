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
    QString wallpaperKey() const;   // hozir chizilayotgan fon (sinov va keshni tekshirish uchun)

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

private:
    void rebuildLinks();
    void restyle();
    void layoutOverlays();
    void showCustomizeMenu();
    void editLink(int index);
    bool saveLinks(const QList<QuickLink>& l);   // xatoda sababini aytadi, eski ro'yxat qoladi
    void updateResume();
    void relayout();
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
