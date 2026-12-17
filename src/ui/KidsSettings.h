// KidsSettings — Sozlamalar panelidagi «BOLALAR BO'LIMI» qismi (kattalar uchun).
// Bo'limni ochish tugmasi, ruxsat etilgan saytlar ro'yxati, kunlik vaqt va oxirgi ochilgan sahifalar.
#pragma once

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;

namespace robin {

class KidsSettings : public QWidget {
    Q_OBJECT
public:
    explicit KidsSettings(QWidget* parent = nullptr);

signals:
    void message(const QString& text);

protected:
    void showEvent(QShowEvent* e) override;

private:
    void fillSites();
    void fillHistory();
    void fillUsage();

    QListWidget* sites_ = nullptr;
    QLineEdit* input_ = nullptr;
    QComboBox* limit_ = nullptr;
    QLabel* usage_ = nullptr;
    QListWidget* history_ = nullptr;
    QLabel* historyCount_ = nullptr;
    QLabel* historyNote_ = nullptr;
};

} // namespace robin
