#include "LiveDialog.h"

#include "Notice.h"

#include "LiveRules.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLocale>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

namespace robin {

namespace {
const int kIntervals[] = {15, 30, 60, 180, 360, 1440};
}

QString liveIntervalText(int m)
{
    if (m < 60) {
        return QObject::tr("har %1 daqiqada").arg(m);
    }
    if (m == 60) {
        return QObject::tr("har soatda");
    }
    if (m == 1440) {
        return QObject::tr("kuniga bir marta");
    }
    return QObject::tr("har %1 soatda").arg(m / 60);
}

QString liveTimeText(const QDateTime& t)
{
    if (!t.isValid()) {
        return QStringLiteral("—");
    }
    return t.date() == QDate::currentDate() ? t.toString(QStringLiteral("HH:mm"))
                                            : t.toString(QStringLiteral("dd.MM HH:mm"));
}

QString livePreviewText(const LiveItem& item, int maxRows)
{
    if (item.kind != LiveKind::Jadval) {
        return item.value;
    }
    const QJsonArray rows = QJsonDocument::fromJson(item.value.toUtf8()).array();
    QStringList out;
    for (int i = 0; i < rows.size() && i < maxRows; ++i) {
        QStringList cells;
        for (const auto& c : rows[i].toArray()) {
            cells << c.toString();
        }
        out << cells.join(QStringLiteral(" · "));
    }
    if (rows.size() > maxRows) {
        out << QObject::tr("… yana %1 qator").arg(rows.size() - maxRows);
    }
    return out.join(QLatin1Char('\n'));
}

LiveDialog::LiveDialog(const LivePick& pick, QWidget* parent)
    : QDialog(parent), isNew_(true), pick_(pick)
{
    item_ = liveItemFromPick(pick_, false);
    build(true);
}

LiveDialog::LiveDialog(const LiveItem& item, QWidget* parent)
    : QDialog(parent), isNew_(false), item_(item)
{
    build(false);
}

void LiveDialog::build(bool isNew)
{
    setObjectName(QStringLiteral("LiveDialog"));
    setWindowTitle(isNew ? tr("Bosh sahifaga qo'shish") : tr("Jonli qiymatni sozlash"));
    setAttribute(Qt::WA_DeleteOnClose);
    setMinimumWidth(460);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(20, 20, 20, 16);
    v->setSpacing(12);

    auto* form = new QFormLayout();
    form->setSpacing(10);
    name_ = new QLineEdit(item_.title, this);
    name_->setObjectName(QStringLiteral("LiveName"));
    name_->setMaxLength(60);
    form->addRow(tr("Nomi"), name_);

    preview_ = new QLabel(this);
    preview_->setObjectName(QStringLiteral("LivePreview"));
    preview_->setWordWrap(true);
    preview_->setTextFormat(Qt::PlainText);
    preview_->setMaximumWidth(380);
    form->addRow(tr("Hozirgi qiymat"), preview_);

    if (isNew && pick_.inTable) {
        auto* row = new QWidget(this);
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        oneValue_ = new QRadioButton(tr("Faqat shu qiymat"), row);
        wholeTable_ = new QRadioButton(tr("Butun jadval"), row);
        wholeTable_->setObjectName(QStringLiteral("LiveWholeTable"));
        auto* g = new QButtonGroup(row);
        g->addButton(oneValue_);
        g->addButton(wholeTable_);
        (pick_.wholeTable ? wholeTable_ : oneValue_)->setChecked(true);
        if (pick_.wholeTable) {
            oneValue_->setEnabled(false);
        }
        h->addWidget(oneValue_);
        h->addWidget(wholeTable_);
        h->addStretch(1);
        form->addRow(tr("Nimani kuzatish"), row);
        connect(wholeTable_, &QRadioButton::toggled, this, &LiveDialog::updateKind);
    }

    interval_ = new QComboBox(this);
    interval_->setObjectName(QStringLiteral("LiveInterval"));
    for (int m : kIntervals) {
        interval_->addItem(liveIntervalText(m), m);
    }
    const int idx = interval_->findData(live::clampInterval(item_.intervalMin));
    interval_->setCurrentIndex(idx >= 0 ? idx : 2);
    form->addRow(tr("Tekshirish"), interval_);

    notify_ = new QCheckBox(tr("Qiymat o'zgarsa xabar berish"), this);
    notify_->setObjectName(QStringLiteral("LiveNotify"));
    notify_->setChecked(item_.notifyChange);
    form->addRow(QString(), notify_);

    thRow_ = new QWidget(this);
    auto* th = new QHBoxLayout(thRow_);
    th->setContentsMargins(0, 0, 0, 0);
    thOn_ = new QCheckBox(tr("Agar qiymat"), thRow_);
    thOn_->setObjectName(QStringLiteral("LiveThresholdOn"));
    thValue_ = new QDoubleSpinBox(thRow_);
    thValue_->setObjectName(QStringLiteral("LiveThreshold"));
    thValue_->setRange(-1e12, 1e12);
    thValue_->setDecimals(2);
    thValue_->setGroupSeparatorShown(false);
    thDir_ = new QComboBox(thRow_);
    thDir_->setObjectName(QStringLiteral("LiveThresholdDir"));
    thDir_->addItem(tr("dan past bo'lsa"), true);
    thDir_->addItem(tr("dan yuqori bo'lsa"), false);
    th->addWidget(thOn_);
    th->addWidget(thValue_, 1);
    th->addWidget(thDir_);
    thOn_->setChecked(item_.thresholdOn);
    thDir_->setCurrentIndex(item_.thresholdBelow ? 0 : 1);
    // E01: kasr belgisi. «1,299» kabi noaniq qiymatda foydalanuvchi tanlaydi.
    decimal_ = new QComboBox(this);
    decimal_->setObjectName(QStringLiteral("LiveDecimal"));
    decimal_->addItem(tr("Avtomatik"), int(live::DecimalMark::Auto));
    decimal_->addItem(tr("Nuqta — 1,299.50"), int(live::DecimalMark::Point));
    decimal_->addItem(tr("Vergul — 1.299,50"), int(live::DecimalMark::Comma));
    decimal_->setCurrentIndex(decimal_->findData(int(liveDecimalMark(item_))));
    decimalHint_ = new QLabel(this);
    decimalHint_->setObjectName(QStringLiteral("LiveDecimalHint"));
    decimalHint_->setWordWrap(true);
    decimalHint_->setStyleSheet(QStringLiteral("font-size: 12px;"));
    auto* decRow = new QWidget(this);
    auto* decV = new QVBoxLayout(decRow);
    decV->setContentsMargins(0, 0, 0, 0);
    decV->setSpacing(4);
    decV->addWidget(decimal_);
    decV->addWidget(decimalHint_);
    form->addRow(tr("Kasr belgisi"), decRow);
    decimalRow_ = decRow;
    connect(decimal_, &QComboBox::currentIndexChanged, this, [this] {
        setLiveDecimalMark(item_, live::DecimalMark(decimal_->currentData().toInt()));
        updateDecimalHint();
        if (!thOn_->isChecked()) {
            if (const auto n = liveNumber(item_, item_.value)) {
                thValue_->setValue(*n);
            }
        }
    });
    if (item_.thresholdOn) {
        thValue_->setValue(item_.threshold);
    } else if (const auto n = liveNumber(item_, item_.value)) {
        thValue_->setValue(*n);
    }
    auto sync = [this] {
        thValue_->setEnabled(thOn_->isChecked());
        thDir_->setEnabled(thOn_->isChecked());
    };
    connect(thOn_, &QCheckBox::toggled, this, sync);
    sync();
    form->addRow(tr("Chegara"), thRow_);
    v->addLayout(form);

    if (isNew) {
        auto* consent = new QLabel(this);
        consent->setObjectName(QStringLiteral("LiveConsent"));
        consent->setWordWrap(true);
        consent->setText(
            tr("Robin bu sahifani tanlangan oraliqda orqa fonda, oddiy oynadagi kabi (saytdagi kirishingiz va "
               "cookie bilan) ochib, faqat tanlangan joyni o'qiydi. Robin yopiq bo'lsa tekshirilmaydi. "
               "Qiymatlar faqat shu kompyuterda saqlanadi va istalgan payt olib tashlanadi. "
               "Sayt javob bermasa, eski qiymat «eski» deb ko'rsatiladi."));
        consent->setStyleSheet(QStringLiteral("font-size: 13px; opacity: 0.85;"));
        v->addWidget(consent);
    }

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton* ok = bb->button(QDialogButtonBox::Ok);
    ok->setText(isNew ? tr("Bosh sahifaga qo'shish") : tr("Saqlash"));
    ok->setObjectName(QStringLiteral("Primary"));
    bb->button(QDialogButtonBox::Cancel)->setText(tr("Bekor qilish"));
    v->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &LiveDialog::save);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateKind();
    name_->setFocus();
}

