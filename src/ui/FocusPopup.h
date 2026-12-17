// FocusPopup — Robin Focus oynachasi: shu sayt uchun yoqish/o'chirish,
// alohida variantlar (masalan YouTube: tavsiyalar, Shorts, izohlar),
// har variant bo'yicha shu sahifada haqiqatan topilgan bloklar soni
// va «Asliga qaytarish». Qoida bo'lmagan sahifada ochiqchasiga aytiladi
// va Robin Focus ishlaydigan saytlar ko'rsatiladi.
#pragma once

#include <QFrame>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QUrl>
#include <QWebEnginePage>

class QLabel;
class QVBoxLayout;


namespace robin {

class FocusController;
struct FocusSite;
class ToggleSwitch;

class FocusPopup : public QFrame {
    Q_OBJECT
public:
    FocusPopup(FocusController* fc, const QUrl& url, QWidget* parent = nullptr, QWebEnginePage* page = nullptr);
    void popupUnder(QWidget* anchor);

signals:
    // «Barcha saytlar» — Sozlamalardagi Robin Focus bo'limini ochish.
    void openSettingsRequested();
    // Qoidasiz saytda: «Saytni moslash» rejimini boshlash.
    void siteEditRequested();

private:
    struct OptionRow {
        QString key;
        QWidget* row = nullptr;
        ToggleSwitch* toggle = nullptr;
        QLabel* count = nullptr;
    };

    void buildUnsupported();
    void buildSite(const FocusSite& site);
    void refresh();
    void fitHeight();
    void recount();

    FocusController* fc_;
    QUrl url_;
    QPointer<QWebEnginePage> page_;
    QVBoxLayout* lay_;
    QString siteId_;
    ToggleSwitch* siteToggle_ = nullptr;
    QLabel* status_ = nullptr;
    QList<OptionRow> rows_;
    QHash<QString, int> counts_;
    bool counted_ = false;
};

} // namespace robin
