#include "SettingsPage.h"

#include "BuildInfo.h"

#include "SafeFile.h"

#include <QPointer>

#include "Notice.h"

#include "DesignPicker.h"

#include <QSignalBlocker>

#include "BrowserWindow.h"
#include "DictDialog.h"
#include "DictRules.h"
#include "DictionaryStore.h"
#include "FocusController.h"
#include "Graphics.h"
#include "Icons.h"
#include "KidsSettings.h"
#include "LiveStore.h"
#include "MemoryStore.h"
#include "ProcessStats.h"
#include "ProfileManager.h"
#include "Settings.h"
#include "SettingsKit.h"
#include "SiteDialogs.h"
#include "SiteStyleStore.h"
#include "Storage.h"
#include "Theme.h"

#include <algorithm>

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QStandardItemModel>
#include <functional>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <functional>
#include <QStandardItemModel>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace robin {

namespace {

bool confirm(QWidget* parent, const QString& title, const QString& text, const QString& yes)
{
    if (bool javob = false; BrowserWindow::hookedConfirm(title, text, &javob)) {
        return javob;
    }
    QMessageBox mb(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    QPushButton* y = mb.addButton(yes, QMessageBox::AcceptRole);
    QPushButton* n = mb.addButton(QObject::tr("Bekor qilish"), QMessageBox::RejectRole);
    y->setObjectName(QStringLiteral("Danger"));
    mb.setDefaultButton(n);
    mb.exec();
    return mb.clickedButton() == y;
}

ToggleSwitch* makeToggle(QWidget* parent, bool on, const char* name = nullptr)
{
    auto* t = new ToggleSwitch(parent);
    if (name) {
        t->setObjectName(QString::fromLatin1(name));
    }
    t->setChecked(on);
    return t;
}

// C13: boshqa oynada (yoki boshqa joydan) sozlama o'zgarsa, shu oynadagi boshqaruv ham yangilanadi.
// `load` qiymatni Settings'dan qayta o'qib, signal chiqarmasdan qo'yadi.
void syncOnChange(QObject* ctx, std::function<void()> load)
{
    QObject::connect(&Settings::instance(), &Settings::changed, ctx, [load](const QString&) { load(); });
}

void setComboData(QComboBox* c, const QVariant& v)
{
    const int i = c->findData(v);
    if (i >= 0 && i != c->currentIndex()) {
        QSignalBlocker b(c);
        c->setCurrentIndex(i);
    }
}

void setToggle(QCheckBox* t, bool on)
{
    if (t->isChecked() != on) {
        QSignalBlocker b(t);
        t->setChecked(on);
    }
}

QComboBox* makeCombo(QWidget* parent, const char* name = nullptr, int minWidth = 170)
{
    auto* c = new QComboBox(parent);
    if (name) {
        c->setObjectName(QString::fromLatin1(name));
    }
    c->setMinimumWidth(minWidth);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setMinimumContentsLength(8);
    return c;
}

QPushButton* makeButton(const QString& text, QWidget* parent, const char* name = nullptr)
{
    auto* b = new QPushButton(text, parent);
    if (name) {
        b->setObjectName(QString::fromLatin1(name));
    }
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

// Bir qatorda bir nechta tugma (karta ichida).
QWidget* buttonRow(QWidget* parent, std::initializer_list<QWidget*> items, bool stretch = true)
{
    auto* w = new QWidget(parent);
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(0, 4, 0, 12);
    l->setSpacing(8);
    for (QWidget* it : items) {
        l->addWidget(it);
    }
    if (stretch) {
        l->addStretch(1);
    }
    return w;
}

// Katta raqam + izoh (statistika plitkasi).
struct StatTile {
    QFrame* frame;
    QLabel* value;
    QLabel* caption;
};

StatTile makeStat(QWidget* parent, const QString& caption, const QString& tone = QStringLiteral("blue"))
{
    auto* f = new QFrame(parent);
    f->setObjectName(QStringLiteral("StatTile"));
    f->setProperty("tone", tone);
    f->setAttribute(Qt::WA_StyledBackground);
    auto* l = new QVBoxLayout(f);
    l->setContentsMargins(14, 10, 14, 10);
    l->setSpacing(0);
    auto* v = new QLabel(QStringLiteral("—"), f);
    v->setObjectName(QStringLiteral("StatValue"));
    auto* c = new QLabel(caption, f);
    c->setObjectName(QStringLiteral("StatCaption"));
    c->setWordWrap(true);
    l->addWidget(v);
    l->addWidget(c);
    return {f, v, c};
}

QWidget* statRow(QWidget* parent, std::initializer_list<QFrame*> tiles)
{
    auto* w = new QWidget(parent);
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(0, 6, 0, 10);
    l->setSpacing(8);
    for (QFrame* t : tiles) {
        l->addWidget(t, 1);
    }
    return w;
}

} // namespace

// ------------------------------------------------------------------ qurilish

SettingsPage::SettingsPage(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    setObjectName(QStringLiteral("SettingsPage"));
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(12);

    search_ = new QLineEdit(this);
    search_->setObjectName(QStringLiteral("SettingsSearch"));
    search_->setPlaceholderText(tr("Sozlamalardan qidirish"));
    search_->setAccessibleName(tr("Sozlamalardan qidirish"));
    search_->setClearButtonEnabled(true);
    auto* searchIcon = search_->addAction(QIcon(), QLineEdit::LeadingPosition);
    auto paintSearch = [searchIcon] {
        searchIcon->setIcon(Icons::get(Ic::Search, Theme::instance().palette().yordamchiMatn));
    };
    paintSearch();
    connect(&Theme::instance(), &Theme::changed, searchIcon, paintSearch);
    connect(search_, &QLineEdit::textChanged, this, &SettingsPage::setFilter);
    outer->addWidget(search_);

    auto* body = new QHBoxLayout();
    body->setSpacing(14);
    outer->addLayout(body, 1);

    nav_ = new QWidget(this);
    nav_->setObjectName(QStringLiteral("SettingsNav"));
    nav_->setFixedWidth(196);
    navLay_ = new QVBoxLayout(nav_);
    navLay_->setContentsMargins(0, 2, 0, 0);
    navLay_->setSpacing(2);
    body->addWidget(nav_);

    scroll_ = new QScrollArea(this);
    scroll_->setObjectName(QStringLiteral("SettingsScroll"));
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* holder = new QWidget(scroll_);
    holder->setObjectName(QStringLiteral("SettingsHolder"));
    cardsLay_ = new QVBoxLayout(holder);
    cardsLay_->setContentsMargins(0, 0, 10, 24);
    cardsLay_->setSpacing(14);
    scroll_->setWidget(holder);
    body->addWidget(scroll_, 1);

    buildGeneral();
    buildAppearance();
    buildSpeed();
    buildFocus();
    buildDictionary();
    buildSiteStyle();
    buildMemory();
    buildLive();
    if (!maxfiy_) {
        buildKids();
    }
    buildPrivacy();

    // Yig'ish belgisi: qaysi versiya va commit ishlayotgani (xato haqida yozganda shu qator kerak).
    auto* build = new QLabel(buildinfo::label(), holder);
    build->setObjectName(QStringLiteral("SettingsBuild"));
    build->setAlignment(Qt::AlignCenter);
    build->setTextInteractionFlags(Qt::TextSelectableByMouse);
    build->setAccessibleName(tr("Yig'ish: %1").arg(buildinfo::label()));
    build->setToolTip(tr("Versiya, commit va yig'ish sanasi"));
    cardsLay_->addWidget(build);

    empty_ = new QLabel(tr("Hech narsa topilmadi. Boshqa so'z bilan qidirib ko'ring."), holder);
    empty_->setObjectName(QStringLiteral("Muted"));
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setMinimumHeight(120);
    empty_->hide();
    cardsLay_->addWidget(empty_);
    cardsLay_->addStretch(1);
    navLay_->addStretch(1);

    connect(scroll_->verticalScrollBar(), &QScrollBar::valueChanged, this, &SettingsPage::syncNav);
    QTimer::singleShot(0, this, &SettingsPage::syncNav);
}

SettingsCard* SettingsPage::addCard(const QString& id, Ic icon, const QString& title, const QString& subtitle,
                                    const QString& tone)
{
    auto* card = new SettingsCard(id, icon, title, subtitle, scroll_->widget());
    card->setTone(tone);
    cardsLay_->addWidget(card);
    cards_ << card;

    auto* b = new QPushButton(title, nav_);
    b->setObjectName(QStringLiteral("SettingsNavButton"));
    b->setCheckable(true);
    b->setAutoExclusive(true);
    b->setCursor(Qt::PointingHandCursor);
    b->setIconSize(QSize(18, 18));
    b->setProperty("section", id);
    auto paint = [b, icon] {
        const Palette& p = Theme::instance().palette();
        b->setIcon(Icons::get(icon, p.yordamchiMatn, p.matn));
    };
    paint();
    connect(&Theme::instance(), &Theme::changed, b, paint);
    connect(b, &QPushButton::clicked, this, [this, id] { showSection(id); });
    navLay_->addWidget(b);
    navButtons_ << b;
    return card;
}

QStringList SettingsPage::sectionIds() const
{
    QStringList ids;
    for (const SettingsCard* c : cards_) {
        ids << c->id();
    }
    return ids;
}

void SettingsPage::showSection(const QString& id)
{
    for (SettingsCard* c : cards_) {
        if (c->id() != id || c->isHidden()) {
            continue;
        }
        QScrollBar* bar = scroll_->verticalScrollBar();
        const int target = std::min(bar->maximum(), std::max(0, c->y() - 2));
        for (QPushButton* b : navButtons_) {
            if (b->property("section").toString() == id) {
                b->setChecked(true);
            }
        }
        const int ms = Theme::instance().duration(220);
        if (ms <= 0 || !isVisible()) {
            bar->setValue(target);
            return;
        }
        auto* anim = new QVariantAnimation(this);
        anim->setDuration(ms);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        anim->setStartValue(bar->value());
        anim->setEndValue(target);
        scrolling_ = true;
        connect(anim, &QVariantAnimation::valueChanged, bar, [bar](const QVariant& v) { bar->setValue(v.toInt()); });
        connect(anim, &QVariantAnimation::finished, this, [this] { scrolling_ = false; });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
        return;
    }
}

void SettingsPage::syncNav()
{
    if (scrolling_) {
        return;
    }
    QScrollBar* bar = scroll_->verticalScrollBar();
    const int v = bar->value();
    QString active;
    int prevY = -1;
    for (SettingsCard* c : cards_) {
        if (c->isHidden()) {
            continue;
        }
        if (c->y() <= prevY) {
            // Joylashuv hali hisoblanmagan — keyinroq qayta tekshiriladi.
            break;
        }
        prevY = c->y();
        if (active.isEmpty() || c->y() <= v + 48) {
            active = c->id();
        } else {
            break;
        }
    }
    if (bar->maximum() > 0 && v >= bar->maximum() - 2) {
        for (auto it = cards_.crbegin(); it != cards_.crend(); ++it) {
            if (!(*it)->isHidden()) {
                active = (*it)->id();
                break;
            }
        }
    }
    for (QPushButton* b : navButtons_) {
        if (b->property("section").toString() == active && !b->isChecked()) {
            b->setChecked(true);
        }
    }
}

void SettingsPage::setFilter(const QString& text)
{
    if (search_->text() != text) {
        const QSignalBlocker block(search_);
        search_->setText(text);
    }
    const QString needle = text.trimmed().toLower();
    int shown = 0;
    for (int i = 0; i < cards_.size(); ++i) {
        const bool any = cards_[i]->applyFilter(needle);
        cards_[i]->setVisible(any);
        navButtons_[i]->setVisible(any);
        shown += any ? 1 : 0;
    }
    empty_->setVisible(shown == 0);
    scroll_->verticalScrollBar()->setValue(0);
    QTimer::singleShot(0, this, &SettingsPage::syncNav);
}

void SettingsPage::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    nav_->setVisible(e->size().width() >= 620);
}

// ------------------------------------------------------------------ Umumiy

void SettingsPage::buildGeneral()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("umumiy"), Ic::Settings, tr("Umumiy"),
                                 tr("Qidiruv, ishga tushish, til va yuklamalar"));

    auto* engine = makeCombo(card);
    for (const auto& e : Settings::searchEngines()) {
        engine->addItem(e.name, e.key);
    }
    engine->setCurrentIndex(std::max(0, engine->findData(s.searchEngine().key)));
    connect(engine, &QComboBox::currentIndexChanged, this,
            [engine] { Settings::instance().setSearchEngine(engine->currentData().toString()); });
    syncOnChange(engine, [engine] { setComboData(engine, Settings::instance().searchEngine().key); });
    card->addRow(tr("Qidiruv tizimi"), tr("Manzil qatoridagi takliflar faqat shu kompyuterdagi tarix va xatcho'plardan olinadi."),
                 engine);

    auto* startup = new SegmentedControl(card);
    startup->setObjectName(QStringLiteral("StartupMode"));
    startup->addOption(QStringLiteral("newtab"), tr("Yangi varaq"));
    startup->addOption(QStringLiteral("restore"), tr("Oldingi varaqlar"));
    startup->setCurrent(s.startup() == QLatin1String("restore") ? QStringLiteral("restore") : QStringLiteral("newtab"));
    connect(startup, &SegmentedControl::currentChanged, this, [](const QString& k) { Settings::instance().setStartup(k); });
    syncOnChange(startup, [startup] {
        const QString want = Settings::instance().startup() == QLatin1String("restore") ? QStringLiteral("restore")
                                                                                          : QStringLiteral("newtab");
        if (startup->current() != want) {
            QSignalBlocker b(startup);
            startup->setCurrent(want);
        }
    });
    card->addRow(tr("Ishga tushganda"), tr("Tiklashda avval faol varaq yuklanadi, qolganlari ochganingizda."), startup);

    card->addToggle(tr("Yopilganda varaqlarni eslab qolish"), QString(), [&] {
        auto* t = makeToggle(card, s.saveSession(), "SaveSession");
        connect(t, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setSaveSession(on); });
        syncOnChange(t, [t] { setToggle(t, Settings::instance().saveSession()); });
        return t;
    }());

    auto* lang = makeCombo(card, "UiLanguage");
    lang->addItem(QStringLiteral("O'zbekcha"), QStringLiteral("uz"));
    // C13: tayyor bo'lmagan tillar ro'yxatda ko'rinadi, lekin tanlab bo'lmaydi (tanlov o'zi qaytib ketmaydi).
    lang->addItem(QStringLiteral("Русский — ") + tr("tez orada"), QStringLiteral("ru"));
    lang->addItem(QStringLiteral("English — ") + tr("tez orada"), QStringLiteral("en"));
    if (auto* m = qobject_cast<QStandardItemModel*>(lang->model())) {
        for (int i = 1; i < m->rowCount(); ++i) {
            m->item(i)->setFlags(m->item(i)->flags() & ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable));
            m->item(i)->setToolTip(tr("Bu til hali tayyor emas."));
        }
    }
    lang->setCurrentIndex(0);
    card->addRow(tr("Interfeys tili"), tr("Hozircha faqat o'zbekcha tayyor."), lang);

    auto* dirBtn = makeButton(tr("O'zgartirish"), card, "DownloadDirButton");
    SettingRow* dirRow = card->addRow(tr("Yuklamalar papkasi"), QDir::toNativeSeparators(s.downloadDir()), dirBtn);
    dirRow->addKeywords(tr("yuklama fayl papka"));
    syncOnChange(dirRow, [dirRow] { dirRow->setDescription(QDir::toNativeSeparators(Settings::instance().downloadDir())); });
    connect(dirBtn, &QPushButton::clicked, this, [this, dirRow] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Yuklamalar papkasi"), Settings::instance().downloadDir());
        if (!d.isEmpty()) {
            Settings::instance().setDownloadDir(d);
            dirRow->setDescription(QDir::toNativeSeparators(d));
        }
    });
    card->addNote(tr("Yuklangan fayllar hech qachon o'zi ochilmaydi."));
}

