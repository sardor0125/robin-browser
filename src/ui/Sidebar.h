// Sidebar — chap yon panel: logotip, «+ Yangi varaq», varaqlar ro'yxati va
// pastdagi Tarix / Xatcho'plar / Yuklamalar / Sozlamalar tugmalari.
// Yig'ilgan holatda (56 px) faqat ikonkalar qoladi, nomlar tooltipda.
#pragma once

#include <QIcon>
#include <QList>
#include <QPointer>
#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;
class QScrollArea;
class QPropertyAnimation;
class QVariantAnimation;
class QTimer;

namespace robin {

struct TabRow {
    QString title;
    QString url;
    QIcon icon;
    bool loading = false;
    bool audible = false;
    bool muted = false;
    bool pinned = false;
    bool dormant = false;
    QString group;
};

// Varaqlar ro'yxati: o'zi chiziladi, sichqoncha bilan surish mumkin.
class TabList : public QWidget {
    Q_OBJECT
public:
    explicit TabList(QWidget* parent = nullptr);

    // Guruh rangi: nomdan barqaror tanlanadi (har ishga tushishda bir xil), 6 ta rangdan biri.
    static QColor groupColor(const QString& group);

    void setRows(const QList<TabRow>& rows, int current);
    void setCollapsed(bool on);
    int rowCount() const { return rows_.size(); }
    QRect rowRect(int i) const;
    int rowAt(const QPoint& p) const;
    QSize sizeHint() const override;
    int focusedRow() const { return focusRow_; }

signals:
    void activated(int index);
    void focusRowChanged(int index);   // klaviatura fokusi boshqa qatorga o'tdi (ko'rinadigan qilish uchun)
    void closeRequested(int index);
    void moveRequested(int from, int to);
    void contextMenuRequested(int index, const QPoint& globalPos);
    void muteToggled(int index);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    bool event(QEvent* e) override;
    void focusInEvent(QFocusEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    QRect closeRect(int i) const;
    QRect audioRect(int i) const;
    int rowHeight() const;
    void moveFocus(int row);         // fokusni qatorga o'tkazadi, ko'rinadigan qiladi, ekran o'quvchiga aytadi
    void announceFocus();

    QList<TabRow> rows_;
    int current_ = -1;
    int hover_ = -1;
    int focusRow_ = -1;
    bool collapsed_ = false;
    int pressRow_ = -1;
    QPoint pressPos_;
    bool dragging_ = false;
    int dragTarget_ = -1;
    QTimer* spinner_;
    qreal spin_ = 0;
};

class Sidebar : public QWidget {
    Q_OBJECT
public:
    explicit Sidebar(bool maxfiy, QWidget* parent = nullptr);

    TabList* tabs() const { return list_; }
    bool isCollapsed() const { return collapsed_; }
    void setCollapsed(bool on, bool animate = true);
    void setActivePanel(const QString& panel);   // "" — hech qaysi
    void ensureVisible(int index);

    static constexpr int kKeng = 240;
    static constexpr int kTor = 56;

signals:
    void newTabRequested();
    void panelRequested(const QString& panel);   // history / bookmarks / downloads / settings
    void collapsedChanged(bool collapsed);

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void restyle();
    void applyCollapsedLayout();

    bool maxfiy_;
    bool collapsed_ = false;
    QLabel* logo_;
    QLabel* name_;
    QLabel* badge_ = nullptr;
    QToolButton* collapse_;
    QPushButton* newTab_;
    QScrollArea* scroll_;
    TabList* list_;
    QWidget* divider_;
    QList<QPair<QString, QPushButton*>> nav_;
    QPropertyAnimation* anim_ = nullptr;
};

} // namespace robin
