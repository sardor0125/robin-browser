#include "SiteEditBar.h"

#include "Icons.h"
#include "SiteDialogs.h"
#include "SiteEditor.h"
#include "SiteStyleStore.h"

#include <QColorDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

namespace robin {

namespace {

// Oddiy oqim joylashuvi: elementlar sig'masa keyingi qatorga o'tadi.
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent) : QLayout(parent) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override
    {
        while (QLayoutItem* it = takeAt(0)) {
            delete it;
        }
    }
    void addItem(QLayoutItem* item) override { items_.append(item); }
    int count() const override { return items_.size(); }
    QLayoutItem* itemAt(int i) const override { return items_.value(i); }
    QLayoutItem* takeAt(int i) override { return (i >= 0 && i < items_.size()) ? items_.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return place(QRect(0, 0, w, 0), false); }
    void setGeometry(const QRect& r) override
    {
        QLayout::setGeometry(r);
        place(r, true);
    }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
        QSize s;
        for (QLayoutItem* it : items_) {
            s = s.expandedTo(it->minimumSize());
        }
        return s;
    }

private:
    int place(const QRect& r, bool apply) const
    {
        const int gap = 6;
        int x = r.x(), y = r.y(), line = 0;
        for (QLayoutItem* it : items_) {
            if (it->widget() && !it->widget()->isVisibleTo(parentWidget())) {
                continue;
            }
            const QSize sz = it->sizeHint();
            if (x > r.x() && x + sz.width() > r.right() + 1) {
                x = r.x();
                y += line + gap;
                line = 0;
            }
            if (apply) {
                it->setGeometry(QRect(QPoint(x, y), sz));
            }
            x += sz.width() + gap;
            line = std::max(line, sz.height());
        }
        return y + line - r.y();
    }
    QList<QLayoutItem*> items_;
};

QIcon swatch(const QString& fg, const QString& bg)
{
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(0x8a, 0x94, 0xa3), 1));
    p.setBrush(bg.isEmpty() ? QColor(Qt::white) : QColor(bg));
    p.drawRoundedRect(QRectF(0.5, 0.5, 15, 15), 3, 3);
    if (!fg.isEmpty()) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(fg));
        p.drawRoundedRect(QRectF(4, 4, 8, 8), 2, 2);
    }
    return QIcon(pm);
}

} // namespace

