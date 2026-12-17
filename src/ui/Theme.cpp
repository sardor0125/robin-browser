#include "Theme.h"

#include <QApplication>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>

namespace robin {

namespace {

// Topshiriqdagi rang jadvali.
Palette darkPalette()
{
    Palette p;
    p.qorongi = true;
    p.asosiySirt = QColor("#0B0E16");
    p.ikkinchiSirt = QColor("#171D2C");
    p.uchinchiSirt = QColor("#1F2638");
    p.bosilgan = QColor("#262F45");
    p.matn = QColor("#F4F7FF");
    p.yordamchiMatn = QColor("#AAB5CB");
    p.ochiqMatn = QColor("#6B768C");
    p.urgu = QColor("#669EFF");
    p.faolVaraq = QColor("#1F55D6");
    p.faolVaraqMatn = QColor("#FFFFFF");
    p.chegara = QColor("#30394C");
    p.iliq = QColor("#FF6B2C");
    p.xato = QColor("#FF7A7A");
    p.muvaffaqiyat = QColor("#5BD69A");
    p.maxfiy = QColor("#B58CFF");
    return p;
}

Palette lightPalette()
{
    Palette p;
    p.qorongi = false;
    p.asosiySirt = QColor("#F6F8FC");
    p.ikkinchiSirt = QColor("#FFFFFF");
    p.uchinchiSirt = QColor("#E9EEF7");
    p.bosilgan = QColor("#DCE4F2");
    p.matn = QColor("#14223A");
    p.yordamchiMatn = QColor("#52627A");
    p.ochiqMatn = QColor("#8A97AC");
    p.urgu = QColor("#1754D1");
    p.faolVaraq = QColor("#1754D1");
    p.faolVaraqMatn = QColor("#FFFFFF");
    p.chegara = QColor("#D8E0ED");
    p.iliq = QColor("#E2531A");
    p.xato = QColor("#C62828");
    p.muvaffaqiyat = QColor("#1B7F4B");
    p.maxfiy = QColor("#6B3FD1");
    return p;
}

QColor mix(const QColor& a, const QColor& b, double t)
{
    return QColor::fromRgbF(a.redF() * (1 - t) + b.redF() * t, a.greenF() * (1 - t) + b.greenF() * t,
                            a.blueF() * (1 - t) + b.blueF() * t, 1.0);
}

} // namespace

Theme& Theme::instance()
{
    static Theme t;
    return t;
}

Theme::Theme()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (mode_ == ThemeMode::Tizim) {
            rebuild();
        }
    });
#endif
    rebuild();
}

QString Theme::modeKey(ThemeMode m)
{
    switch (m) {
    case ThemeMode::Tizim: return QStringLiteral("system");
    case ThemeMode::Yorug: return QStringLiteral("light");
    case ThemeMode::Qorongi: return QStringLiteral("dark");
    }
    return QStringLiteral("dark");
}

ThemeMode Theme::modeFromKey(const QString& key)
{
    if (key == QLatin1String("system")) {
        return ThemeMode::Tizim;
    }
    if (key == QLatin1String("light")) {
        return ThemeMode::Yorug;
    }
    return ThemeMode::Qorongi;
}

void Theme::setMode(ThemeMode mode)
{
    if (mode_ == mode) {
        return;
    }
    mode_ = mode;
    rebuild();
}

void Theme::setReduceMotion(bool on)
{
    if (reduceMotion_ == on) {
        return;
    }
    reduceMotion_ = on;
    emit changed();
}

bool Theme::systemIsDark() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme != Qt::ColorScheme::Unknown) {
        return scheme == Qt::ColorScheme::Dark;
    }
#endif
    // Eski Qt: tizim palitrasining yorqinligiga qaraymiz.
    const QColor win = QGuiApplication::palette().color(QPalette::Window);
    return win.lightness() < 128;
}

bool Theme::isDark() const
{
    switch (mode_) {
    case ThemeMode::Tizim: return systemIsDark();
    case ThemeMode::Yorug: return false;
    case ThemeMode::Qorongi: return true;
    }
    return true;
}

