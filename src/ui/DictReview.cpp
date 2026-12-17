#include "DictReview.h"

#include "Theme.h"

#include <QHBoxLayout>
#include <QStyle>
#include <algorithm>
#include <QKeyEvent>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace robin {

namespace {

constexpr int kQueue = 20;

// Gapda so'zni qalin qilib ko'rsatish (HTML qochirilgan).
QString contextHtml(const QString& context, const QString& word)
{
    const qsizetype i = context.indexOf(word, 0, Qt::CaseInsensitive);
    if (i < 0 || word.isEmpty()) {
        return context.toHtmlEscaped();
    }
    return context.left(i).toHtmlEscaped() + QStringLiteral("<b>") + context.mid(i, word.size()).toHtmlEscaped()
           + QStringLiteral("</b>") + context.mid(i + word.size()).toHtmlEscaped();
}

} // namespace

DictReviewDialog::DictReviewDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Takrorlash"));
    setObjectName(QStringLiteral("DictReviewDialog"));
    setMinimumWidth(500);
    setFocusPolicy(Qt::StrongFocus);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(22, 18, 22, 18);
    v->setSpacing(12);

    // --- Sarlavha va jarayon
    auto* top = new QHBoxLayout();
    auto* title = new QLabel(tr("Takrorlash"), this);
    title->setObjectName(QStringLiteral("ReviewTitle"));
    title->setFont(Theme::instance().uiFont(17, QFont::DemiBold));
    counter_ = new QLabel(this);
    counter_->setObjectName(QStringLiteral("ReviewCounter"));
    top->addWidget(title, 1);
    top->addWidget(counter_);
    v->addLayout(top);
    progress_ = new QProgressBar(this);
    progress_->setObjectName(QStringLiteral("ReviewProgress"));
    progress_->setTextVisible(false);
    progress_->setFixedHeight(5);
    v->addWidget(progress_);

    stack_ = new QStackedWidget(this);
    v->addWidget(stack_, 1);

    // --- Kartochka
    auto* cardPage = new QWidget(stack_);
    auto* cp = new QVBoxLayout(cardPage);
    cp->setContentsMargins(0, 4, 0, 0);
    cp->setSpacing(12);
    auto* card = new QFrame(cardPage);
    card->setObjectName(QStringLiteral("ReviewCard"));
    card->setAttribute(Qt::WA_StyledBackground);
    card->setMinimumHeight(230);
    auto* c = new QVBoxLayout(card);
    c->setContentsMargins(24, 16, 24, 20);
    c->setSpacing(10);
    auto* br = new QHBoxLayout();
    br->addStretch(1);
    badge_ = new QLabel(card);
    badge_->setObjectName(QStringLiteral("DictLevelBadge"));
    br->addWidget(badge_);
    c->addLayout(br);
    word_ = new QLabel(card);
    word_->setObjectName(QStringLiteral("ReviewWord"));
    word_->setTextFormat(Qt::PlainText);
    word_->setAlignment(Qt::AlignCenter);
    word_->setWordWrap(true);
    word_->setFont(Theme::instance().uiFont(26, QFont::DemiBold));
    c->addWidget(word_);
    context_ = new QLabel(card);
    context_->setObjectName(QStringLiteral("ReviewContext"));
    context_->setTextFormat(Qt::RichText);
    context_->setAlignment(Qt::AlignCenter);
    context_->setWordWrap(true);
    c->addWidget(context_);
    c->addStretch(1);
    answerBox_ = new QFrame(card);
    answerBox_->setObjectName(QStringLiteral("ReviewAnswer"));
    answerBox_->setAttribute(Qt::WA_StyledBackground);
    auto* a = new QVBoxLayout(answerBox_);
    a->setContentsMargins(14, 10, 14, 12);
    note_ = new QLabel(answerBox_);
    note_->setObjectName(QStringLiteral("ReviewNote"));
    note_->setTextFormat(Qt::PlainText);
    note_->setAlignment(Qt::AlignCenter);
    note_->setWordWrap(true);
    note_->setFont(Theme::instance().uiFont(15));
    a->addWidget(note_);
    c->addWidget(answerBox_);
    cp->addWidget(card, 1);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    show_ = new QPushButton(tr("Izohni ko'rsatish"), cardPage);
    show_->setObjectName(QStringLiteral("Primary"));
    show_->setProperty("role", QStringLiteral("ReviewShow"));
    again_ = new QPushButton(tr("Hali eslay olmadim"), cardPage);
    again_->setObjectName(QStringLiteral("ReviewAgain"));
    knew_ = new QPushButton(tr("Esladim"), cardPage);
    knew_->setObjectName(QStringLiteral("Primary"));
    knew_->setProperty("role", QStringLiteral("ReviewKnew"));
    for (QPushButton* b : {show_, again_, knew_}) {
        b->setMinimumHeight(38);
        b->setAutoDefault(false);
        buttons->addWidget(b, 1);
    }
    cp->addLayout(buttons);
    // H02: javob saqlanmasa karta joyida qoladi — qayta bosish yoki o'tkazib yuborish mumkin.
    error_ = new QLabel(cardPage);
    error_->setObjectName(QStringLiteral("ReviewError"));
    error_->setAlignment(Qt::AlignCenter);
    error_->setWordWrap(true);
    error_->setVisible(false);
    cp->addWidget(error_);
    skip_ = new QPushButton(tr("O'tkazib yuborish"), cardPage);
    skip_->setObjectName(QStringLiteral("ReviewSkip"));
    skip_->setAutoDefault(false);
    skip_->setVisible(false);
    cp->addWidget(skip_, 0, Qt::AlignHCenter);
    auto* keys = new QLabel(tr("Bo'sh joy — izohni ko'rsatish  ·  1 — hali eslay olmadim  ·  2 — esladim"), cardPage);
    keys->setObjectName(QStringLiteral("Muted"));
    keys->setAlignment(Qt::AlignCenter);
    cp->addWidget(keys);
    stack_->addWidget(cardPage);

    // --- Yakun
    auto* endPage = new QWidget(stack_);
    auto* ep = new QVBoxLayout(endPage);
    ep->setContentsMargins(0, 24, 0, 0);
    ep->setSpacing(10);
    summaryTitle_ = new QLabel(endPage);
    summaryTitle_->setObjectName(QStringLiteral("ReviewSummaryTitle"));
    summaryTitle_->setAlignment(Qt::AlignCenter);
    summaryTitle_->setWordWrap(true);
    summaryTitle_->setFont(Theme::instance().uiFont(20, QFont::DemiBold));
    summaryText_ = new QLabel(endPage);
    summaryText_->setObjectName(QStringLiteral("ReviewSummary"));
    summaryText_->setAlignment(Qt::AlignCenter);
    summaryText_->setWordWrap(true);
    ep->addStretch(1);
    ep->addWidget(summaryTitle_);
    ep->addWidget(summaryText_);
    ep->addStretch(1);
    auto* eb = new QHBoxLayout();
    more_ = new QPushButton(tr("Yana takrorlash"), endPage);
    more_->setObjectName(QStringLiteral("ReviewMore"));
    auto* close = new QPushButton(tr("Yopish"), endPage);
    close->setObjectName(QStringLiteral("Primary"));
    eb->addStretch(1);
    eb->addWidget(more_);
    eb->addWidget(close);
    ep->addLayout(eb);
    stack_->addWidget(endPage);

    connect(show_, &QPushButton::clicked, this, &DictReviewDialog::reveal);
    connect(again_, &QPushButton::clicked, this, [this] { answer(false); });
    connect(knew_, &QPushButton::clicked, this, [this] { answer(true); });
    connect(skip_, &QPushButton::clicked, this, &DictReviewDialog::skip);
    connect(more_, &QPushButton::clicked, this, &DictReviewDialog::start);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);

    start();
}