// ------------------------------------------------------------------ Ko'rinish

void SettingsPage::buildAppearance()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("korinish"), Ic::Palette, tr("Ko'rinish"),
                                 tr("Dizayn, mavzu, masshtab va animatsiyalar"), QStringLiteral("violet"));

    // Dizayn: Robin Original yoki to'rtta yangi dizayndan biri.
    auto* pick = new QPushButton(tr("Dizaynni tanlash"), card);
    pick->setObjectName(QStringLiteral("DesignPickButton"));
    pick->setCursor(Qt::PointingHandCursor);
    connect(pick, &QPushButton::clicked, this, [this] { DesignPicker::open(window()); });
    SettingRow* designRow = card->addRow(tr("Dizayn"), QString(), pick);
    designRow->addKeywords(tr("dizayn aurora pearl eclipse samarqand original fon rang ko'rinish"));

    auto* theme = new SegmentedControl(card);
    theme->setObjectName(QStringLiteral("ThemeMode"));
    theme->addOption(QStringLiteral("system"), tr("Tizim"));
    theme->addOption(QStringLiteral("light"), tr("Yorug'"));
    theme->addOption(QStringLiteral("dark"), tr("Qorong'i"));
    theme->setCurrent(s.theme());
    connect(theme, &SegmentedControl::currentChanged, this, [](const QString& k) { Settings::instance().setTheme(k); });
    connect(&s, &Settings::changed, theme, [theme](const QString& k) {
        if (k == QLatin1String("appearance/theme")) {
            theme->setCurrent(Settings::instance().theme());
        }
    });
    SettingRow* themeRow = card->addRow(tr("Mavzu"), QString(), theme);
    themeRow->addKeywords(tr("qorong'i yorug' tungi rang"));

    // Matnlar hozirgi dizaynga qarab: boshqa dizaynda Mavzu faqat Robin Original uchun.
    auto describe = [designRow, themeRow] {
        const QString cur = Theme::instance().design();
        const QString saved = Settings::instance().design();
        QString d = tr("Hozirgi: %1").arg(Theme::designInfo(saved).nom);
        if (cur != saved) {
            d += QStringLiteral(" · ") + tr("ko'rib chiqilmoqda: %1").arg(Theme::designInfo(cur).nom);
        }
        designRow->setDescription(d);
        themeRow->setDescription(Theme::designInfo(saved).id == QLatin1String("original")
                                     ? tr("«Tizim» — Windows qaysi rangda bo'lsa, Robin ham shunday.")
                                     : tr("Robin Original uchun. Tanlovingiz saqlanadi va Original'ga qaytganda ishlaydi."));
    };
    describe();
    connect(&Theme::instance(), &Theme::changed, designRow, describe);
    connect(&s, &Settings::changed, designRow, [describe](const QString& k) {
        if (k == QLatin1String("appearance/design")) {
            describe();
        }
    });

    auto* zoom = makeCombo(card, "DefaultZoom", 110);
    for (int z : {67, 75, 80, 90, 100, 110, 125, 150, 175, 200}) {
        zoom->addItem(QStringLiteral("%1%").arg(z), z / 100.0);
    }
    zoom->setCurrentIndex(std::max(0, zoom->findData(s.defaultZoom())));
    connect(zoom, &QComboBox::currentIndexChanged, this,
            [zoom] { Settings::instance().setDefaultZoom(zoom->currentData().toDouble()); });
    syncOnChange(zoom, [zoom] { setComboData(zoom, Settings::instance().defaultZoom()); });
    card->addRow(tr("Standart masshtab"), tr("Yangi ochilgan sahifalar shu o'lchamda ko'rinadi."), zoom);

    auto* motion = makeToggle(card, s.reduceMotion(), "ReduceMotion");
    connect(motion, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setReduceMotion(on); });
    syncOnChange(motion, [motion] { setToggle(motion, Settings::instance().reduceMotion()); });
    card->addToggle(tr("Animatsiyalarni kamaytirish"), tr("Panel va oynalar harakatsiz, darhol ochiladi."), motion);

    auto* smooth = makeToggle(card, s.smoothScroll(), "SmoothScrollCheck");
    connect(smooth, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setSmoothScroll(on); });
    syncOnChange(smooth, [smooth] { setToggle(smooth, Settings::instance().smoothScroll()); });
    card->addToggle(tr("Silliq aylantirish"), tr("Kuchsiz kompyuterda o'chiq turgani tezroq: sahifa g'ildirakka darhol ergashadi."),
                    smooth);

    auto* compact = makeToggle(card, s.compactTitleBar(), "CompactTitleBar");
    connect(compact, &QCheckBox::toggled, this, [this](bool on) {
        Settings::instance().setCompactTitleBar(on);
        emit message(tr("Bu o'zgarish yangi oynada kuchga kiradi."));
    });
    syncOnChange(compact, [compact] { setToggle(compact, Settings::instance().compactTitleBar()); });
    card->addToggle(tr("Ixcham oyna sarlavhasi"),
                    tr("Tajribaviy. O'chiq bo'lsa Windows'ning o'z sarlavhasi ishlaydi: Snap va Alt+F4 to'liq."),
                    compact);
}

