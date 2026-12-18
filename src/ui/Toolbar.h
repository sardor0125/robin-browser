// Toolbar — yuqori asboblar qatori: orqaga / oldinga / yangilash-to'xtatish,
// sayt ma'lumoti, keng manzil satri, yulduzcha, Robin Focus («RF»), Robin Kids
// («Kids»), «Ko'proq» menyusi va (faqat ixcham sarlavha rejimida) oyna tugmalari.
// Tor oynada «RF» va «Kids» yozuvlari yashiriladi, yanada torda ikkalasi menyuga o'tadi.
#pragma once

#include <QUrl>
#include <QWidget>

class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QToolButton;

namespace robin {

class Suggestions;

enum class SiteState { Ichki, Xavfsiz, Oddiy, Fayl, Ogohlantirish };
enum class FocusState { Ochiq, Yoqilgan, QoidaYoq };

class Toolbar : public QWidget {
    Q_OBJECT
public:
    explicit Toolbar(bool maxfiy, QWidget* parent = nullptr);

    QLineEdit* addressEdit() const { return edit_; }
    Suggestions* suggestions() const { return suggestions_; }
    QToolButton* focusButton() const { return focus_; }
    QToolButton* kidsButton() const { return kids_; }
    QToolButton* backButton() const { return back_; }
    QToolButton* forwardButton() const { return forward_; }
    QToolButton* moreButton() const { return more_; }
    QToolButton* starButton() const { return star_; }
    QToolButton* siteButton() const { return site_; }
    QMenu* backMenu() const { return backMenu_; }
    QMenu* forwardMenu() const { return forwardMenu_; }

    void setNavState(bool canBack, bool canForward, bool loading);
    void setAddress(const QUrl& url, SiteState state);
    void setBookmarked(bool on);
    void setStarEnabled(bool on);
    void setZoom(double factor);
    void setFocusState(FocusState s);
    void focusAddress();
    void setWindowControlsVisible(bool on);
    // Sozlamada o'chirilsa tugma butunlay yashiriladi (Robin Kids «…» menyusida qoladi).
    void setKidsEnabled(bool on);
    void updateMaximizeIcon(bool maximized);
    bool focusInMenu() const { return focusInMenu_; }

signals:
    void backClicked();
    void forwardClicked();
    void reloadClicked();
    void stopClicked();
    void siteInfoClicked();
    void starClicked();
    void focusClicked();
    void kidsClicked();
    void moreClicked();
    void zoomClicked();
    void historyMenuAboutToShow(QMenu* menu, bool forward);
    void minimizeClicked();
    void maximizeClicked();
    void closeClicked();
    void escapePressed();

protected:
    bool eventFilter(QObject* obj, QEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;

private:
    QToolButton* makeButton(const QString& name, const QString& tip);
    void restyle();
    void applyWidth();
    void showDisplayText();

    bool maxfiy_;
    QToolButton* back_;
    QToolButton* forward_;
    QToolButton* reload_;
    QFrame* address_;
    QToolButton* site_;
    QLineEdit* edit_;
    QToolButton* zoom_;
    QToolButton* star_;
    QToolButton* focus_;
    QToolButton* kids_;
    QToolButton* more_;
    QToolButton* min_;
    QToolButton* max_;
    QToolButton* close_;
    QMenu* backMenu_;
    QMenu* forwardMenu_;
    Suggestions* suggestions_;

    QUrl url_;
    SiteState siteState_ = SiteState::Ichki;
    FocusState focusState_ = FocusState::QoidaYoq;
    bool focusStateSet_ = false;
    int zoomPct_ = -1;
    bool loading_ = false;
    bool bookmarked_ = false;
    bool maximized_ = false;
    bool focusInMenu_ = false;
    bool kidsEnabled_ = true;
};

} // namespace robin