void Theme::rebuild()
{
    palette_ = isDark() ? darkPalette() : lightPalette();
    if (qApp) {
        QPalette pal;
        pal.setColor(QPalette::Window, palette_.asosiySirt);
        pal.setColor(QPalette::WindowText, palette_.matn);
        pal.setColor(QPalette::Base, palette_.ikkinchiSirt);
        pal.setColor(QPalette::AlternateBase, palette_.uchinchiSirt);
        pal.setColor(QPalette::Text, palette_.matn);
        pal.setColor(QPalette::PlaceholderText, palette_.yordamchiMatn);
        pal.setColor(QPalette::Button, palette_.ikkinchiSirt);
        pal.setColor(QPalette::ButtonText, palette_.matn);
        pal.setColor(QPalette::Highlight, palette_.faolVaraq);
        pal.setColor(QPalette::HighlightedText, palette_.faolVaraqMatn);
        pal.setColor(QPalette::ToolTipBase, palette_.ikkinchiSirt);
        pal.setColor(QPalette::ToolTipText, palette_.matn);
        pal.setColor(QPalette::Link, palette_.urgu);
        pal.setColor(QPalette::Disabled, QPalette::Text, palette_.ochiqMatn);
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, palette_.ochiqMatn);
        pal.setColor(QPalette::Disabled, QPalette::WindowText, palette_.ochiqMatn);
        QApplication::setPalette(pal);
    }
    emit changed();
}

QFont Theme::uiFont(int pixelSize, int weight) const
{
    static const QStringList oilalar = [] {
        QStringList natija;
        const QStringList mavjud = QFontDatabase::families();
        for (const QString& nom : {QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI Variable"),
                                   QStringLiteral("Segoe UI"), QStringLiteral("Noto Sans"),
                                   QStringLiteral("Inter"), QStringLiteral("DejaVu Sans")}) {
            if (mavjud.contains(nom)) {
                natija << nom;
            }
        }
        return natija;
    }();
    QFont f;
    if (!oilalar.isEmpty()) {
        f.setFamilies(oilalar);
    }
    f.setPixelSize(pixelSize);
    f.setWeight(static_cast<QFont::Weight>(weight));
    f.setHintingPreference(QFont::PreferVerticalHinting);
    return f;
}

QString Theme::styleSheet(bool maxfiy) const
{
    const Palette& p = palette_;
    const QColor urgu = maxfiy ? p.maxfiy : p.urgu;
    const QColor faol = maxfiy ? mix(p.maxfiy, p.asosiySirt, p.qorongi ? 0.35 : 0.05) : p.faolVaraq;
    const QColor urguYumshoq = mix(urgu, p.asosiySirt, p.qorongi ? 0.78 : 0.86);
    const QColor urguChegara = mix(urgu, p.asosiySirt, p.qorongi ? 0.35 : 0.25);

    QString s = QStringLiteral(R"(
* { outline: none; }
QWidget { color: %matn%; }
QWidget#RobinRoot, QWidget#Sidebar, QWidget#Toolbar { background: %sirt%; }
QWidget#Sidebar { border-right: 1px solid %chegara%; }
QWidget#Toolbar { border-bottom: 1px solid %chegara%; }
QWidget#ContentArea { background: %sirt%; }

QToolTip { background: %sirt2%; color: %matn%; border: 1px solid %chegara%; border-radius: 6px; padding: 4px 8px; }

/* Ikonka tugmalari */
QToolButton { background: transparent; border: none; border-radius: 10px; padding: 6px; color: %matn%; }
QToolButton:hover { background: %sirt3%; }
QToolButton:pressed { background: %bosilgan%; }
QToolButton:focus { border: 2px solid %urgu%; }
QToolButton:disabled { color: %ochiq%; }
QToolButton::menu-indicator { image: none; width: 0; }

/* «+ Yangi varaq» */
QPushButton#NewTabButton { background: %sirt2%; border: 1px solid %chegara%; border-radius: 12px; padding: 0 12px;
    text-align: left; font-size: 15px; color: %matn%; min-height: 38px; max-height: 38px; }
QPushButton#NewTabButton:hover { background: %sirt3%; }
QPushButton#NewTabButton:pressed { background: %bosilgan%; }
QPushButton#NewTabButton:focus { border: 2px solid %urgu%; }

/* Pastki menyu */
QPushButton#NavButton { background: transparent; border: none; border-radius: 10px; padding: 0 10px; text-align: left;
    font-size: 15px; color: %matn%; min-height: 40px; max-height: 40px; }
