// Suggestions — manzil satri va yangi varaq qidiruvi uchun umumiy takliflar ro'yxati.
// Faqat mahalliy ma'lumotlar: ochiq varaqlar, xatcho'plar va tashriflar tarixi.
// Hech narsa tarmoqqa (qidiruv tizimining taklif xizmatiga) yuborilmaydi.
#pragma once

#include <QCompleter>
#include <QList>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

class QLineEdit;
class QStandardItemModel;

namespace robin {

struct Suggestion {
    enum class Kind { Varaq, Xatchop, Tarix, Qidiruv, Manzil };
    Kind kind = Kind::Tarix;
    QString title;
    QString url;
    int tabIndex = -1;   // Kind::Varaq uchun
};

class Suggestions : public QObject {
    Q_OBJECT
public:
    // `edit` ga ulanadi. `maxfiy` bo'lsa tarix va xatcho'plar ishlatiladi, lekin hech narsa yozilmaydi.
    Suggestions(QLineEdit* edit, QObject* parent = nullptr);

    // Ochiq varaqlar ro'yxatini oyna beradi.
    void setTabProvider(std::function<QList<Suggestion>()> f) { tabs_ = std::move(f); }

    static QList<Suggestion> build(const QString& text, const QList<Suggestion>& tabs, int limit = 8);

    void hidePopup();

signals:
    // Enter bosildi yoki taklif tanlandi (bitta harakat — bitta signal).
    void committed(const robin::Suggestion& s);

private:
    void refresh(const QString& text);
    void schedule();
    void commit();

    QLineEdit* edit_;
    QCompleter* completer_;
    QStandardItemModel* model_;
    std::function<QList<Suggestion>()> tabs_;
    QList<Suggestion> current_;
    std::optional<Suggestion> pending_;
    bool scheduled_ = false;
};

} // namespace robin