void DictReviewDialog::start()
{
    queue_ = DictionaryStore::instance().reviewQueue(kQueue);
    pos_ = 0;
    remembered_ = 0;
    nowKnown_ = 0;
    skipped_ = 0;
    progress_->setRange(0, std::max(1, int(queue_.size())));
    if (queue_.isEmpty()) {
        showSummary();
        return;
    }
    showCurrent();
}

void DictReviewDialog::showCurrent()
{
    const DictEntry& e = queue_.at(pos_);
    revealed_ = false;
    stack_->setCurrentIndex(0);
    counter_->setText(tr("%1 / %2").arg(pos_ + 1).arg(queue_.size()));
    progress_->setValue(pos_);
    badge_->setText(DictionaryStore::levelName(e.level));
    badge_->setProperty("level", e.level);
    badge_->style()->unpolish(badge_);
    badge_->style()->polish(badge_);
    word_->setText(e.word);
    context_->setText(e.context.isEmpty() ? QString()
                                          : QStringLiteral("<i>%1</i>").arg(contextHtml(e.context, e.word)));
    context_->setVisible(!e.context.isEmpty());
    note_->setText(e.note.isEmpty() ? tr("Izoh yozilmagan. Ma'nosini eslay oldingizmi?") : e.note);
    note_->setProperty("empty", e.note.isEmpty());
    note_->style()->unpolish(note_);
    note_->style()->polish(note_);
    answerBox_->setVisible(false);
    show_->setVisible(true);
    again_->setVisible(false);
    knew_->setVisible(false);
    error_->setVisible(false);
    skip_->setVisible(false);
    show_->setFocus();
}

