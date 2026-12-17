#include "DictDialog.h"

#include "DictRules.h"

#include <QButtonGroup>
#include <algorithm>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QUrl>
#include <QVBoxLayout>

namespace robin {

namespace {

QLabel* caption(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("SectionLabel"));
    return l;
}

} // namespace

DictDialog::DictDialog(const DictEntry& entry, QWidget* parent) : QDialog(parent), base_(entry)
{
    const bool editing = entry.id != 0;
    setWindowTitle(editing ? tr("Lug'atdagi so'z") : tr("Lug'atga qo'shish"));
    setMinimumWidth(460);
    auto* v = new QVBoxLayout(this);
    v->setSpacing(8);

    if (editing) {
        auto* had = new QLabel(tr("Bu so'z lug'atingizda bor — o'zgartirib saqlashingiz mumkin."), this);
        had->setObjectName(QStringLiteral("Muted"));
        had->setWordWrap(true);
        v->addWidget(had);
    }

    v->addWidget(caption(tr("SO'Z YOKI IBORA"), this));
    word_ = new QLineEdit(entry.word, this);
    word_->setObjectName(QStringLiteral("DictWord"));
    word_->setAccessibleName(tr("So'z yoki ibora"));
    word_->setMaxLength(int(dict::kMaxWordChars) + 20);
    v->addWidget(word_);
    wordError_ = new QLabel(this);
    wordError_->setObjectName(QStringLiteral("EditStatus"));
    wordError_->setProperty("error", true);
    wordError_->setWordWrap(true);
    wordError_->hide();
    v->addWidget(wordError_);

    v->addWidget(caption(tr("IZOH (O'ZINGIZ YOZASIZ)"), this));
    note_ = new QPlainTextEdit(entry.note, this);
    note_->setObjectName(QStringLiteral("DictNote"));
    note_->setAccessibleName(tr("Izoh"));
    note_->setPlaceholderText(tr("Ma'nosi, misol yoki eslatma — o'zingizga tushunarli qilib"));
    note_->setTabChangesFocus(true);
    note_->setFixedHeight(84);
    v->addWidget(note_);
    noteCounter_ = new QLabel(this);
    noteCounter_->setObjectName(QStringLiteral("Muted"));
    noteCounter_->setAlignment(Qt::AlignRight);
    v->addWidget(noteCounter_);

    v->addWidget(caption(tr("DARAJA"), this));
    auto* lr = new QHBoxLayout();
    level_ = new QButtonGroup(this);
    for (int i = 0; i < 3; ++i) {
        auto* r = new QRadioButton(DictionaryStore::levelName(i), this);
        r->setObjectName(QStringLiteral("DictLevel%1").arg(i));
        level_->addButton(r, i);
        lr->addWidget(r);
    }
    lr->addStretch(1);
    level_->button(std::clamp(entry.level, 0, 2))->setChecked(true);
    v->addLayout(lr);

    v->addWidget(caption(tr("UCHRAGAN GAP"), this));
    context_ = new QPlainTextEdit(entry.context, this);
    context_->setObjectName(QStringLiteral("DictContext"));
    context_->setAccessibleName(tr("So'z uchragan gap"));
    context_->setPlaceholderText(tr("Gap yo'q — xohlasangiz o'zingiz misol yozing"));
    context_->setTabChangesFocus(true);
    context_->setFixedHeight(64);
    v->addWidget(context_);

    QStringList meta;
    if (!entry.source.isEmpty()) {
        meta << tr("Manba: %1").arg(QUrl(entry.source).host());
    }
    if (!entry.lang.isEmpty()) {
        meta << tr("sahifa tili: %1").arg(entry.lang);
    }
    meta << tr("hammasi shu kompyuterda saqlanadi");
    auto* metaL = new QLabel(meta.join(QStringLiteral(" · ")), this);
    metaL->setObjectName(QStringLiteral("Muted"));
    metaL->setWordWrap(true);
    v->addWidget(metaL);

    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("EditStatus"));
    status_->setProperty("error", true);
    status_->setWordWrap(true);
    status_->hide();
    v->addWidget(status_);

    auto* bb = new QDialogButtonBox(this);
    ok_ = new QPushButton(editing ? tr("Saqlash") : tr("Qo'shish"), this);
    ok_->setObjectName(QStringLiteral("Primary"));
    ok_->setDefault(true);
    bb->addButton(ok_, QDialogButtonBox::AcceptRole);
    bb->addButton(tr("Bekor qilish"), QDialogButtonBox::RejectRole);
    v->addWidget(bb);

    connect(bb, &QDialogButtonBox::accepted, this, &DictDialog::trySave);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(word_, &QLineEdit::textChanged, this, &DictDialog::updateState);
    connect(note_, &QPlainTextEdit::textChanged, this, &DictDialog::updateState);
    updateState();
    (editing ? static_cast<QWidget*>(note_) : static_cast<QWidget*>(note_))->setFocus();
}

DictEntry DictDialog::entry() const
{
    DictEntry e = base_;
    e.id = savedId_ != 0 ? savedId_ : base_.id;
    e.word = DictionaryStore::cleanWord(word_->text());
    e.note = note_->toPlainText();
    e.context = context_->toPlainText();
    e.level = level_->checkedId();
    return e;
}