// ------------------------------------------------------------------ Tezlik

void SettingsPage::buildSpeed()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("tezlik"), Ic::Gauge, tr("Tezlik va xotira"),
                                 tr("Video karta va uxlayotgan varaqlar"), QStringLiteral("green"));

    // D06: har bir raqam nimani o'lchashi aniq yoziladi — Windows va Linux xotira hisobi bir xil emas,
    // birinchi oyna esa sahifa tayyorligini bildirmaydi.
    auto memTile = makeStat(card, tr("xotira: %1").arg(ProcessStats::memoryKind()), QStringLiteral("green"));
    auto tabTile = makeStat(card, tr("varaq ochiq, shundan uxlayotgani"), QStringLiteral("green"));
    auto startTile = makeStat(card, tr("ishga tushish, soniya: oyna / birinchi sahifa"), QStringLiteral("green"));
    card->addWidget(statRow(card, {memTile.frame, tabTile.frame, startTile.frame}));
    auto fill = [memTile, tabTile, startTile] {
        const MemoryUsage mu = ProcessStats::memory();
        memTile.value->setText(mu.ok ? QObject::tr("%1 MB").arg(QString::number(double(mu.bytes) / (1024.0 * 1024.0), 'f', 0))
                                     : QStringLiteral("—"));
        memTile.frame->setToolTip(
            mu.ok ? QObject::tr("%1 — Robin va uning %2 ta jarayoni birga. Boshqa dastur yoki tizim o'lchovi bilan "
                                "taqqoslab bo'lmaydi: hisoblash usuli boshqa.")
                        .arg(ProcessStats::memoryKind())
                        .arg(mu.processes)
                  : QString());
        int dormant = 0;
        int total = 0;
        for (BrowserWindow* w : BrowserWindow::windows()) {
            dormant += w->dormantCount();
            total += w->tabCount();
        }
        tabTile.value->setText(QStringLiteral("%1 / %2").arg(total).arg(dormant));
        const qint64 st = ProcessStats::startupMs();
        const qint64 pg = ProcessStats::firstPageMs();
        auto sec = [](qint64 ms) { return ms >= 0 ? QString::number(double(ms) / 1000.0, 'f', 1) : QStringLiteral("—"); };
        startTile.value->setText(QObject::tr("%1 / %2 s").arg(sec(st), sec(pg)));
        startTile.frame->setToolTip(QObject::tr("Dastur ishga tushganidan: birinchi oyna ekranga chiqquncha / "
                                                "birinchi veb-sahifa to'liq yuklanguncha. Sahifa vaqti tarmoq va "
                                                "saytga bog'liq; bosh sahifa bilan ochilsa — sayt ochilgandagi vaqt."));
    };
    auto* refresh = makeButton(tr("Yangilash"), card, "StatsRefresh");
    connect(refresh, &QPushButton::clicked, this, fill);
    QTimer::singleShot(0, this, fill);
    card->addRow(tr("Hozirgi holat"), tr("Raqamlar shu daqiqadagi holat."), refresh)->addKeywords(tr("xotira jarayon statistika"));

    auto* gpu = makeCombo(card, "GraphicsMode", 200);
    gpu->addItem(tr("Avtomatik (tavsiya)"), QStringLiteral("auto"));
    gpu->addItem(tr("Video kartani majburlash"), QStringLiteral("force"));
    gpu->addItem(tr("Muqobil usul (OpenGL)"), QStringLiteral("opengl"));
    gpu->addItem(tr("O'chiq, faqat protsessor"), QStringLiteral("off"));
    gpu->setCurrentIndex(std::max(0, gpu->findData(s.graphicsMode())));
    const QString active = graphics::activeDescription();
    SettingRow* gpuRow = card->addRow(
        tr("Video karta"),
        active.isEmpty() ? tr("Sahifalar sekin aylansa: avval «Video kartani majburlash», yordam bermasa «Muqobil usul».") : active, gpu);
    gpuRow->addKeywords(tr("gpu tezlashtirish sekin aylantirish"));
    connect(gpu, &QComboBox::currentIndexChanged, this, [gpu, gpuRow] {
        Settings::instance().setGraphicsMode(gpu->currentData().toString());
        gpuRow->setDescription(tr("Robin'ni yopib qayta ochganingizda kuchga kiradi."));
    });
    syncOnChange(gpu, [gpu] { setComboData(gpu, Settings::instance().graphicsMode()); });
    auto* gpuBtn = makeButton(tr("Holatini ko'rish"), card, "GraphicsStatusButton");
    connect(gpuBtn, &QPushButton::clicked, this, [this] { emit openUrl(QUrl(QStringLiteral("chrome://gpu")), true); });
    card->addRow(tr("Video karta ishlayaptimi?"), tr("«Compositing» qatorida «Hardware accelerated» yozilgan bo'lishi kerak."),
                 gpuBtn)
        ->addKeywords(QStringLiteral("gpu chrome://gpu"));

    auto* sleepOn = makeToggle(card, s.tabSleepEnabled(), "SleepTabs");
    card->addToggle(tr("Uzoq ishlatilmagan varaqlarni uxlatish"),
                    tr("Uxlagan varaq xotiradan chiqadi, bosganingizda joyidan ochiladi. Ovoz, kamera, yuklama "
                       "yoki to'ldirilgan forma bor varaq uxlamaydi."),
                    sleepOn);
    auto* sleepMin = makeCombo(card, "SleepMinutes", 130);
    for (int m : {15, 30, 60, 120}) {
        sleepMin->addItem(m < 60 ? tr("%1 daqiqa").arg(m) : tr("%1 soat").arg(m / 60), m);
    }
    sleepMin->setCurrentIndex(std::max(0, sleepMin->findData(s.tabSleepMinutes())));
    sleepMin->setEnabled(s.tabSleepEnabled());
    card->addRow(tr("Qancha vaqtdan keyin"), tr("Varaq ustida o'ng tugma → «Varaqni uxlatish» bilan qo'lda ham bo'ladi."),
                 sleepMin);
    connect(sleepOn, &QCheckBox::toggled, this, [sleepMin](bool on) {
        Settings::instance().setTabSleepEnabled(on);
        sleepMin->setEnabled(on);
    });
    connect(sleepMin, &QComboBox::currentIndexChanged, this,
            [sleepMin] { Settings::instance().setTabSleepMinutes(sleepMin->currentData().toInt()); });
    syncOnChange(sleepOn, [sleepOn, sleepMin] {
        setToggle(sleepOn, Settings::instance().tabSleepEnabled());
        sleepMin->setEnabled(Settings::instance().tabSleepEnabled());
        setComboData(sleepMin, Settings::instance().tabSleepMinutes());
    });

    auto* lowMem = makeToggle(card, s.lowMemorySleep(), "LowMemorySleep");
    connect(lowMem, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setLowMemorySleep(on); });
    syncOnChange(lowMem, [lowMem] { setToggle(lowMem, Settings::instance().lowMemorySleep()); });
    card->addToggle(tr("Xotira tugay boshlasa uxlatish"),
                    tr("Kompyuter xotirasining %1% dan ko'pi band bo'lsa, 30 daqiqa ochilmagan fon varaqlari uxlaydi.")
                        .arg(BrowserWindow::kLowMemoryLoad),
                    lowMem);
}