SiteEditBar::SiteEditBar(QWidget* parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("EditBar"));
    setAccessibleName(tr("Saytni moslash paneli"));
    setFocusPolicy(Qt::StrongFocus);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(16, 8, 10, 10);
    v->setSpacing(6);
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Maximum);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);

    auto* top = new QHBoxLayout();
    top->setSpacing(8);
    auto* title = new QLabel(tr("Saytni moslash"), this);
    title->setObjectName(QStringLiteral("EditTitle"));
    site_ = new QLabel(this);
    site_->setObjectName(QStringLiteral("Muted"));
    save_ = new QPushButton(tr("Saqlash"), this);
    save_->setObjectName(QStringLiteral("Primary"));
    save_->setToolTip(tr("O'zgarishlarni shu sayt uchun saqlash (Ctrl+S)"));
    save_->setShortcut(QKeySequence(QStringLiteral("Ctrl+S")));
    close_ = new QToolButton(this);
    close_->setIcon(Icons::get(Ic::Close));
    close_->setToolTip(tr("Yopish (Esc)"));
    close_->setAccessibleName(tr("Moslash rejimini yopish"));
    selection_ = new QLabel(this);
    selection_->setWordWrap(true);
    selection_->setObjectName(QStringLiteral("EditSelection"));
    top->addWidget(title);
    top->addWidget(site_);
    top->addSpacing(10);
    top->addWidget(selection_, 1);
    top->addWidget(save_);
    top->addWidget(close_);
    v->addLayout(top);

    auto* actions = new QWidget(this);
    auto* flow = new FlowLayout(actions);
    auto mk = [&](const QString& text, const QString& tip) {
        auto* b = new QPushButton(text, actions);
        b->setToolTip(tip);
        flow->addWidget(b);
        return b;
    };
    hide_ = mk(tr("Yashirish"), tr("Tanlangan elementni faqat siz uchun yashirish"));
    color_ = mk(tr("Rang ▾"), tr("Matn yoki fon rangini o'zgartirish"));
    highlight_ = mk(tr("Ajratish"), tr("Tanlangan blokni sariq ramka bilan ajratib ko'rsatish"));
    block_ = mk(tr("Blok qo'shish…"), tr("Eslatma, sarlavha yoki ajratgich qo'shish"));
    parent_ = mk(tr("Kattaroq blok"), tr("Tanlovni atrofidagi blokka kengaytirish"));
    undo_ = mk(tr("Ortga"), tr("Oxirgi o'zgarishni bekor qilish (Ctrl+Z)"));
    undo_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Z")));
    rules_ = mk(tr("Qoidalar ▾"), tr("Shu saytdagi o'zgarishlar ro'yxati"));
    reset_ = mk(tr("Asliga qaytarish"), tr("Shu saytdagi barcha o'zgarishlarni olib tashlash"));
    reset_->setObjectName(QStringLiteral("Danger"));
    v->addWidget(actions);

    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("EditStatus"));
    status_->setWordWrap(true);
    status_->setAccessibleName(tr("Holat"));
    status_->hide();
    v->addWidget(status_);

    colorMenu_ = new QMenu(this);
    rulesMenu_ = new QMenu(this);
    connect(colorMenu_, &QMenu::aboutToShow, this, &SiteEditBar::fillColorMenu);
    connect(rulesMenu_, &QMenu::aboutToShow, this, &SiteEditBar::fillRulesMenu);
    color_->setMenu(colorMenu_);
    rules_->setMenu(rulesMenu_);
    color_->setObjectName(QStringLiteral("MenuButton"));
    rules_->setObjectName(QStringLiteral("MenuButton"));

    connect(save_, &QPushButton::clicked, this, [this] {
        if (editor_) {
            editor_->save();
        }
    });
    connect(close_, &QToolButton::clicked, this, &SiteEditBar::closeClicked);
    connect(hide_, &QPushButton::clicked, this, [this] {
        if (editor_) {
            editor_->hideSelected();
        }
    });
    connect(highlight_, &QPushButton::clicked, this, [this] {
        if (editor_) {
            editor_->highlightSelected();
        }
    });
    connect(block_, &QPushButton::clicked, this, &SiteEditBar::openBlockDialog);
    connect(parent_, &QPushButton::clicked, this, [this] {
        if (editor_) {
            editor_->selectParent();
        }
    });
    connect(undo_, &QPushButton::clicked, this, [this] {
        if (editor_) {
            editor_->undo();
        }
    });
    connect(reset_, &QPushButton::clicked, this, [this] {
        if (editor_) {
            editor_->resetSite();
        }
    });
    hide();
}

void SiteEditBar::attach(SiteEditor* editor)
{
    if (editor_) {
        disconnect(editor_, nullptr, this, nullptr);
    }
    editor_ = editor;
    status_->clear();
    status_->hide();
    if (!editor) {
        hide();
        return;
    }
    connect(editor, &SiteEditor::selectionChanged, this, &SiteEditBar::refresh);
    connect(editor, &SiteEditor::draftChanged, this, &SiteEditBar::refresh);
    connect(editor, &SiteEditor::message, this, &SiteEditBar::showMessage);
    site_->setText(editor->domain());
    refresh();
    show();
}

void SiteEditBar::refresh()
{
    if (!editor_) {
        return;
    }
    const bool sel = editor_->hasSelection();
    if (!editor_->selectionReason().isEmpty()) {
        selection_->setText(tr("Tanlangan: %1 — bu qismni o'zgartirib bo'lmaydi.").arg(editor_->selectionLabel()));
    } else if (sel) {
        selection_->setText(tr("Tanlangan: %1").arg(editor_->selectionLabel()));
    } else {
        selection_->setText(tr("Sahifadagi elementni bosing — u sariq ramka bilan belgilanadi. Havolalar bu rejimda ochilmaydi."));
    }
    for (QPushButton* b : {hide_, color_, highlight_, block_}) {
        b->setEnabled(sel);
    }
    parent_->setEnabled(sel || !editor_->selectionReason().isEmpty());
    undo_->setEnabled(editor_->canUndo());
    const int n = editor_->draft().size();
    rules_->setText(n ? tr("Qoidalar (%1) ▾").arg(n) : tr("Qoidalar ▾"));
    reset_->setEnabled(n > 0);
    save_->setEnabled(editor_->dirty());
    save_->setText(editor_->dirty() ? tr("Saqlash") : tr("Saqlangan"));
    site_->setText(editor_->domain());
    updateGeometry();
}

