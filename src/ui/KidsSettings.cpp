#include "KidsSettings.h"
#include <QMessageBox>
#include "BrowserWindow.h"

#include "KidsMode.h"
#include "KidsRules.h"
#include "KidsWindow.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace robin {

KidsSettings::KidsSettings(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("KidsSettings"));
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);
    KidsMode& km = KidsMode::instance();

    auto muted = [&](const QString& t) {
        auto* lab = new QLabel(t, this);
        lab->setObjectName(QStringLiteral("Muted"));
        lab->setWordWrap(true);
        l->addWidget(lab);
        return lab;
    };
    auto caption = [&](const QString& t) {
        auto* lab = new QLabel(t, this);
        lab->setWordWrap(true);
        l->addSpacing(4);
        l->addWidget(lab);
        return lab;
    };

    muted(tr("Bolalar uchun alohida, sodda oyna. Har bir sahifa tekshiriladi: faqat ro'yxatdagi saytlar ochiladi, "
             "ularning ichidagi begona ramkalar, reklama va kattalar saytlari yopiq, qidiruv xavfsiz rejimda, "
             "fayl yuklab olinmaydi. Kirish ham, chiqish ham bitta tugma."));
    auto* open = new QPushButton(tr("Robin Kids'ni ochish"), this);
    open->setObjectName(QStringLiteral("KidsOpen"));
    open->setAccessibleName(tr("Robin Kids'ni ochish"));
    l->addWidget(open);
    connect(open, &QPushButton::clicked, this, [] { KidsWindow::enter(); });

    // Saytlar
    caption(tr("Ruxsat etilgan saytlar (subdomenlari ham ochiladi):"));
    sites_ = new QListWidget(this);
    sites_->setObjectName(QStringLiteral("KidsSites"));
    sites_->setAccessibleName(tr("Bolalar uchun ruxsat etilgan saytlar"));
    sites_->setMaximumHeight(170);
    sites_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sites_->setTextElideMode(Qt::ElideRight);
    sites_->setWordWrap(false);
    l->addWidget(sites_);
    auto* addRow = new QHBoxLayout();
    input_ = new QLineEdit(this);
    input_->setObjectName(QStringLiteral("KidsSiteInput"));
    input_->setPlaceholderText(tr("masalan: scratch.mit.edu"));
    input_->setAccessibleName(tr("Qo'shiladigan sayt manzili"));
    input_->setMinimumWidth(80);
    auto* add = new QPushButton(tr("Qo'shish"), this);
    add->setObjectName(QStringLiteral("KidsSiteAdd"));
    addRow->addWidget(input_, 1);
    addRow->addWidget(add);
    l->addLayout(addRow);
    auto* siteBtns = new QVBoxLayout();
    auto* remove = new QPushButton(tr("Tanlanganni olib tashlash"), this);
    remove->setObjectName(QStringLiteral("KidsSiteRemove"));
    auto* reset = new QPushButton(tr("Boshlang'ich ro'yxat"), this);
    siteBtns->addWidget(remove);
    siteBtns->addWidget(reset);
    l->addLayout(siteBtns);

    auto doAdd = [this] {
        QString note;
        const QString d = KidsMode::instance().addSite(input_->text(), &note);
        if (d.isEmpty()) {
            emit message(note.isEmpty() ? tr("Sayt manzili tushunarsiz. Masalan: scratch.mit.edu")
                                        : tr("Qo'shilmadi. %1.").arg(note));
            return;
        }
        input_->clear();
        emit message(note.isEmpty() ? tr("«%1» Robin Kids ro'yxatiga qo'shildi").arg(d)
                                    : tr("%1.").arg(note));
    };
    connect(add, &QPushButton::clicked, this, doAdd);
    connect(input_, &QLineEdit::returnPressed, this, doAdd);
    connect(remove, &QPushButton::clicked, this, [this] {
        if (QListWidgetItem* it = sites_->currentItem()) {
            KidsMode::instance().removeSite(it->text());
        }
    });
    connect(reset, &QPushButton::clicked, this, [] { KidsMode::instance().resetSites(); });

    // Vaqt
    auto* limitRow = new QHBoxLayout();
    auto* limitLab = new QLabel(tr("Kunlik vaqt:"), this);
    limit_ = new QComboBox(this);
    limit_->setObjectName(QStringLiteral("KidsLimit"));
    limit_->setAccessibleName(tr("Robin Kids uchun kunlik vaqt"));
    limit_->addItem(tr("Cheklanmagan"), 0);
    for (int m : {30, 60, 90, 120}) {
        limit_->addItem(QString::fromStdString(kids::remainingText(m * 60)), m);
    }
    const int idx = limit_->findData(km.limitMinutes());
    limit_->setCurrentIndex(idx >= 0 ? idx : 0);
    limitRow->addWidget(limitLab);
    limitRow->addWidget(limit_, 1);
    l->addSpacing(4);
    l->addLayout(limitRow);
    connect(limit_, &QComboBox::currentIndexChanged, this,
            [this] { KidsMode::instance().setLimitMinutes(limit_->currentData().toInt()); });

    auto* usageRow = new QVBoxLayout();
    usage_ = new QLabel(this);
    usage_->setObjectName(QStringLiteral("Muted"));
    usage_->setWordWrap(true);
    auto* resetDay = new QPushButton(tr("Bugungini nollash"), this);
    usageRow->addWidget(usage_);
    usageRow->addWidget(resetDay);
    l->addLayout(usageRow);
    connect(resetDay, &QPushButton::clicked, this, [] { KidsMode::instance().resetToday(); });
    // Bola hozir bo'limda bo'lsa, sarflangan vaqt yangilanib tursin.
    auto* usageTimer = new QTimer(this);
    usageTimer->setInterval(15 * 1000);
    connect(usageTimer, &QTimer::timeout, this, [this] {
        if (isVisible()) {
            fillUsage();
        }
    });
    usageTimer->start();
    muted(tr("Vaqt tugashidan 5 daqiqa oldin ogohlantiriladi; tugaganda sahifa yopilib, «Bugungi vaqt tugadi» "
             "ko'rsatiladi. Ertasi kuni hisob noldan boshlanadi."));

    // Tarix
    historyCount_ = caption(tr("Oxirgi ochilgan sahifalar:"));
    historyCount_->setObjectName(QStringLiteral("KidsHistoryCount"));
    history_ = new QListWidget(this);
    history_->setObjectName(QStringLiteral("KidsHistory"));
    history_->setAccessibleName(tr("Robin Kids'da oxirgi ochilgan sahifalar"));
    history_->setMaximumHeight(170);
    history_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    history_->setTextElideMode(Qt::ElideRight);
    history_->setWordWrap(false);
    l->addWidget(history_);
    auto* clear = new QPushButton(tr("Ro'yxatni tozalash"), this);
    clear->setObjectName(QStringLiteral("Danger"));
    auto* clearRow = new QHBoxLayout();
    clearRow->addWidget(clear);
    clearRow->addStretch();
    l->addLayout(clearRow);
    historyNote_ = new QLabel(this);
    historyNote_->setObjectName(QStringLiteral("KidsHistoryNote"));
    historyNote_->setWordWrap(true);
    historyNote_->setVisible(false);
    l->addWidget(historyNote_);
    // I02: tozalashdan oldin so'raladi, keyin natija aytiladi.
    connect(clear, &QPushButton::clicked, this, [this] {
        const int n = int(KidsMode::instance().history().size());
        if (n == 0) {
            historyNote_->setText(tr("Ro'yxat allaqachon bo'sh."));
            historyNote_->setVisible(true);
            return;
        }
        const QString title = tr("Robin Kids tarixini tozalash");
        const QString text = tr("Saqlangan %1 ta tashrif o'chiriladi. Buni qaytarib bo'lmaydi.").arg(n);
        bool yes = false;
        if (!BrowserWindow::hookedConfirm(title, text, &yes)) {
            QMessageBox mb(QMessageBox::Question, title, text, QMessageBox::NoButton, this);
            QPushButton* y = mb.addButton(tr("Tozalash"), QMessageBox::AcceptRole);
            QPushButton* no = mb.addButton(tr("Bekor qilish"), QMessageBox::RejectRole);
            y->setObjectName(QStringLiteral("Danger"));
            mb.setDefaultButton(no);
            mb.exec();
            yes = mb.clickedButton() == y;
        }
        if (!yes) {
            return;
        }
        KidsMode::instance().clearHistory();
        const int left = int(KidsMode::instance().history().size());
        historyNote_->setText(left == 0 ? tr("Tozalandi: saqlangan tashriflar soni — 0.")
                                        : tr("Tozalab bo'lmadi: hali %1 ta tashrif saqlangan.").arg(left));
        historyNote_->setVisible(true);
    });
    muted(tr("Ro'yxat, vaqt va tarix faqat shu kompyuterda saqlanadi, hech qayerga yuborilmaydi. "
             "Robin Kids oddiy Robin tarixi, xatcho'plari va kirishlaridan alohida."));

    fillSites();
    fillHistory();
    fillUsage();
    connect(&km, &KidsMode::changed, this, [this] {
        fillSites();
        fillUsage();
        const int i = limit_->findData(KidsMode::instance().limitMinutes());
        if (i >= 0 && i != limit_->currentIndex()) {
            limit_->setCurrentIndex(i);
        }
    });
    connect(&km, &KidsMode::historyChanged, this, &KidsSettings::fillHistory);
}

