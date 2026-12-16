// NewTabPage — yangi varaq: Robin fon rasmi, logotip, qidiruv, tezkor havolalar,
// «Davom etish» qatori va pastki o'ng burchakdagi sozlash tugmasi.
// Soat, statistika yoki reklama yo'q.
#pragma once

#include <QPixmap>
#include <QWidget>

class QLineEdit;
class QLabel;
class QFrame;
class QHBoxLayout;
class QToolButton;
class QPushButton;

namespace robin {

class Suggestions;
struct QuickLink;

class NewTabPage : public QWidget {
    Q_OBJECT
public:
    explicit NewTabPage(bool maxfiy, QWidget* parent = nullptr);

    void focusSearch();
    QLineEdit* searchEdit() const { return edit_; }
    Suggestions* suggestions() const { return suggestions_; }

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
    void updateResume();

    bool maxfiy_;
    QLabel* logo_;
    QLabel* wordmark_;
    QFrame* searchFrame_;
    QLabel* searchIcon_;
    QLineEdit* edit_;
    QLabel* hint_;
    QWidget* linksRow_;
    QHBoxLayout* linksLayout_;
    QLabel* privateInfo_ = nullptr;
    QToolButton* customize_;
    QFrame* resume_;
    QLabel* resumeText_;
    QPushButton* resumeButton_;
    QToolButton* resumeClose_;
    Suggestions* suggestions_;
    QPixmap wallpaper_;
    QPixmap scaled_;
    QSize scaledFor_;
};

} // namespace robin