void DictReviewDialog::reveal()
{
    if (stack_->currentIndex() != 0 || revealed_ || pos_ >= queue_.size()) {
        return;
    }
    revealed_ = true;
    answerBox_->setVisible(true);
    show_->setVisible(false);
    again_->setVisible(true);
    knew_->setVisible(true);
    // Fokus oynaning o'zida: Bo'sh joy tasodifan «Esladim»ni bosib yubormasin.
    setFocus();
}

void DictReviewDialog::answer(bool remembered)
{
    if (!revealed_ || pos_ >= queue_.size()) {
        return;
    }
    const DictEntry& e = queue_.at(pos_);
    DictionaryStore& ds = DictionaryStore::instance();
    // Daraja yozilgandagina hisoblanadi (H02): aks holda yakuniy son bazaga mos kelmay qolardi.
    const int level = remembered ? std::min(2, e.level + 1) : e.level;   // «hali eslay olmadim» — navbat oxiriga
    if (!ds.setLevel(e.id, level)) {
        error_->setText(tr("Javob saqlanmadi (so'z lug'atdan o'chirilgan yoki fayl band bo'lishi mumkin). "
                           "Qayta bosib ko'ring yoki bu so'zni o'tkazib yuboring."));
        error_->setVisible(true);
        skip_->setVisible(true);
        return;
    }
    if (remembered) {
        ++remembered_;
        if (level >= 2) {
            ++nowKnown_;
        }
    }
    advance();
}

void DictReviewDialog::skip()
{
    if (pos_ >= queue_.size()) {
        return;
    }
    ++skipped_;
    advance();
}

void DictReviewDialog::advance()
{
    ++pos_;
    if (pos_ >= queue_.size()) {
        showSummary();
    } else {
        showCurrent();
    }
}

void DictReviewDialog::showSummary()
{
    stack_->setCurrentIndex(1);
    revealed_ = false;
    if (queue_.isEmpty()) {
        counter_->clear();
        progress_->setValue(0);
        summaryTitle_->setText(tr("Takrorlash uchun so'z yo'q"));
        summaryText_->setText(tr("«Yangi» yoki «O'rganyapman» darajasidagi so'zlar shu yerda takrorlanadi. Sahifada "
                                 "so'zni belgilang, o'ng tugma → «Lug'atga qo'shish»."));
        more_->setVisible(false);
        return;
    }
    counter_->setText(tr("%1 / %1").arg(queue_.size()));
    progress_->setValue(progress_->maximum());
    summaryTitle_->setText(tr("Takrorlash tugadi"));
    QString text = tr("%1 ta so'zdan %2 tasini esladingiz.").arg(queue_.size() - skipped_).arg(remembered_);
    if (nowKnown_ > 0) {
        text += QLatin1Char(' ') + tr("%1 ta so'z «Bilaman»ga o'tdi — endi sahifada belgilanmaydi.").arg(nowKnown_);
    }
    if (skipped_ > 0) {
        text += QLatin1Char(' ') + tr("%1 ta so'zning javobi saqlanmadi — ular keyingi takrorlashda yana chiqadi.").arg(skipped_);
    }
    summaryText_->setText(text);
    more_->setVisible(!DictionaryStore::instance().reviewQueue(1).isEmpty());
}

void DictReviewDialog::keyPressEvent(QKeyEvent* e)
{
    if (stack_->currentIndex() == 0) {
        if (e->key() == Qt::Key_Space && !revealed_) {
            reveal();
            return;
        }
        if (revealed_ && (e->key() == Qt::Key_1 || e->key() == Qt::Key_2)) {
            answer(e->key() == Qt::Key_2);
            return;
        }
    }
    QDialog::keyPressEvent(e);
}

} // namespace robin