QPushButton#NavButton:hover { background: %sirt3%; }
QPushButton#NavButton:checked { background: %urguYumshoq%; color: %matn%; }
QPushButton#NavButton:focus { border: 2px solid %urgu%; }

/* Manzil satri */
QFrame#AddressFrame { background: %sirt2%; border: 1px solid %chegara%; border-radius: 19px; }
QFrame#AddressFrame[focused="true"] { border: 2px solid %urgu%; }
QLineEdit#AddressEdit { background: transparent; border: none; font-size: 15px; color: %matn%; selection-background-color: %faol%; }

/* Robin Focus */
QToolButton#FocusButton { border: 1px solid %urguChegara%; border-radius: 10px; padding: 6px 12px; font-size: 14px; font-weight: 600; }
QToolButton#FocusButton:hover { background: %sirt3%; }
QToolButton#FocusButton[active="true"] { background: %urguYumshoq%; border: 2px solid %urgu%; color: %matn%; font-weight: 600; }
QToolButton#FocusButton:focus { border: 2px solid %urgu%; }

/* Yangi varaq sahifasi */
QFrame#NtpSearch { background: rgba(%qidiruvRgb%); border: 1px solid %ntpChegara%; border-radius: 28px; }
QFrame#NtpSearch[focused="true"] { border: 2px solid %urgu%; }
QLineEdit#NtpSearchEdit { background: transparent; border: none; font-size: 18px; color: %ntpMatn%; selection-background-color: %faol%; }
QLabel#NtpHint { color: %ntpYordamchi%; font-size: 14px; }
QToolButton#QuickLink { background: transparent; border: none; border-radius: 14px; padding: 4px; color: %ntpMatn%; font-size: 14px; }
QToolButton#QuickLink:hover { background: rgba(%hoverRgb%); }
QToolButton#QuickLink:focus { border: 2px solid %urgu%; }
QToolButton#NtpCustomize { background: rgba(%qidiruvRgb%); border: 1px solid %ntpChegara%; border-radius: 12px; color: %ntpMatn%; }
QFrame#ResumeBar { background: rgba(%qidiruvRgb%); border: 1px solid %ntpChegara%; border-radius: 14px; }
QLabel#ResumeText { color: %ntpMatn%; font-size: 14px; }
QPushButton#ResumeButton { background: %faol%; color: %faolMatn%; border: none; border-radius: 10px; padding: 0 14px; font-weight: 600; min-height: 32px; max-height: 32px; }
QPushButton#ResumeButton:focus { border: 2px solid %matn%; }
QToolButton#ResumeClose { color: %ntpYordamchi%; }

/* Yordamchi panel, palitra, qidiruv qatori */
QFrame#SidePanel, QFrame#Palette, QFrame#FindBar, QFrame#PermissionBar, QFrame#Toast {
    background: %sirt2%; border: 1px solid %chegara%; border-radius: 14px; }