void LiveDialog::updateKind()
{
    if (isNew_) {
        const QString keepName = name_->text();
        const bool table = wholeTable_ && wholeTable_->isChecked();
        LiveItem fresh = liveItemFromPick(pick_, table);
        fresh.title = keepName.isEmpty() ? fresh.title : keepName;
        item_ = fresh;
    }
    const bool number = item_.kind == LiveKind::Son;
    if (decimal_) {
        // Yangi tanlovda qayta yaratilgan item_ ga avvalgi kasr tanlovi qaytariladi.
        setLiveDecimalMark(item_, live::DecimalMark(decimal_->currentData().toInt()));
        decimalRow_->setVisible(number);
        updateDecimalHint();
    }
    thRow_->setEnabled(number);
    thRow_->setToolTip(number ? QString() : tr("Chegara faqat son qiymatlar uchun"));
    if (!number) {
        thOn_->setChecked(false);
    }
    QString text = livePreviewText(item_, 4);
    if (text.size() > 300) {
        text = text.left(300) + QStringLiteral("…");
    }
    preview_->setText(text.isEmpty() ? tr("(bo'sh)") : text);
}

void LiveDialog::updateDecimalHint()
{
    const bool unsure = live::DecimalMark(decimal_->currentData().toInt()) == live::DecimalMark::Auto
        && live::ambiguousNumber(item_.value.toStdString());
    if (unsure) {
        decimalHint_->setText(tr("«%1» ming ham, kasr ham bo'lishi mumkin. Kasr belgisini tanlang — "
                                 "tanlanmaguncha chegara xabari berilmaydi.").arg(item_.value.simplified().left(30)));
    } else if (const auto n = liveNumber(item_, item_.value)) {
        decimalHint_->setText(tr("Son sifatida o'qiladi: %1").arg(QLocale::c().toString(*n, 'g', 12)));
    } else {
        decimalHint_->clear();
    }
    decimalHint_->setVisible(!decimalHint_->text().isEmpty());
}

