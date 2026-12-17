// LiveCards — yangi varaqdagi «Jonli bosh sahifa» kartalari.
// Har bir karta: nom, oxirgi qiymat, oldingi qiymatdan farq, qachon yangilangani.
// Tekshiruv muvaffaqiyatsiz bo'lsa yoki ma'lumot eskirgan bo'lsa — buni aniq yozadi va
// eski qiymatni «yangi» deb ko'rsatmaydi. Maxfiy oynada kartalar ko'rsatilmaydi.
#pragma once

#include "LiveStore.h"

#include <QFrame>
#include <QUrl>

class QGridLayout;
class QLabel;
class QToolButton;

namespace robin {

class LiveCard : public QFrame {
    Q_OBJECT
public:
    LiveCard(const LiveItem& item, QWidget* parent = nullptr);
    qint64 itemId() const { return item_.id; }
    QString valueText() const;
    QString metaText() const;
    bool isStale() const { return stale_; }
    void showMenu(const QPoint& globalPos);

signals:
    void openUrl(const QUrl& url);

protected:
    void mouseReleaseEvent(QMouseEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;

private:
    LiveItem item_;
    bool stale_ = false;
    QLabel* title_;
    QLabel* value_;
    QLabel* diff_;
    QLabel* meta_;
    QToolButton* more_;
};

class LiveBoard : public QWidget {
    Q_OBJECT
public:
    explicit LiveBoard(QWidget* parent = nullptr);
    QList<LiveCard*> cards() const;

signals:
    void openUrl(const QUrl& url);

private:
    void rebuild();
    QLabel* heading_;
    QWidget* grid_;
    QGridLayout* gridLayout_;
};

// Kartadagi farq matni: «▲ +1 250 (+2,1%)» yoki «Oldin: …».
QString liveDiffText(const LiveItem& item);
// Ma'lumot eskirganmi: oxirgi muvaffaqiyatli qiymat 2 oraliqdan (kamida 1 soatdan) eski.
bool liveIsStale(const LiveItem& item, const QDateTime& now);

} // namespace robin