QLabel#PanelTitle { font-size: 18px; font-weight: 600; }
QFrame#MemoryCard { background: transparent; border: 1px solid transparent; border-radius: 10px; }
QFrame#MemoryCard:hover { background: %sirt3%; }
QFrame#MemoryCard:focus { border: 2px solid %urgu%; }
QFrame#MemorySite { background: %sirt%; border: 1px solid %chegara%; border-radius: 12px; }
QLabel#Muted, QLabel#SectionLabel { color: %yordamchi%; }
QLabel#DictNoTranslate { color: %ochiq%; font-size: 12px; }
QPushButton#DictFilter { background: transparent; border: 1px solid %chegara%; border-radius: 13px; padding: 4px 11px; color: %yordamchi%; }
QPushButton#DictFilter:hover { color: %matn%; border-color: %yordamchi%; }
QPushButton#DictFilter:checked { background: %faol%; border-color: %faol%; color: %faolMatn%; font-weight: 600; }
QPushButton#DictFilter:focus { border: 2px solid %urgu%; }
QLabel#DictReviewInfo { color: %yordamchi%; }
QFrame#ReviewCard { background: %sirt%; border: 1px solid %chegara%; border-radius: 16px; }
QFrame#ReviewAnswer { background: %sirt3%; border: none; border-radius: 12px; }
QLabel#ReviewContext, QLabel#ReviewCounter, QLabel#ReviewSummary { color: %yordamchi%; }
QLabel#ReviewContext { font-size: 14px; }
QLabel#ReviewSummary { font-size: 14px; }
QLabel#ReviewNote[empty="true"] { color: %yordamchi%; font-size: 14px; }
QLabel#DictContextText { color: %yordamchi%; }
QPushButton#DictChip { background: %urguYumshoq%; border: 1px solid %urguChegara%; border-radius: 13px; padding: 3px 10px; color: %matn%; }
QPushButton#DictChip[level="1"] { background: %iliqYumshoq%; border: 1px solid %iliqChegara%; }
QPushButton#DictChip[level="2"] { background: %yashilYumshoq%; border: 1px solid %yashilChegara%; }
QPushButton#DictChip:hover { border: 1px solid %matn%; }
QPushButton#DictChip:focus { border: 2px solid %urgu%; }
QLabel#DictLevelBadge { background: %urguYumshoq%; border: 1px solid %urguChegara%; border-radius: 9px; padding: 1px 8px; font-size: 12px; color: %matn%; }
QLabel#DictLevelBadge[level="1"] { background: %iliqYumshoq%; border: 1px solid %iliqChegara%; }
QLabel#DictLevelBadge[level="2"] { background: %yashilYumshoq%; border: 1px solid %yashilChegara%; }
QLabel#SectionLabel { font-size: 12px; font-weight: 600; letter-spacing: 0.4px; }
QFrame#EditBar { background: %sirt2%; border: none; border-bottom: 1px solid %chegara%; border-top: 2px solid %urgu%; }
QPushButton#MenuButton::menu-indicator { image: none; width: 0; }
QLabel#EditTitle { font-size: 15px; font-weight: 600; }
QLabel#EditStatus { color: %yordamchi%; }
QLabel#EditStatus[error="true"] { color: %xato%; }
QLabel#ErrorTitle { font-size: 22px; font-weight: 600; }
QLabel#ErrorText { color: %yordamchi%; font-size: 15px; }

QLineEdit { background: %sirt%; border: 1px solid %chegara%; border-radius: 10px; padding: 7px 10px; color: %matn%;
    selection-background-color: %faol%; }
QLineEdit:focus { border: 2px solid %urgu%; }
QLineEdit#PaletteEdit { font-size: 16px; padding: 10px 12px; border-radius: 12px; }

QPushButton { background: %sirt3%; border: 1px solid %chegara%; border-radius: 10px; padding: 7px 14px; color: %matn%; }
QPushButton:hover { background: %bosilgan%; }
QPushButton:focus { border: 2px solid %urgu%; }
QPushButton:disabled { color: %ochiq%; }
QPushButton#Primary { background: %faol%; color: %faolMatn%; border: none; font-weight: 600; }
QPushButton#Primary:hover { background: %faolHover%; }
QPushButton#Primary:focus { border: 2px solid %matn%; }
QPushButton#Primary:disabled { background: %sirt3%; color: %ochiq%; }
QPushButton#Danger { color: %xato%; }