void SiteEditBar::showMessage(const QString& text, bool error)
{
    status_->setText(text);
    status_->setProperty("error", error);
    status_->style()->unpolish(status_);
    status_->style()->polish(status_);
    status_->setVisible(!text.isEmpty());
    updateGeometry();
}

QString SiteEditBar::statusText() const
{
    return status_->text();
}

void SiteEditBar::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        emit closeClicked();
        return;
    }
    QFrame::keyPressEvent(e);
}

void SiteEditBar::fillColorMenu()
{
    colorMenu_->clear();
    struct Preset {
        const char* name;
        const char* fg;
        const char* bg;
    };
    static const Preset presets[] = {
        {QT_TR_NOOP("Qizil matn"), "#c62828", ""},
        {QT_TR_NOOP("Ko'k matn"), "#1754d1", ""},
        {QT_TR_NOOP("Yashil matn"), "#2e7d32", ""},
        {QT_TR_NOOP("Kulrang matn"), "#6b7280", ""},
        {QT_TR_NOOP("Sariq fon"), "", "#fff3b0"},
        {QT_TR_NOOP("Och yashil fon"), "", "#dcf5dc"},
        {QT_TR_NOOP("Och ko'k fon"), "", "#e3edff"},
        {QT_TR_NOOP("To'q fon, oq matn"), "#ffffff", "#1f2328"},
    };
    for (const Preset& p : presets) {
        const QString fg = QString::fromLatin1(p.fg), bg = QString::fromLatin1(p.bg);
        colorMenu_->addAction(swatch(fg, bg), tr(p.name), this, [this, fg, bg] {
            if (editor_) {
                editor_->colorSelected(fg, bg);
            }
        });
    }
    colorMenu_->addSeparator();
    colorMenu_->addAction(tr("Boshqa matn rangi…"), this, [this] {
        const QColor c = QColorDialog::getColor(Qt::black, window(), tr("Matn rangi"));
        if (c.isValid() && editor_) {
            editor_->colorSelected(c.name(), {});
        }
    });
    colorMenu_->addAction(tr("Boshqa fon rangi…"), this, [this] {
        const QColor c = QColorDialog::getColor(Qt::white, window(), tr("Fon rangi"));
        if (c.isValid() && editor_) {
            editor_->colorSelected({}, c.name());
        }
    });
}

void SiteEditBar::fillRulesMenu()
{
    rulesMenu_->clear();
    if (!editor_) {
        return;
    }
    const QList<SiteRule> rules = editor_->draft();
    if (rules.isEmpty()) {
        rulesMenu_->addAction(tr("Bu saytda hali o'zgarish yo'q"))->setEnabled(false);
        return;
    }
    rulesMenu_->addAction(tr("Olib tashlash uchun qoidani bosing"))->setEnabled(false);
    rulesMenu_->addSeparator();
    for (int i = 0; i < rules.size(); ++i) {
        QString d = rules[i].describe();
        if (d.size() > 70) {
            d = d.left(68) + QStringLiteral("…");
        }
        rulesMenu_->addAction(Icons::get(Ic::Close), d, this, [this, i] {
            if (editor_) {
                editor_->removeRule(i);
            }
        });
    }
}

void SiteEditBar::openBlockDialog()
{
    if (!editor_ || !editor_->hasSelection()) {
        return;
    }
    BlockDialog dlg(editor_->selectionLabel(), window());
    if (dlg.exec() == QDialog::Accepted && editor_) {
        editor_->addBlock(dlg.kind(), dlg.text(), dlg.before());
    }
}

} // namespace robin