void LiveDialog::save()
{
    item_.title = name_->text().trimmed().isEmpty() ? item_.title : name_->text().trimmed();
    item_.intervalMin = live::clampInterval(interval_->currentData().toInt());
    item_.notifyChange = notify_->isChecked();
    item_.thresholdOn = item_.kind == LiveKind::Son && thOn_->isChecked();
    item_.threshold = thValue_->value();
    item_.thresholdBelow = thDir_->currentData().toBool();
    const QDateTime now = QDateTime::currentDateTime();
    qint64 id = item_.id;
    if (isNew_) {
        item_.nextAt = now.addSecs(qint64(item_.intervalMin) * 60);
        id = LiveStore::instance().add(item_);
        if (id <= 0) {
            // E03: saqlanmasa oyna yopilmaydi — kiritilganlar yo'qolmaydi.
            notice::failed(this, tr("Bosh sahifaga qo'shilmadi."), LiveStore::instance().lastError());
            return;
        }
    } else {
        // Oraliq qisqargan bo'lsa — keyingi tekshiruv ham yaqinlashadi.
        const QDateTime byInterval = (item_.valueAt.isValid() ? item_.valueAt : now).addSecs(qint64(item_.intervalMin) * 60);
        if (!item_.nextAt.isValid() || (item_.failCount == 0 && byInterval < item_.nextAt)) {
            item_.nextAt = byInterval;
        }
        if (!LiveStore::instance().update(item_)) {
            notice::failed(this, tr("O'zgarishlar saqlanmadi."), LiveStore::instance().lastError());
            return;
        }
    }
    if (id > 0) {
        emit saved(id);
    }
    accept();
}

} // namespace robin