QListWidget, QListView, QTreeWidget { background: transparent; border: none; color: %matn%; }
QListWidget::item, QTreeWidget::item { border-radius: 8px; padding: 6px 8px; }
QListWidget::item:hover, QTreeWidget::item:hover { background: %sirt3%; }
QListWidget::item:selected, QTreeWidget::item:selected { background: %urguYumshoq%; color: %matn%; }

QComboBox { background: %sirt%; border: 1px solid %chegara%; border-radius: 10px; padding: 6px 28px 6px 10px; color: %matn%; }
QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: center right; width: 26px; border: none; background: transparent; }
QComboBox::down-arrow { image: url(:/robin/ui/chevron_%chevron%.svg); width: 12px; height: 12px; }
QComboBox::down-arrow:on { top: 1px; }
QComboBox:focus { border: 2px solid %urgu%; }
QComboBox QAbstractItemView { background: %sirt2%; border: 1px solid %chegara%; selection-background-color: %urguYumshoq%; color: %matn%; }
/* Hududdan olish (Alt+C) */
QTabWidget#CaptureTabs::pane { border: 1px solid %chegara%; border-radius: 10px; background: %sirt%; top: -1px; }
QTabWidget#CaptureTabs QTabBar::tab { background: transparent; border: 1px solid transparent; border-radius: 8px;
    padding: 6px 14px; margin: 0 4px 6px 0; color: %yordamchi%; }
QTabWidget#CaptureTabs QTabBar::tab:hover { background: %sirt3%; color: %matn%; }
QTabWidget#CaptureTabs QTabBar::tab:selected { background: %urguYumshoq%; border: 1px solid %urguChegara%; color: %matn%; font-weight: 600; }
QTabWidget#CaptureTabs QTabBar:focus { outline: none; }
QPlainTextEdit#CaptureText, QPlainTextEdit#CaptureLatex { background: %sirt%; border: none; color: %matn%;
    selection-background-color: %faol%; selection-color: %faolMatn%; padding: 6px; }
QTableWidget#CaptureTable { background: %sirt%; border: none; color: %matn%; gridline-color: %chegara%;
    selection-background-color: %urguYumshoq%; selection-color: %matn%; }
QTableWidget#CaptureTable QHeaderView::section { background: %sirt2%; color: %yordamchi%; border: none;
    border-right: 1px solid %chegara%; border-bottom: 1px solid %chegara%; padding: 4px 6px; }
QTableWidget#CaptureTable QTableCornerButton::section { background: %sirt2%; border: none; }
QDialog#CaptureDialog QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QDialog#CaptureDialog QScrollBar::handle:horizontal { background: %chegara%; border-radius: 4px; min-width: 24px; }
QDialog#CaptureDialog QScrollBar::handle:horizontal:hover { background: %ochiq%; }
QFrame#CaptureColorRow { background: transparent; border: 1px solid %chegara%; border-radius: 10px; }
QLabel#CaptureHex { font-weight: 600; }
QLabel#CaptureSkipped, QLabel#CaptureSource { color: %yordamchi%; }
QCheckBox { spacing: 8px; }
QCheckBox:disabled { color: %ochiq%; }
QSpinBox { background: %sirt%; border: 1px solid %chegara%; border-radius: 10px; padding: 5px 8px; color: %matn%; }

QMenu { background: %sirt2%; border: 1px solid %chegara%; border-radius: 12px; padding: 6px; }
QMenu::item { padding: 7px 28px 7px 12px; border-radius: 8px; }
QMenu::item:selected { background: %sirt3%; }
QMenu::item:disabled { color: %ochiq%; }
QMenu::separator { height: 1px; background: %chegara%; margin: 6px 8px; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: %chegara%; border-radius: 4px; min-height: 24px; }
QScrollBar::handle:vertical:hover { background: %ochiq%; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QScrollBar:horizontal { height: 0; }

QDialog { background: %sirt2%; }
QProgressBar { background: %sirt3%; border: none; border-radius: 3px; height: 6px; text-align: center; }
QProgressBar::chunk { background: %urgu%; border-radius: 3px; }

/* ---- Sozlamalar oynasi (ui/SettingsPage, ui/SettingsKit) ---- */
QScrollArea#SettingsScroll, QScrollArea#SettingsScroll > QWidget#qt_scrollarea_viewport, QWidget#SettingsHolder { background: transparent; }
QLineEdit#SettingsSearch { background: %sirt2%; border-radius: 12px; padding: 9px 12px; font-size: 14px; }
QPushButton#SettingsNavButton { text-align: left; padding: 8px 12px; border: none; border-radius: 10px;
    background: transparent; color: %yordamchi%; font-size: 13px; }