void DictDialog::updateState()
{
    const QString word = DictionaryStore::cleanWord(word_->text());
    const QString problem = word_->text().trimmed().isEmpty() ? QString() : DictionaryStore::wordProblem(word);
    wordError_->setText(problem);
    wordError_->setVisible(!problem.isEmpty());
    const int n = int(dict::charCount(note_->toPlainText().toStdString()));
    noteCounter_->setText(tr("%1 / %2 belgi").arg(n).arg(dict::kMaxNoteChars));
    const bool noteOk = n <= int(dict::kMaxNoteChars);
    noteCounter_->setProperty("error", !noteOk);
    ok_->setEnabled(!word.isEmpty() && problem.isEmpty() && noteOk);
    status_->hide();
    adjustSize();
}

void DictDialog::trySave()
{
    QString error;
    DictEntry e = entry();
    // Tahrirda so'z o'zgarib, boshqa mavjud so'zga to'g'ri kelsa — DictionaryStore rad etadi.
    // Yangi so'z kiritilganda u lug'atda bor bo'lsa — o'sha yozuv yangilanadi (takror yaratilmaydi).
    const qint64 id = DictionaryStore::instance().save(e, &error);
    if (id == 0) {
        status_->setText(error);
        status_->show();
        return;
    }
    savedId_ = id;
    accept();
}

DictImportDialog::DictImportDialog(const DictImport& imp, const QString& fileName, QWidget* parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("DictImportDialog"));
    setWindowTitle(tr("Lug'atni import qilish"));
    setMinimumWidth(520);
    auto* v = new QVBoxLayout(this);
    v->setSpacing(10);
    auto* head = new QLabel(this);
    head->setObjectName(QStringLiteral("DictImportHead"));
    head->setWordWrap(true);
    auto* sub = new QLabel(this);
    sub->setObjectName(QStringLiteral("Muted"));
    sub->setWordWrap(true);
    v->addWidget(head);
    v->addWidget(sub);
    auto* list = new QListWidget(this);
    list->setObjectName(QStringLiteral("DictImportList"));
    list->setAccessibleName(tr("Qo'shiladigan so'zlar"));
    list->setWordWrap(true);
    if (!imp.fatal.isEmpty()) {
        head->setText(tr("«%1» faylini o'qib bo'lmadi.").arg(fileName));
        sub->setText(imp.fatal);
    } else {
        head->setText(tr("«%1»: %2 ta yangi so'z qo'shiladi.").arg(fileName).arg(imp.entries.size()));
        QString s = tr("Lug'atda bor so'zlar o'zgartirilmaydi");
        if (imp.existing > 0) {
            s += tr(" (%1 ta shunday so'z o'tkazib yuboriladi)").arg(imp.existing);
        }
        s += QStringLiteral(". ") + tr("Fayldagi formulalar ishga tushirilmaydi — hammasi oddiy matn sifatida olinadi.");
        sub->setText(s);
        const int show = std::min<int>(imp.entries.size(), 300);
        for (int i = 0; i < show; ++i) {
            const DictEntry& e = imp.entries.at(i);
            QString line = e.word + QStringLiteral(" — ") + DictionaryStore::levelName(e.level);
            if (!e.note.isEmpty()) {
                line += QStringLiteral(" — ") + e.note.left(80);
            }
            auto* it = new QListWidgetItem(line, list);
            it->setFlags(Qt::ItemIsEnabled);
        }
        if (imp.entries.size() > show) {
            auto* it = new QListWidgetItem(tr("…yana %1 ta").arg(imp.entries.size() - show), list);
            it->setFlags(Qt::ItemIsEnabled);
        }
    }
    // Ro'yxat balandligi qatorlar soniga mos: bitta so'z uchun katta bo'sh joy qolmaydi.
    auto fitRows = [](QListWidget* lw, int maxRows) {
        const int rows = std::min(lw->count(), maxRows);
        int h = 2 * lw->frameWidth() + 6;
        for (int i = 0; i < rows; ++i) {
            h += std::max(lw->sizeHintForRow(i), lw->fontMetrics().height() + 10);
        }
        lw->setFixedHeight(h);
    };
    if (list->count() == 0) {
        list->hide();
    } else {
        fitRows(list, 8);
    }
    v->addWidget(list);
    if (!imp.errors.isEmpty()) {
        auto* errHead = new QLabel(tr("Qabul qilinmadi (%1):").arg(imp.errors.size()), this);
        errHead->setObjectName(QStringLiteral("SectionLabel"));
        v->addWidget(errHead);
        auto* errs = new QListWidget(this);
        errs->setObjectName(QStringLiteral("DictImportErrors"));
        errs->setAccessibleName(tr("Qabul qilinmagan qatorlar"));
        errs->setWordWrap(true);
        for (const QString& e : imp.errors) {
            auto* it = new QListWidgetItem(e, errs);
            it->setFlags(Qt::ItemIsEnabled);
        }
        fitRows(errs, 4);
        v->addWidget(errs);
    }
    auto* bb = new QDialogButtonBox(this);
    auto* ok = new QPushButton(tr("Qo'shish"), this);
    ok->setObjectName(QStringLiteral("Primary"));
    bb->addButton(ok, QDialogButtonBox::AcceptRole);
    ok->setEnabled(imp.usable());
    ok->setDefault(imp.usable());
    QPushButton* cancel = bb->addButton(tr("Bekor qilish"), QDialogButtonBox::RejectRole);
    if (!imp.usable()) {
        cancel->setDefault(true);
    }
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
}

} // namespace robin
