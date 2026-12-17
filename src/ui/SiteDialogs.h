// «Saytni moslash» oynalari: blok qo'shish va import (oldindan ko'rish bilan).
#pragma once

#include "SiteStyleStore.h"

#include <QDialog>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace robin {

// Xavfsiz blok: eslatma, sarlavha yoki ajratgich. Matn oddiy matn sifatida qo'yiladi (HTML emas).
class BlockDialog : public QDialog {
    Q_OBJECT
public:
    explicit BlockDialog(const QString& targetLabel, QWidget* parent = nullptr);
    QString kind() const;      // note | heading | divider
    QString text() const;
    bool before() const;

private:
    void updateState();
    QButtonGroup* kinds_ = nullptr;
    QPlainTextEdit* text_ = nullptr;
    QLabel* counter_ = nullptr;
    QComboBox* position_ = nullptr;
    QComboBox* templates_ = nullptr;
    QCheckBox* saveTemplate_ = nullptr;
    QPushButton* ok_ = nullptr;
};

// Import faylini ko'rsatadi: qaysi saytlarga nima qo'llanadi, nima tashlab yuborildi va nega.
class SiteImportDialog : public QDialog {
    Q_OBJECT
public:
    SiteImportDialog(const SiteImport& imp, const QString& fileName, QWidget* parent = nullptr);
};

} // namespace robin
