// SiteEditBar — «Saytni moslash» rejimidagi panel: manzil qatori ostida, sahifani pastga suradi (hech narsani yopmaydi).
// Tanlangan element, amallar (yashirish, rang, ajratish, blok, kattaroq blok, ortga, qoidalar,
// asliga qaytarish) va oxirgi xabar ko'rsatiladi. Tugmalar tor oynada keyingi qatorga o'tadi.
#pragma once

#include <QFrame>
#include <QPointer>

class QLabel;
class QPushButton;
class QToolButton;
class QMenu;

namespace robin {

class SiteEditor;

class SiteEditBar : public QFrame {
    Q_OBJECT
public:
    explicit SiteEditBar(QWidget* parent = nullptr);

    void attach(SiteEditor* editor);   // nullptr — panel yashiriladi
    SiteEditor* editor() const { return editor_.data(); }
    QString statusText() const;

signals:
    void closeClicked();

protected:
    void keyPressEvent(QKeyEvent* e) override;

private:
    void refresh();
    void showMessage(const QString& text, bool error);
    void openBlockDialog();
    void fillRulesMenu();
    void fillColorMenu();

    QPointer<SiteEditor> editor_;
    QLabel* site_ = nullptr;
    QLabel* selection_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* save_ = nullptr;
    QToolButton* close_ = nullptr;
    QPushButton* hide_ = nullptr;
    QPushButton* color_ = nullptr;
    QPushButton* highlight_ = nullptr;
    QPushButton* block_ = nullptr;
    QPushButton* parent_ = nullptr;
    QPushButton* undo_ = nullptr;
    QPushButton* rules_ = nullptr;
    QPushButton* reset_ = nullptr;
    QMenu* colorMenu_ = nullptr;
    QMenu* rulesMenu_ = nullptr;
};

} // namespace robin