// ------------------------------------------------------------------ Robin Focus

void SettingsPage::buildFocus()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("focus"), Ic::Filter, tr("Robin Focus"),
                                 tr("Saytlardagi chalg'ituvchi bloklarni yashiradi: tavsiyalar, Shorts, reklama"),
                                 QStringLiteral("warm"));
    FocusController* fc = ProfileManager::instance().focus(maxfiy_);

    auto* def = makeToggle(card, s.focusDefaultOn(), "FocusDefaultOn");
    card->addToggle(tr("Qo'llab-quvvatlanadigan saytlarda o'zi yoqilsin"),
                    tr("O'chiq bo'lsa, har saytda «RF» tugmasi yoki Ctrl+Shift+F bilan yoqasiz."), def);

    // Har sayt uchun alohida kalit.
    QList<QPair<ToggleSwitch*, QString>> siteSwitches;
    for (const FocusSite& site : fc->sites()) {
        QStringList labels;
        for (const FocusOption& o : site.options) {
            if (o.available) {
                labels << o.label;
            }
        }
        auto* t = makeToggle(card, fc->isEnabled(QUrl(QStringLiteral("https://") + site.domains.first())));
        t->setObjectName(QStringLiteral("FocusSite_") + site.id);
        SettingRow* r = card->addToggle(site.name, tr("Yashiradi: %1").arg(labels.join(QStringLiteral(", "))), t);
        r->addKeywords(site.domains.join(QLatin1Char(' ')));
        const QString domain = site.domains.first();
        connect(t, &QCheckBox::toggled, this, [fc, site](bool on) {
            for (const QString& d : site.domains) {
                fc->setEnabled(QUrl(QStringLiteral("https://") + d), on);
            }
        });
        siteSwitches << qMakePair(t, domain);
    }
    auto syncSites = [fc, siteSwitches] {
        for (const auto& [t, d] : siteSwitches) {
            QSignalBlocker b(t);
            t->setChecked(fc->isEnabled(QUrl(QStringLiteral("https://") + d)));
        }
    };
    connect(fc, &FocusController::changed, card, syncSites);
    syncOnChange(def, [def, syncSites] {
        setToggle(def, Settings::instance().focusDefaultOn());
        syncSites();
    });
    connect(def, &QCheckBox::toggled, this, [syncSites](bool on) {
        Settings::instance().setFocusDefaultOn(on);   // FocusController o'zi eshitadi
        syncSites();
    });

    auto* reset = makeButton(tr("Hammasini asliga qaytarish"), card, "FocusResetAll");
    connect(reset, &QPushButton::clicked, this, [this, fc] {
        if (confirm(this, tr("Robin Focus"),
                    tr("Har sayt uchun tanlagan narsalaringiz boshlang'ich holatga qaytadi."), tr("Qaytarish"))) {
            fc->resetAll();
            emit message(tr("Robin Focus boshlang'ich holatga qaytdi"));
        }
    });
    card->addRow(tr("Nimalar yashirilishini tanlash"),
                 tr("Saytda «RF» tugmasini o'ng tugma bilan bosing. Boshqa saytdagi blokni yashirish uchun "
                    "«Saytni moslash» bor."),
                 reset);
}