void KidsSettings::fillSites()
{
    sites_->clear();
    sites_->addItems(KidsMode::instance().allowedSites());
}

void KidsSettings::fillHistory()
{
    history_->clear();
    const QList<KidsVisit> list = KidsMode::instance().history();
    constexpr int kShown = 30;
    // I02: saqlangan va ko'rinayotgan son aniq yoziladi (ombor 100 tagacha saqlaydi).
    if (list.isEmpty()) {
        historyCount_->setText(tr("Oxirgi ochilgan sahifalar:"));
    } else if (list.size() <= kShown) {
        historyCount_->setText(tr("Oxirgi ochilgan sahifalar (%1 ta):").arg(list.size()));
    } else {
        historyCount_->setText(tr("Oxirgi ochilgan sahifalar: %1 ta saqlangan, eng yangi %2 tasi ko'rsatilgan "
                                  "(eng ko'pi 100 ta saqlanadi, eskilari o'zi o'chadi):")
                                   .arg(list.size())
                                   .arg(kShown));
    }
    if (!list.isEmpty()) {
        historyNote_->setVisible(false);
    }
    int n = 0;
    for (const KidsVisit& v : list) {
        if (++n > kShown) {
            break;
        }
        const QString title = v.title.isEmpty() ? v.url.host() : v.title;
        auto* it = new QListWidgetItem(tr("%1  ·  %2").arg(v.when.toString(QStringLiteral("dd.MM HH:mm")), title),
                                       history_);
        it->setToolTip(v.url.toString());
    }
    if (list.isEmpty()) {
        auto* it = new QListWidgetItem(tr("Hozircha bo'sh"), history_);
        it->setFlags(Qt::NoItemFlags);
    }
}

void KidsSettings::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    fillUsage();
}

void KidsSettings::fillUsage()
{
    const int used = KidsMode::instance().usedSecondsToday();
    usage_->setText(tr("Bugun ishlatildi: %1.").arg(
        used < 60 ? tr("1 daqiqadan kam") : QString::fromStdString(kids::remainingText(used))));
}

} // namespace robin
