// CommandPalette — Ctrl+K: ochiq varaqlar, keyin xatcho'plar, keyin amallar.
// Enter ochiq saytga o'tadi (yangi varaq ochmaydi), strelkalar bilan yuriladi,
// Esc yopadi va fokusni oldingi joyiga qaytaradi.
#pragma once

#include <QFrame>
#include <QIcon>
#include <QPointer>

#include <functional>

class QLineEdit;
class QListWidget;

namespace robin {

struct PaletteItem {
    enum class Kind { Varaq, Xatchop, Amal };
    Kind kind = Kind::Amal;
    QString title;
    QString subtitle;     // manzil yoki tugmalar birikmasi
    QIcon icon;
    std::function<void()> run;
};

class CommandPalette : public QFrame {
    Q_OBJECT
public:
    explicit CommandPalette(QWidget* parent = nullptr);

    // Har ochilganda manba qayta so'raladi (varaqlar o'zgargan bo'lishi mumkin).
    void setSource(std::function<QList<PaletteItem>()> f) { source_ = std::move(f); }
    void open();
    void close();
    void reposition();

    // Sinovlar uchun: joriy filtrlangan ro'yxat.
    // Bo'sh so'rovda ko'rsatiladigan varaqlar soni (qolganlari nomi bilan qidiriladi).
    static constexpr int kEmptyTabLimit = 8;
    static QList<PaletteItem> filter(const QList<PaletteItem>& all, const QString& text, int* hiddenTabs = nullptr);

protected:
    bool eventFilter(QObject* obj, QEvent* e) override;

private:
    void refresh();
    void runCurrent();

    QLineEdit* edit_;
    QListWidget* list_;
    std::function<QList<PaletteItem>()> source_;
    QList<PaletteItem> all_;
    QList<PaletteItem> shown_;
    QPointer<QWidget> previousFocus_;
};

} // namespace robin