// ------------------------------------------------------------------ Saytni moslash

void SettingsPage::buildSiteStyle()
{
    SettingsCard* card = addCard(QStringLiteral("sayt"), Ic::Brush, tr("Saytni moslash"),
                                 tr("Istalgan saytdagi blokni yashirish, rangini o'zgartirish, eslatma qo'yish"),
                                 QStringLiteral("violet"));
    auto* count = new QLabel(card);
    count->setObjectName(QStringLiteral("SiteStyleCount"));
    count->setWordWrap(true);
    auto* list = new QListWidget(card);
    list->setObjectName(QStringLiteral("SiteStyleList"));
    list->setAccessibleName(tr("Moslangan saytlar"));
    list->setMaximumHeight(130);
    list->setMinimumWidth(0);
    auto* remove = makeButton(tr("Asliga qaytarish"), card, "SiteStyleRemove");
    auto* exp = makeButton(tr("Eksport…"), card, "SiteStyleExport");
    exp->setToolTip(tr("Moslamalarni faylga saqlash (boshqa kompyuterga ko'chirish uchun)"));
    auto* imp = makeButton(tr("Import…"), card, "SiteStyleImport");
    imp->setToolTip(tr("Fayldan moslamalarni olish — avval nima qo'shilishi ko'rsatiladi"));
    auto* clear = makeButton(tr("Hammasini o'chirish"), card, "Danger");

    SettingRow* head = card->addRow(tr("Moslangan saytlar"), QString(), count, true);
    head->addKeywords(tr("yashirish rang eslatma blok"));
    card->addWidget(list);
    card->addWidget(buttonRow(card, {remove, exp, imp, clear}));
    card->addNote(tr("Sahifada o'ng tugma → «Saytni moslash», keyin elementni bosing. Kirish, to'lov va parol "
                     "oynalariga tegilmaydi. Import faylidagi skript hech qachon ishga tushmaydi."));

    auto refresh = [count, list, remove, exp, clear] {
        SiteStyleStore& st = SiteStyleStore::instance();
        const auto sum = st.summary();
        const int tpl = st.templates().size();
        count->setText(sum.isEmpty() && tpl == 0
                           ? QObject::tr("Hali hech bir sayt moslanmagan.")
                           : QObject::tr("%1 ta sayt moslangan, %2 ta blok shabloni saqlangan.").arg(sum.size()).arg(tpl));
        const QString keep = list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString();
        list->clear();
        for (const auto& [domain, n] : sum) {
            auto* it = new QListWidgetItem(QObject::tr("%1 — %2 ta qoida").arg(domain).arg(n), list);
            it->setData(Qt::UserRole, domain);
            if (domain == keep) {
                list->setCurrentItem(it);
            }
        }
        list->setVisible(!sum.isEmpty());
        remove->setVisible(!sum.isEmpty());
        remove->setEnabled(list->currentItem() != nullptr);
        exp->setEnabled(!sum.isEmpty() || tpl > 0);
        clear->setEnabled(!sum.isEmpty() || tpl > 0);
    };
    refresh();
    connect(&SiteStyleStore::instance(), &SiteStyleStore::changed, list, refresh);
    connect(list, &QListWidget::currentItemChanged, remove, [remove](QListWidgetItem* cur) { remove->setEnabled(cur != nullptr); });
    connect(remove, &QPushButton::clicked, this, [this, list] {
        QListWidgetItem* it = list->currentItem();
        if (!it) {
            return;
        }
        const QString domain = it->data(Qt::UserRole).toString();
        if (confirm(this, tr("Saytni asliga qaytarish"),
                    tr("%1 uchun barcha moslamalar o'chiriladi va sayt asl ko'rinishiga qaytadi.").arg(domain),
                    tr("Qaytarish"))) {
            if (!SiteStyleStore::instance().clearDomain(domain)) {
                notice::failed(this, tr("%1 moslamalari o'chirilmadi.").arg(domain), SiteStyleStore::instance().lastError());
                return;
            }
            emit message(tr("%1 asl ko'rinishiga qaytdi").arg(domain));
        }
    });
    connect(exp, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Moslamalarni saqlash"), QDir::home().filePath(QStringLiteral("robin-moslamalar.json")),
            tr("Robin moslamalari (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        const QByteArray data = SiteStyleStore::instance().exportPackage();
        QString err;
        if (data.isEmpty()) {
            QMessageBox::warning(this, tr("Eksport"),
                                 tr("Moslamalarni o'qib bo'lmadi — fayl yozilmadi, oldingi fayl o'zgarmadi."));
            return;
        }
        if (!saveFileAtomically(path, data, &err)) {
            QMessageBox::warning(this, tr("Eksport"),
                                 tr("Faylni yozib bo'lmadi: %1. Oldingi fayl (bo'lsa) o'zgarmadi.").arg(err));
            return;
        }
        emit message(tr("Moslamalar saqlandi: %1").arg(QFileInfo(path).fileName()));
    });
    connect(imp, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Moslamalarni ochish"), QDir::homePath(),
                                                          tr("Robin moslamalari (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, tr("Import"), tr("Faylni ochib bo'lmadi: %1").arg(f.errorString()));
            return;
        }
        // Cheklovdan bir oz ko'p o'qiymiz — katta fayl tekshiruvda rad etiladi.
        const SiteImport data = SiteStyleStore::parsePackage(f.read(2 * 1024 * 1024));
        SiteImportDialog dlg(data, QFileInfo(path).fileName(), this);
        if (dlg.exec() == QDialog::Accepted && data.usable()) {
            const SiteImportResult r = SiteStyleStore::instance().applyImport(data);
            if (!r.ok) {
                notice::failed(this, tr("Import bajarilmadi — hech narsa qo'shilmadi."), r.error);
                return;
            }
            QString text = tr("Import qilindi: %1 ta yangi qoida").arg(r.added);
            if (r.duplicate > 0) {
                text += tr(", %1 ta takror").arg(r.duplicate);
            }
            if (r.rejected > 0) {
                text += tr(", %1 ta chegara sabab olinmadi").arg(r.rejected);
            }
            if (r.addedTemplates > 0) {
                text += tr(", %1 ta shablon").arg(r.addedTemplates);
            }
            emit message(text);
        }
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Moslamalarni o'chirish"),
                    tr("Barcha saytlar asl ko'rinishiga qaytadi, blok shablonlari ham o'chiriladi."), tr("O'chirish"))) {
            if (!SiteStyleStore::instance().clearAll()) {
                notice::failed(this, tr("Sayt moslamalari o'chirilmadi."), SiteStyleStore::instance().lastError());
                return;
            }
            emit message(tr("Sayt moslamalari o'chirildi"));
        }
    });
}

