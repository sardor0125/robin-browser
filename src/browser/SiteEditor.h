// SiteEditor — «Saytni moslash» tahrir rejimi (bitta varaq uchun).
//
// Foydalanuvchi sahifadan element tanlaydi va unga amal qo'llaydi: yashirish, rang, ajratish yoki
// xavfsiz blok (eslatma, sarlavha, ajratgich) qo'shish. Har o'zgarish darhol sahifada ko'rinadi
// (oldindan ko'rish), lekin «Saqlash» bosilmaguncha bazaga yozilmaydi. Saqlanmay yopilsa — sahifa
// saqlangan holiga qaytadi. Kirish, parol, to'lov, rozilik, ruxsat oynalari va sahifani to'sib turgan
// qatlamlar tanlansa — amal rad etiladi va sababi aytiladi.
#pragma once

#include "SiteStyleStore.h"

#include <QObject>
#include <QPointer>
#include <QUrl>

class QTimer;

namespace robin {

class BrowserTab;

class SiteEditor : public QObject {
    Q_OBJECT
public:
    explicit SiteEditor(BrowserTab* tab, QObject* parent = nullptr);
    ~SiteEditor() override;

    // Tahrirlash mumkin bo'lmasa — sabab (foydalanuvchiga ko'rsatiladi), aks holda bo'sh.
    static QString refusal(const QUrl& url, bool privateWindow);

    void start();
    BrowserTab* tab() const;
    QString domain() const { return domain_; }

    bool hasSelection() const { return !selPath_.isEmpty() && selReason_.isEmpty(); }
    QString selectionLabel() const { return selLabel_; }
    QString selectionReason() const { return selReason_; }
    // G05: sahifada tanlanganga aynan o'xshash (shu teg, shu tavsif) yana nechta blok bor.
    int selectionSimilar() const { return selSimilar_; }
    QList<SiteRule> draft() const { return draft_; }
    bool dirty() const { return draft_ != saved_; }
    bool canUndo() const { return !undo_.isEmpty(); }

    void hideSelected();
    void colorSelected(const QString& fg, const QString& bg);   // bo'sh — o'zgartirilmaydi
    void highlightSelected();                                    // qayta bosilsa — olib tashlanadi
    void addBlock(const QString& kind, const QString& text, bool before);
    void selectParent();
    void removeRule(int index);
    void undo();
    void resetSite();     // barcha qoidalarni olib tashlash (saqlanmaguncha — faqat ko'rinishda)
    void save();
    void close();         // saqlanmagan o'zgarishlar bekor qilinadi

signals:
    void selectionChanged();
    void draftChanged();
    void message(const QString& text, bool error);
    void closeRequested();   // foydalanuvchi sahifada Esc bosdi
    void finished();

private:
    void poll();
    void preview();
    bool requireSelection();
    bool commit(const QList<SiteRule>& next, const QString& done);
    void stop(bool revert);

    QPointer<BrowserTab> tab_;
    QUrl url_;
    QString domain_;
    QTimer* timer_ = nullptr;
    bool active_ = false;
    QString selPath_, selLabel_, selReason_;
    int selSimilar_ = 0;
    QList<SiteRule> saved_, draft_;
    QList<QList<SiteRule>> undo_;
};

} // namespace robin
