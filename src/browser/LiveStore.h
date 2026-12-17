// LiveStore — «Jonli bosh sahifa» qiymatlari (robin.sqlite → live_items, Storage migratsiyasi 2).
// Har bir yozuv: qaysi sahifa, sahifaning qaysi joyi (selector), oxirgi va oldingi qiymat,
// qachon olingani, holati (xato bo'lsa — sababi) va foydalanuvchi tanlagan tekshiruv oralig'i.
// Qiymat faqat muvaffaqiyatli tekshiruvda yangilanadi: xatoda eski qiymat «eski» deb qoladi.
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

#include <optional>

namespace robin {

enum class LiveKind { Matn = 0, Son = 1, Jadval = 2 };
enum class LiveStatus { Kutilmoqda = 0, Ok = 1, Xato = 2 };

struct LiveItem {
    qint64 id = 0;
    QString title;
    QString url;
    QString selector;          // JSON: {path, tag, label, table}
    LiveKind kind = LiveKind::Matn;
    QString value;             // Jadval uchun — JSON massiv (qatorlar)
    QString prevValue;
    QDateTime valueAt;         // oxirgi muvaffaqiyatli tekshiruv
    QDateTime changedAt;       // qiymat oxirgi marta o'zgargan payt
    QDateTime checkedAt;       // oxirgi urinish (muvaffaqiyatli yoki yo'q)
    QDateTime nextAt;
    LiveStatus status = LiveStatus::Kutilmoqda;
    QString error;
    int failCount = 0;
    int intervalMin = 60;
    bool notifyChange = false;
    bool thresholdOn = false;
    double threshold = 0;
    bool thresholdBelow = true;
    int pos = 0;
    QDateTime created;
};

class LiveStore : public QObject {
    Q_OBJECT
public:
    static LiveStore& instance();

    QList<LiveItem> items() const;             // pos bo'yicha
    std::optional<LiveItem> item(qint64 id) const;
    qint64 add(LiveItem item);                 // oxiriga qo'shiladi; qaytadi: id (0 — xato)
    bool update(const LiveItem& item);
    void remove(qint64 id);
    QList<qint64> due(const QDateTime& now) const;   // tekshirish vaqti kelganlar
    int count() const;
    void clear();

signals:
    void changed();

private:
    LiveStore() = default;
};

} // namespace robin