// ------------------------------------------------------------------ Lug'at

void SettingsPage::buildDictionary()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("lugat"), Ic::Dictionary, tr("Lug'at"),
                                 tr("Notanish so'zlarni saqlash, sahifada belgilash va takrorlash"));

    auto all = makeStat(card, tr("so'z lug'atda"));
    auto fresh = makeStat(card, tr("yangi"));
    auto learning = makeStat(card, tr("o'rganyapman"), QStringLiteral("warm"));
    auto known = makeStat(card, tr("bilaman"), QStringLiteral("green"));
    card->addWidget(statRow(card, {all.frame, fresh.frame, learning.frame, known.frame}));
    auto* count = new QLabel(card);
    count->setObjectName(QStringLiteral("DictCount"));
    count->setWordWrap(true);
    count->hide();   // matnli xulosa (ekran o'quvchilar va sinovlar uchun)
    count->setProperty("alwaysHidden", true);
    card->addWidget(count);

    auto* hl = makeToggle(card, s.dictHighlight(), "DictHighlight");
    connect(hl, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setDictHighlight(on); });
    syncOnChange(hl, [hl] { setToggle(hl, Settings::instance().dictHighlight()); });
    card->addToggle(tr("Sahifada lug'atdagi so'zlarni belgilash"),
                    tr("O'rganayotgan so'zlaringiz ostiga nozik chiziq tortiladi, sichqoncha bilan ustiga borsangiz "
                       "izohingiz chiqadi. O'zingiz bilgan so'zlar belgilanmaydi."),
                    hl)
        ->addKeywords(tr("ajratish rang chiziq"));

    auto* exp = makeButton(tr("Eksport (CSV)…"), card, "DictExport");
    exp->setToolTip(tr("Lug'atni CSV faylga saqlash — Excel'da ochiladi"));
    auto* imp = makeButton(tr("Import (CSV)…"), card, "DictImport");
    imp->setToolTip(tr("CSV fayldan so'zlar olish — avval nima qo'shilishi ko'rsatiladi"));
    auto* clear = makeButton(tr("Lug'atni o'chirish"), card, "Danger");
    card->addRow(tr("Lug'atni ko'chirish"), tr("Boshqa kompyuterga yoki Excel'ga."), nullptr)->addKeywords(
        tr("eksport import csv excel"));
    card->addWidget(buttonRow(card, {exp, imp, clear}));
    card->addNote(tr("So'zni belgilang, o'ng tugma → «Lug'atga qo'shish» (Ctrl+Shift+Y). Hammasi shu kompyuterda; "
                     "kiritish maydonlari, maxfiy oyna va to'lov sahifalaridan so'z olinmaydi."));

    auto refresh = [count, all, fresh, learning, known, exp, clear] {
        DictionaryStore& ds = DictionaryStore::instance();
        const int n = ds.count();
        all.value->setText(QString::number(n));
        fresh.value->setText(QString::number(ds.count(0)));
        learning.value->setText(QString::number(ds.count(1)));
        known.value->setText(QString::number(ds.count(2)));
        count->setText(n == 0 ? QObject::tr("Lug'at bo'sh.")
                              : QObject::tr("Lug'atda %1 ta so'z: yangi %2, o'rganyapman %3, bilaman %4.")
                                    .arg(n).arg(ds.count(0)).arg(ds.count(1)).arg(ds.count(2)));
        exp->setEnabled(n > 0);
        clear->setEnabled(n > 0);
    };
    refresh();
    connect(&DictionaryStore::instance(), &DictionaryStore::changed, count, refresh);
    connect(exp, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Lug'atni saqlash"), QDir::home().filePath(QStringLiteral("robin-lugat.csv")), tr("CSV fayl (*.csv)"));
        if (path.isEmpty()) {
            return;
        }
        QString err;
        const QByteArray data = DictionaryStore::instance().exportCsv(&err);
        if (data.isEmpty()) {
            QMessageBox::warning(this, tr("Eksport"), tr("%1 Fayl yozilmadi, oldingi fayl o'zgarmadi.").arg(err));
            return;
        }
        if (!saveFileAtomically(path, data, &err)) {
            QMessageBox::warning(this, tr("Eksport"),
                                 tr("Faylni yozib bo'lmadi: %1. Oldingi fayl (bo'lsa) o'zgarmadi.").arg(err));
            return;
        }
        emit message(tr("Lug'at saqlandi: %1").arg(QFileInfo(path).fileName()));
    });
    connect(imp, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Lug'atni ochish"), QDir::homePath(),
                                                          tr("CSV fayl (*.csv *.txt)"));
        if (path.isEmpty()) {
            return;
        }
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, tr("Import"), tr("Faylni ochib bo'lmadi: %1").arg(f.errorString()));
            return;
        }
        const DictImport data = DictionaryStore::instance().parseCsv(f.read(dict::kMaxImportBytes + 1));
        DictImportDialog dlg(data, QFileInfo(path).fileName(), this);
        if (dlg.exec() == QDialog::Accepted && data.usable()) {
            const int added = DictionaryStore::instance().applyImport(data);
            if (added < 0) {
                notice::failed(this, tr("Import bajarilmadi — hech narsa qo'shilmadi."),
                               tr("Lug'at bazasiga yozib bo'lmadi (fayl band yoki disk to'lgan bo'lishi mumkin)."));
                return;
            }
            emit message(tr("Lug'atga %1 ta so'z qo'shildi").arg(added));
        }
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Lug'atni o'chirish"),
                    tr("Lug'atdagi barcha %1 ta so'z, izoh va misollar o'chiriladi. Buni qaytarib bo'lmaydi — "
                       "kerak bo'lsa avval eksport qiling.").arg(DictionaryStore::instance().count()),
                    tr("O'chirish"))) {
            DictionaryStore::instance().clearAll();
            emit message(tr("Lug'at o'chirildi"));
        }
    });
}