QPushButton#SettingsNavButton:hover { background: %sirt2%; color: %matn%; }
QPushButton#SettingsNavButton:checked { background: %urguYumshoq%; color: %matn%; font-weight: 600; }
QPushButton#SettingsNavButton:focus { border: 2px solid %urgu%; }
QFrame#SettingsCard { background: %sirt2%; border: 1px solid %chegara%; border-radius: 16px; }
QLabel#CardTitle { font-size: 16px; font-weight: 600; }
QLabel#CardSubtitle { color: %yordamchi%; font-size: 12px; }
QLabel#CardIcon { background: %urguYumshoq%; border: 1px solid %urguChegara%; border-radius: 11px; }
QLabel#CardIcon[tone="warm"] { background: %iliqYumshoq%; border-color: %iliqChegara%; }
QLabel#CardIcon[tone="green"] { background: %yashilYumshoq%; border-color: %yashilChegara%; }
QLabel#CardIcon[tone="violet"] { background: %binafshaYumshoq%; border-color: %binafshaChegara%; }
QFrame#SettingRow { background: transparent; border: none; border-top: 1px solid %chegaraYumshoq%; }
QFrame#SettingRow[first="true"] { border-top: none; }
QLabel#SettingTitle { font-size: 14px; }
QLabel#SettingDesc, QLabel#CardNote, QLabel#FocusHint { color: %yordamchi%; font-size: 12px; }
QLabel#CardNote { padding: 2px 0 12px 0; }
QFrame#Segmented { background: %sirt%; border: 1px solid %chegara%; border-radius: 10px; }
QPushButton#SegmentButton { background: transparent; border: none; border-radius: 7px; padding: 5px 12px;
    color: %yordamchi%; min-height: 0; }
QPushButton#SegmentButton:hover { color: %matn%; background: %sirt3%; }
QPushButton#SegmentButton:checked { background: %faol%; color: %faolMatn%; font-weight: 600; }
QPushButton#SegmentButton:focus { border: 2px solid %urgu%; }
QLabel#Badge { background: %urguYumshoq%; border: 1px solid %urguChegara%; border-radius: 10px; padding: 2px 10px; font-size: 12px; }
QLabel#Badge[tone="warm"] { background: %iliqYumshoq%; border-color: %iliqChegara%; }
QLabel#Badge[tone="green"] { background: %yashilYumshoq%; border-color: %yashilChegara%; }
QFrame#StatTile { background: %sirt%; border: 1px solid %chegara%; border-radius: 12px; }
QLabel#StatValue { font-size: 20px; font-weight: 600; color: %urgu%; }
QFrame#StatTile[tone="warm"] QLabel#StatValue { color: %iliq%; }
QFrame#StatTile[tone="green"] QLabel#StatValue { color: %yashil%; }
QLabel#StatCaption { color: %yordamchi%; font-size: 12px; }
QLabel#SettingTitle:disabled, QLabel#SettingDesc:disabled, QLabel#FocusHint:disabled { color: %ochiq%; }
/* Robin Focus oynachasi (ui/FocusPopup) */
QFrame#FocusPopup { background: %sirt2%; border: 1px solid %chegara%; border-radius: 16px; }
QFrame#FocusOptions { background: %sirt%; border: 1px solid %chegara%; border-radius: 12px; }
QFrame#FocusOptionRow { background: transparent; border: none; border-top: 1px solid %chegaraYumshoq%; }
QFrame#FocusOptionRow[first="true"] { border-top: none; }
QLabel#FocusCount { background: %urguYumshoq%; border: 1px solid %urguChegara%; border-radius: 10px; padding: 0 7px;
    font-size: 12px; font-weight: 600; }
