#include "SiteDialogs.h"

#include "SiteRules.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

namespace robin {

// ------------------------------------------------------------------ BlockDialog

BlockDialog::BlockDialog(const QString& targetLabel, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Blok qo'shish"));
    setMinimumWidth(440);
    auto* v = new QVBoxLayout(this);
    v->setSpacing(10);

    auto* target = new QLabel(tr("Joyi: %1").arg(targetLabel), this);
    target->setObjectName(QStringLiteral("Muted"));
    target->setWordWrap(true);
    v->addWidget(target);

    auto* kindRow = new QHBoxLayout();
    kinds_ = new QButtonGroup(this);
    const QPair<QString, QString> kinds[] = {
        {QStringLiteral("note"), tr("Eslatma")},
        {QStringLiteral("heading"), tr("Sarlavha")},
        {QStringLiteral("divider"), tr("Ajratgich chiziq")},
    };
    int id = 0;
    for (const auto& k : kinds) {
        auto* r = new QRadioButton(k.second, this);
        r->setProperty("kind", k.first);
        kinds_->addButton(r, id++);
        kindRow->addWidget(r);
    }
    kindRow->addStretch(1);
    kinds_->button(0)->setChecked(true);
    v->addLayout(kindRow);

    templates_ = new QComboBox(this);
    templates_->setAccessibleName(tr("Shablon"));
    templates_->addItem(tr("Shablondan tanlash…"));
    for (const SiteTemplate& t : SiteStyleStore::instance().templates()) {
        QString shown = t.text;
        if (shown.size() > 60) {
            shown = shown.left(58) + QStringLiteral("…");
        }
        templates_->addItem((t.kind == QLatin1String("heading") ? tr("Sarlavha: ") : tr("Eslatma: ")) + shown,
                            QStringList{t.kind, t.text});
    }
    templates_->setEnabled(templates_->count() > 1);
    templates_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    templates_->setMinimumContentsLength(20);
    v->addWidget(templates_);

    text_ = new QPlainTextEdit(this);
    text_->setAccessibleName(tr("Blok matni"));
    text_->setPlaceholderText(tr("Masalan: «Bu bo'limni dars paytida o'qimayman»"));
    text_->setTabChangesFocus(true);
    text_->setFixedHeight(96);
    v->addWidget(text_);
    counter_ = new QLabel(this);
    counter_->setObjectName(QStringLiteral("Muted"));
    counter_->setAlignment(Qt::AlignRight);
    v->addWidget(counter_);

    auto* posRow = new QHBoxLayout();
    posRow->addWidget(new QLabel(tr("Joylashuv:"), this));
    position_ = new QComboBox(this);
    position_->setAccessibleName(tr("Joylashuv"));
    position_->addItem(tr("Tanlangan elementdan keyin"));
    position_->addItem(tr("Tanlangan elementdan oldin"));
    posRow->addWidget(position_, 1);
    v->addLayout(posRow);

    saveTemplate_ = new QCheckBox(tr("Shablon sifatida ham saqlash (boshqa saytlarda ishlatish uchun)"), this);
    v->addWidget(saveTemplate_);

    auto* note = new QLabel(tr("Blok faqat oddiy matn bo'ladi — havola, rasm yoki skript qo'yilmaydi. Uni faqat siz ko'rasiz."), this);
    note->setObjectName(QStringLiteral("Muted"));
    note->setWordWrap(true);
    v->addWidget(note);

    auto* bb = new QDialogButtonBox(this);
    ok_ = new QPushButton(tr("Qo'shish"), this);
    ok_->setObjectName(QStringLiteral("Primary"));   // nom qo'shishdan oldin — uslub to'g'ri qo'llansin
    ok_->setDefault(true);
    bb->addButton(ok_, QDialogButtonBox::AcceptRole);
    bb->addButton(tr("Bekor qilish"), QDialogButtonBox::RejectRole);
    v->addWidget(bb);

    connect(bb, &QDialogButtonBox::accepted, this, [this] {
        if (saveTemplate_->isChecked() && saveTemplate_->isEnabled()) {
            SiteStyleStore::instance().addTemplate(kind(), text());
        }
        accept();
    });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(kinds_, &QButtonGroup::idClicked, this, &BlockDialog::updateState);
    connect(text_, &QPlainTextEdit::textChanged, this, &BlockDialog::updateState);
    connect(templates_, &QComboBox::activated, this, [this](int i) {
        const QStringList d = templates_->itemData(i).toStringList();
        if (d.size() == 2) {
            kinds_->button(d[0] == QLatin1String("heading") ? 1 : 0)->setChecked(true);
            text_->setPlainText(d[1]);
            updateState();
        }
    });
    updateState();
    text_->setFocus();
}

QString BlockDialog::kind() const
{
    return kinds_->checkedButton()->property("kind").toString();
}

QString BlockDialog::text() const
{
    return kind() == QLatin1String("divider")
               ? QString()
               : QString::fromStdString(site::cleanText(text_->toPlainText().toStdString(), site::kMaxTextChars));
}

bool BlockDialog::before() const
{
    return position_->currentIndex() == 1;
}

void BlockDialog::updateState()
{
    const bool divider = kind() == QLatin1String("divider");
    text_->setEnabled(!divider);
    saveTemplate_->setEnabled(!divider);
    const int n = int(text_->toPlainText().simplified().size());
    const int max = int(site::kMaxTextChars);
    counter_->setText(divider ? tr("Ajratgichda matn bo'lmaydi") : tr("%1 / %2 belgi").arg(std::min(n, max)).arg(max));
    if (n > max && !divider) {
        counter_->setText(tr("%1 / %2 belgi — ortig'i qisqartiriladi").arg(n).arg(max));
    }
    ok_->setEnabled(divider || !text().isEmpty());
}

// ------------------------------------------------------------------ SiteImportDialog

SiteImportDialog::SiteImportDialog(const SiteImport& imp, const QString& fileName, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Sayt sozlamalarini import qilish"));
    setMinimumSize(520, 420);
    auto* v = new QVBoxLayout(this);
    v->setSpacing(10);

    auto* head = new QLabel(this);
    head->setWordWrap(true);
    auto* sub = new QLabel(this);
    sub->setObjectName(QStringLiteral("Muted"));
    sub->setWordWrap(true);
    v->addWidget(head);
    v->addWidget(sub);

    auto* list = new QListWidget(this);
    list->setAccessibleName(tr("Import qilinadigan qoidalar"));
    list->setWordWrap(true);
    list->setTextElideMode(Qt::ElideRight);

    if (!imp.fatal.isEmpty()) {
        head->setText(tr("«%1» faylini o'qib bo'lmadi.").arg(fileName));
        sub->setText(imp.fatal);
    } else {
        head->setText(tr("«%1»: %2 ta sayt, %3 ta qoida, %4 ta shablon.")
                          .arg(fileName)
                          .arg(imp.sites.size())
                          .arg(imp.ruleCount())
                          .arg(imp.templates.size()));
        sub->setText(tr("Qoidalar mavjudlariga qo'shiladi, takrorlari tashlanadi. Fayldagi hech qanday skript ishga "
                        "tushirilmaydi — faqat yashirish, rang, ajratish va matnli bloklar qabul qilinadi."));
        for (const auto& s : imp.sites) {
            auto* h = new QListWidgetItem(tr("%1 — %2 ta qoida").arg(s.first).arg(s.second.size()), list);
            QFont f = h->font();
            f.setBold(true);
            h->setFont(f);
            h->setFlags(Qt::ItemIsEnabled);
            for (const SiteRule& r : s.second) {
                auto* it = new QListWidgetItem(QStringLiteral("    ") + r.describe(), list);
                it->setFlags(Qt::ItemIsEnabled);
            }
        }
        for (const SiteTemplate& t : imp.templates) {
            auto* it = new QListWidgetItem(tr("Shablon: %1").arg(t.text.left(80)), list);
            it->setFlags(Qt::ItemIsEnabled);
        }
    }
    v->addWidget(list, 1);

    if (!imp.errors.isEmpty()) {
        auto* errHead = new QLabel(tr("Qabul qilinmadi (%1):").arg(imp.errors.size()), this);
        errHead->setObjectName(QStringLiteral("SectionLabel"));
        v->addWidget(errHead);
        auto* errs = new QListWidget(this);
        errs->setAccessibleName(tr("Qabul qilinmagan qismlar"));
        errs->setWordWrap(true);
        errs->setMaximumHeight(110);
        for (const QString& e : imp.errors) {
            auto* it = new QListWidgetItem(e, errs);
            it->setFlags(Qt::ItemIsEnabled);
        }
        v->addWidget(errs);
    }

    auto* bb = new QDialogButtonBox(this);
    auto* ok = new QPushButton(tr("Qo'llash"), this);
    ok->setObjectName(QStringLiteral("Primary"));
    bb->addButton(ok, QDialogButtonBox::AcceptRole);
    ok->setEnabled(imp.usable());
    QPushButton* cancel = bb->addButton(tr("Bekor qilish"), QDialogButtonBox::RejectRole);
    if (!imp.usable()) {
        cancel->setDefault(true);
    }
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
}

} // namespace robin