// ------------------------------------------------------------------ Brauzer xotirasi

void SettingsPage::buildMemory()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("xotira"), Ic::Memory, tr("Brauzer xotirasi"),
                                 tr("Siz tanlagan saytlardagi sahifalarni eslab qolib, keyin topib berish"));
    auto* on = makeToggle(card, s.memoryEnabled(), "MemoryEnabled");
    card->addToggle(tr("Sahifalarni eslab qolish"),
                    tr("Faqat «Xotira» panelida ruxsat bergan saytlaringiz. Kirish, to'lov, parol sahifalari va "
                       "maxfiy oyna yozilmaydi."),
                    on);
    auto* days = makeCombo(card, "MemoryDays", 150);
    days->setAccessibleName(tr("Saqlash muddati"));
    days->addItem(tr("30 kun"), 30);
    days->addItem(tr("90 kun"), 90);
    days->addItem(tr("1 yil"), 365);
    days->addItem(tr("Cheklanmagan"), 0);
    days->setCurrentIndex(std::max(0, days->findData(s.memoryDays())));
    card->addRow(tr("Saqlash muddati"), tr("Muddati o'tgan sahifalar o'zi o'chadi."), days);
    auto* size = makeCombo(card, "MemoryMaxMB", 150);
    size->setAccessibleName(tr("Eng ko'p hajm"));
    for (int m : {50, 200, 1000}) {
        size->addItem(tr("%1 MB gacha").arg(m), m);
    }
    size->setCurrentIndex(std::max(0, size->findData(s.memoryMaxMB())));
    card->addRow(tr("Eng ko'p hajm"), tr("Oshib ketsa, eng eskilari o'chadi."), size);
    syncOnChange(on, [on, days, size] {
        setToggle(on, Settings::instance().memoryEnabled());
        setComboData(days, Settings::instance().memoryDays());
        setComboData(size, Settings::instance().memoryMaxMB());
    });
    auto* clear = makeButton(tr("O'chirish"), card, "Danger");
    clear->setAccessibleName(tr("Xotirani butunlay o'chirish"));
    card->addRow(tr("Xotirani butunlay o'chirish"), tr("Sahifalar, o'qilgan joylar va ish guruhlari o'chadi."), clear);
    card->addNote(tr("Hammasi faqat shu kompyuterda saqlanadi va hech qayerga yuborilmaydi."));

    auto enable = [days, size, clear](bool v) {
        days->setEnabled(v);
        size->setEnabled(v);
        // O'chiq xotirada ham guruh yoki ruxsatli sayt qolgan bo'lsa — tozalash mumkin.
        clear->setEnabled(v || MemoryStore::instance().hasAnyData());
    };
    enable(s.memoryEnabled());
    connect(on, &QCheckBox::toggled, this, [enable](bool v) {
        Settings::instance().setMemoryEnabled(v);
        if (v && !MemoryStore::instance().isOpen()) {
            MemoryStore::instance().open();
        }
        enable(v);
    });
    connect(days, &QComboBox::currentIndexChanged, this, [days] {
        Settings::instance().setMemoryDays(days->currentData().toInt());
        if (MemoryStore::instance().isOpen()) {
            MemoryStore::instance().prune();
        }
    });
    connect(size, &QComboBox::currentIndexChanged, this, [size] {
        Settings::instance().setMemoryMaxMB(size->currentData().toInt());
        if (MemoryStore::instance().isOpen()) {
            MemoryStore::instance().prune();
        }
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Xotirani o'chirish"),
                    tr("Eslab qolingan barcha sahifalar, o'qilgan joylar, ish guruhlari va saytlar ro'yxati o'chiriladi."),
                    tr("O'chirish"))) {
            MemoryStore& ms = MemoryStore::instance();
            if (!ms.isOpen() && !ms.open()) {
                notice::failed(this, tr("Brauzer xotirasi tozalanmadi: xotira bazasini ochib bo'lmadi."), ms.lastError());
                return;
            }
            if (!ms.clearAll()) {
                notice::failed(this, tr("Brauzer xotirasi tozalanmadi. Hech narsa o'chirilmadi."), ms.lastError());
                return;
            }
            emit message(ms.lastClearVacuumed() ? tr("Brauzer xotirasi tozalandi")
                                                : tr("Brauzer xotirasi tozalandi (disk fayli keyinroq kichrayadi)"));
        }
    });
}

// ------------------------------------------------------------------ Jonli bosh sahifa