QLabel#FocusStatus { color: %yordamchi%; font-size: 13px; }
QLabel#FocusStatus[on="true"] { color: %matn%; }
)");

    const bool d = p.qorongi;
    // Yangi varaq foni doim to'q (fon rasmi) yoki yorug' rejimda och gradient.
    const QString ntpMatn = d ? QStringLiteral("#F4F7FF") : p.matn.name();
    const QString ntpYordamchi = d ? QStringLiteral("#C3CCDD") : p.yordamchiMatn.name();
    const QString qidiruvRgb = d ? QStringLiteral("23,29,44,222") : QStringLiteral("255,255,255,236");
    const QString hoverRgb = d ? QStringLiteral("255,255,255,20") : QStringLiteral("20,34,58,16");
    const QString ntpChegara = d ? QStringLiteral("#3A4560") : p.chegara.name();

    s.replace(QLatin1String("%chevron%"), d ? QStringLiteral("dark") : QStringLiteral("light"));
    s.replace(QLatin1String("%matn%"), p.matn.name());
    s.replace(QLatin1String("%sirt%"), p.asosiySirt.name());
    s.replace(QLatin1String("%sirt2%"), p.ikkinchiSirt.name());
    s.replace(QLatin1String("%sirt3%"), p.uchinchiSirt.name());
    s.replace(QLatin1String("%bosilgan%"), p.bosilgan.name());
    s.replace(QLatin1String("%chegara%"), p.chegara.name());
    s.replace(QLatin1String("%yordamchi%"), p.yordamchiMatn.name());
    s.replace(QLatin1String("%ochiq%"), p.ochiqMatn.name());
    s.replace(QLatin1String("%urguYumshoq%"), urguYumshoq.name());
    s.replace(QLatin1String("%iliqYumshoq%"), mix(p.iliq, p.asosiySirt, d ? 0.80 : 0.86).name());
    s.replace(QLatin1String("%iliqChegara%"), mix(p.iliq, p.asosiySirt, d ? 0.55 : 0.6).name());
    s.replace(QLatin1String("%yashilYumshoq%"), mix(p.muvaffaqiyat, p.asosiySirt, d ? 0.80 : 0.86).name());
    s.replace(QLatin1String("%yashilChegara%"), mix(p.muvaffaqiyat, p.asosiySirt, d ? 0.55 : 0.6).name());
    s.replace(QLatin1String("%urguChegara%"), urguChegara.name());
    s.replace(QLatin1String("%binafshaYumshoq%"), mix(p.maxfiy, p.asosiySirt, d ? 0.80 : 0.88).name());
    s.replace(QLatin1String("%binafshaChegara%"), mix(p.maxfiy, p.asosiySirt, d ? 0.55 : 0.62).name());
    s.replace(QLatin1String("%chegaraYumshoq%"), mix(p.chegara, p.ikkinchiSirt, 0.45).name());
    s.replace(QLatin1String("%iliq%"), (d ? p.iliq : p.iliq.darker(108)).name());
    s.replace(QLatin1String("%yashil%"), p.muvaffaqiyat.name());
    s.replace(QLatin1String("%urgu%"), urgu.name());
    s.replace(QLatin1String("%faolHover%"), faol.lighter(112).name());
    s.replace(QLatin1String("%faolMatn%"), p.faolVaraqMatn.name());
    s.replace(QLatin1String("%faol%"), faol.name());
    s.replace(QLatin1String("%xato%"), p.xato.name());
    s.replace(QLatin1String("%ntpMatn%"), ntpMatn);
    s.replace(QLatin1String("%ntpYordamchi%"), ntpYordamchi);
    s.replace(QLatin1String("%qidiruvRgb%"), qidiruvRgb);
    s.replace(QLatin1String("%hoverRgb%"), hoverRgb);
    s.replace(QLatin1String("%ntpChegara%"), ntpChegara);
    return s;
}

} // namespace robin