void SettingsPage::buildLive()
{
    Settings& s = Settings::instance();
    SettingsCard* card = addCard(QStringLiteral("jonli"), Ic::Pulse, tr("Jonli bosh sahifa"),
                                 tr("Yangi varaqda kuzatilayotgan narx, kurs va boshqa qiymatlar"), QStringLiteral("green"));
    auto* pause = makeToggle(card, s.livePaused(), "LivePaused");
    connect(pause, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setLivePaused(on); });
    syncOnChange(pause, [pause] { setToggle(pause, Settings::instance().livePaused()); });
    card->addToggle(tr("Tekshiruvni to'xtatib turish"), tr("Hozir ketayotgan bitta tekshiruv tugaydi, yangilari boshlanmaydi. «Hozir yangilash» baribir ishlaydi."), pause);
    auto* notify = makeToggle(card, s.liveSystemNotify(), "LiveSystemNotify");
    connect(notify, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setLiveSystemNotify(on); });
    syncOnChange(notify, [notify] { setToggle(notify, Settings::instance().liveSystemNotify()); });
    card->addToggle(tr("Windows bildirishnomasi"), tr("Faqat Robin oynasi faol bo'lmaganda chiqadi."), notify);
    auto* clear = makeButton(tr("O'chirish"), card, "Danger");
    clear->setAccessibleName(tr("Jonli kartalarni o'chirish"));
    clear->setEnabled(LiveStore::instance().count() > 0);
    connect(&LiveStore::instance(), &LiveStore::changed, clear,
            [clear] { clear->setEnabled(LiveStore::instance().count() > 0); });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Jonli qiymatlarni o'chirish"),
                    tr("Yangi varaqdagi barcha jonli kartalar va ularning oldingi qiymatlari o'chiriladi."),
                    tr("O'chirish"))) {
            if (LiveStore::instance().clear()) {
                emit message(tr("Jonli bosh sahifa tozalandi"));
            } else {
                notice::failed(this, tr("Jonli kartalar o'chirilmadi."), LiveStore::instance().lastError());
            }
        }
    });
    card->addRow(tr("Jonli kartalarni o'chirish"), QString(), clear);
    card->addNote(tr("Qiymat qo'shish: sahifada o'ng tugma → «Bosh sahifaga qo'shish». Eng tez — 15 daqiqada bir "
                     "tekshiriladi. Kirish va to'lov sahifalari kuzatilmaydi."));
}

// ------------------------------------------------------------------ Robin Kids

void SettingsPage::buildKids()
{
    SettingsCard* card = addCard(QStringLiteral("kids"), Ic::Kids, tr("Robin Kids"),
                                 tr("Bolalar uchun alohida, xavfsiz oyna"), QStringLiteral("warm"));
    card->addToggle(tr("Asboblar qatorida «Kids» tugmasi"),
                    tr("O'chirilsa, Robin Kids «…» menyusi va Ctrl+K orqali ochiladi."), [&] {
        auto* t = makeToggle(card, Settings::instance().kidsButton(), "KidsToolbarButton");
        connect(t, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setKidsButton(on); });
        syncOnChange(t, [t] { setToggle(t, Settings::instance().kidsButton()); });
        return t;
    }());
    auto* kids = new KidsSettings(card);
    connect(kids, &KidsSettings::message, this, &SettingsPage::message);
    card->addWidget(kids);
}

// ------------------------------------------------------------------ Maxfiylik

void SettingsPage::buildPrivacy()
{
    SettingsCard* card = addCard(QStringLiteral("maxfiylik"), Ic::Shield, tr("Maxfiylik va tozalash"),
                                 tr("Ruxsatlar va saqlangan ma'lumotlar"), QStringLiteral("violet"));
    card->addRow(tr("Sayt ruxsatlari"),
                 tr("Joylashuv, kamera, mikrofon va bildirishnoma har safar so'raladi. Javob bermasangiz — rad "
                    "etiladi."),
                 makeBadge(tr("Har safar so'raladi"), card, QStringLiteral("green")));
    card->addRow(tr("Telemetriya"), tr("Robin hech narsa yubormaydi. Sertifikat xatolari o'zi qabul qilinmaydi."),
                 makeBadge(tr("Yo'q"), card, QStringLiteral("green")));

    if (maxfiy_) {
        // A07: maxfiy oynada oddiy profilni tozalovchi tugmalar ko'rsatilmaydi — qaysi
        // profilga tegishli ekani chalkashmasin. Oddiy profil o'z oynasidagi Sozlamalardan tozalanadi.
        card->addNote(tr("Bu maxfiy oyna. Uning tarixi, keshi va cookie fayllari oyna yopilganda o'zi o'chadi. "
                         "Oddiy profil ma'lumotlarini oddiy oynadagi Sozlamalar → Maxfiylik bo'limidan tozalang."));
        return;
    }

    auto* hist = makeButton(tr("Tozalash"), card, "Danger");
    hist->setObjectName(QStringLiteral("ClearHistory"));
    hist->setAccessibleName(tr("Oddiy profil tarixini tozalash"));
    card->addRow(tr("Tarix"), tr("Oddiy profilning butun tashriflar tarixi o'chadi."), hist);
    auto* cache = makeButton(tr("Tozalash"), card, "Danger");
    cache->setObjectName(QStringLiteral("ClearCache"));
    cache->setAccessibleName(tr("Oddiy profil keshini tozalash"));
    card->addRow(tr("Kesh"), tr("Oddiy profilda saytlarning vaqtinchalik fayllari o'chadi."), cache);
    auto* cookie = makeButton(tr("O'chirish"), card, "Danger");
    cookie->setObjectName(QStringLiteral("ClearCookies"));
    cookie->setAccessibleName(tr("Oddiy profil cookie fayllarini o'chirish"));
    card->addRow(tr("Cookie fayllar"), tr("Oddiy profilda barcha saytlardagi kirishlar (login) bekor bo'ladi."),
                 cookie);
    connect(hist, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Oddiy profil tarixini tozalash"),
                    tr("Oddiy profilning butun tashriflar tarixi o'chiriladi. Maxfiy oynalarga ta'sir qilmaydi."),
                    tr("O'chirish"))) {
            const int n = Storage::instance().clearVisits();
            if (n < 0) {
                notice::failed(this, tr("Tarix tozalanmadi."), Storage::instance().lastError());
            } else {
                emit message(tr("Tarix tozalandi (%1 ta yozuv)").arg(n));
            }
        }
    });
    connect(cache, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Oddiy profil keshini tozalash"),
                    tr("Oddiy profilda saytlarning vaqtinchalik fayllari o'chiriladi."), tr("O'chirish"))) {
            // J03: tugashini bilsak — tugaganda "tozalandi", bilmasak — "so'rov yuborildi".
            QPointer<SettingsPage> self(this);
            auto* pm = &ProfileManager::instance();
            QObject* guard = new QObject(this);
            connect(pm, &ProfileManager::cacheCleared, guard, [self, guard] {
                if (self) {
                    emit self->message(tr("Kesh tozalandi"));
                }
                guard->deleteLater();
            });
            if (pm->clearCache()) {
                emit message(tr("Keshni tozalash boshlandi…"));
            } else {
                guard->deleteLater();
                emit message(tr("Keshni tozalash so'rovi yuborildi"));
            }
        }
    });
    connect(cookie, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Oddiy profil cookie fayllarini o'chirish"),
                    tr("Oddiy profilda barcha saytlardagi kirishlar (login) bekor bo'ladi."), tr("O'chirish"))) {
            ProfileManager::instance().clearCookies();
            emit message(tr("Cookie fayllarni o'chirish so'rovi yuborildi"));
        }
    });
}

} // namespace robin
