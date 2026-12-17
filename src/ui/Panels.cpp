#include "Panels.h"

#include "Graphics.h"

#include "BrowserWindow.h"
#include "KidsSettings.h"
#include "ProcessStats.h"

#include "DownloadManager.h"
#include "Icons.h"
#include "LiveStore.h"
#include "DictDialog.h"
#include "DictRules.h"
#include "DictionaryPanel.h"
#include "DictionaryStore.h"
#include "MemoryPanel.h"
#include "MemoryStore.h"
#include "ProfileManager.h"
#include "FocusController.h"
#include "Settings.h"
#include "SiteDialogs.h"
#include "SiteStyleStore.h"
#include "Storage.h"
#include "Theme.h"
#include "UrlInput.h"

#include <algorithm>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QListWidget>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace robin {

namespace {

QLabel* emptyLabel(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("Muted"));
    l->setAlignment(Qt::AlignCenter);
    l->setWordWrap(true);
    l->setMinimumHeight(120);
    return l;
}

QTreeWidget* makeTree(QWidget* parent)
{
    auto* t = new QTreeWidget(parent);
    t->setObjectName(QStringLiteral("PanelTree"));
    t->setHeaderHidden(true);
    t->setColumnCount(1);
    t->setRootIsDecorated(false);
    t->setIndentation(0);
    t->setFrameShape(QFrame::NoFrame);
    t->setUniformRowHeights(false);
    t->setContextMenuPolicy(Qt::CustomContextMenu);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setTextElideMode(Qt::ElideRight);
    t->setIconSize(QSize(18, 18));
    t->setStyleSheet(QStringLiteral("QTreeWidget { background: transparent; } QTreeWidget::item { padding: 6px 4px; border-radius: 8px; }"));
    return t;
}

QTreeWidgetItem* headerItem(QTreeWidget* t, const QString& text)
{
    auto* h = new QTreeWidgetItem(t, {text});
    h->setFlags(Qt::ItemIsEnabled);
    QFont f = Theme::instance().uiFont(12, QFont::DemiBold);
    h->setFont(0, f);
    h->setForeground(0, Theme::instance().palette().yordamchiMatn);
    return h;
}

QString dayTitle(const QDate& d)
{
    const QDate today = QDate::currentDate();
    if (d == today) {
        return QObject::tr("BUGUN");
    }
    if (d == today.addDays(-1)) {
        return QObject::tr("KECHA");
    }
    static const char* oylar[] = {"yanvar", "fevral", "mart", "aprel", "may", "iyun",
                                  "iyul", "avgust", "sentabr", "oktabr", "noyabr", "dekabr"};
    return QStringLiteral("%1-%2 %3").arg(d.day()).arg(QString::fromLatin1(oylar[d.month() - 1])).arg(d.year()).toUpper();
}

QString sizeText(qint64 b)
{
    if (b < 0) {
        return QStringLiteral("?");
    }
    if (b < 1024) {
        return QObject::tr("%1 B").arg(b);
    }
    if (b < 1024 * 1024) {
        return QObject::tr("%1 KB").arg(b / 1024.0, 0, 'f', 0);
    }
    if (b < 1024LL * 1024 * 1024) {
        return QObject::tr("%1 MB").arg(b / (1024.0 * 1024), 0, 'f', 1);
    }
    return QObject::tr("%1 GB").arg(b / (1024.0 * 1024 * 1024), 0, 'f', 2);
}

bool confirm(QWidget* parent, const QString& title, const QString& text, const QString& yes)
{
    QMessageBox mb(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    QPushButton* y = mb.addButton(yes, QMessageBox::AcceptRole);
    QPushButton* n = mb.addButton(QObject::tr("Bekor qilish"), QMessageBox::RejectRole);
    y->setObjectName(QStringLiteral("Danger"));
    mb.setDefaultButton(n);
    mb.exec();
    return mb.clickedButton() == y;
}

} // namespace

// ------------------------------------------------------------------ HistoryPage

HistoryPage::HistoryPage(bool maxfiy, QWidget* parent)
    : QWidget(parent)
{
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);
    if (maxfiy) {
        auto* note = new QLabel(tr("Maxfiy oynadagi sahifalar bu ro'yxatga yozilmaydi."), this);
        note->setObjectName(QStringLiteral("Muted"));
        note->setWordWrap(true);
        l->addWidget(note);
    }
    search_ = new QLineEdit(this);
    search_->setPlaceholderText(tr("Tarixdan qidirish"));
    search_->setAccessibleName(tr("Tarixdan qidirish"));
    search_->setClearButtonEnabled(true);
    range_ = new QComboBox(this);
    range_->setAccessibleName(tr("Davr"));
    range_->addItem(tr("Hammasi"), 0);
    range_->addItem(tr("Bugun"), 1);
    range_->addItem(tr("Kecha"), 2);
    range_->addItem(tr("Oxirgi 7 kun"), 7);
    range_->addItem(tr("Oxirgi 30 kun"), 30);
    auto* clear = new QPushButton(tr("Tozalash…"), this);
    clear->setObjectName(QStringLiteral("Danger"));
    auto* row = new QHBoxLayout();
    row->addWidget(range_, 1);
    row->addWidget(clear);
    l->addWidget(search_);
    l->addLayout(row);
    tree_ = makeTree(this);
    l->addWidget(tree_, 1);
    empty_ = emptyLabel(tr("Tarix bo'sh"), this);
    l->addWidget(empty_);

    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(180);
    connect(search_, &QLineEdit::textChanged, timer, qOverload<>(&QTimer::start));
    connect(timer, &QTimer::timeout, this, &HistoryPage::reload);
    connect(range_, &QComboBox::currentIndexChanged, this, &HistoryPage::reload);
    connect(clear, &QPushButton::clicked, this, &HistoryPage::clearMenu);
    connect(&Storage::instance(), &Storage::visitsChanged, this, [this] {
        if (isVisible()) {
            reload();
        }
    });
    connect(tree_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* it) {
        const QString u = it->data(0, Qt::UserRole + 1).toString();
        if (!u.isEmpty()) {
            emit openUrl(QUrl(u), false);
        }
    });
    connect(tree_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* it) {
        const QString u = it->data(0, Qt::UserRole + 1).toString();
        if (!u.isEmpty()) {
            emit openUrl(QUrl(u), false);
        }
    });
    connect(tree_, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* it = tree_->itemAt(pos);
        if (!it || it->data(0, Qt::UserRole).toLongLong() == 0) {
            return;
        }
        const qint64 id = it->data(0, Qt::UserRole).toLongLong();
        const QUrl u(it->data(0, Qt::UserRole + 1).toString());
        QMenu m(this);
        QAction* open = m.addAction(tr("Ochish"));
        QAction* openNew = m.addAction(tr("Yangi varaqda ochish"));
        m.addSeparator();
        QAction* del = m.addAction(Icons::get(Ic::Trash), tr("Tarixdan o'chirish"));
        QAction* a = m.exec(tree_->viewport()->mapToGlobal(pos));
        if (a == open) {
            emit openUrl(u, false);
        } else if (a == openNew) {
            emit openUrl(u, true);
        } else if (a == del) {
            Storage::instance().removeVisit(id);
        }
    });
}

void HistoryPage::focusSearch()
{
    search_->setFocus();
}

void HistoryPage::reload()
{
    tree_->clear();
    QDateTime from;
    QDateTime to;
    const int r = range_->currentData().toInt();
    const QDate today = QDate::currentDate();
    if (r == 1) {
        from = today.startOfDay();
    } else if (r == 2) {
        from = today.addDays(-1).startOfDay();
        to = today.startOfDay();
    } else if (r > 2) {
        from = today.addDays(-(r - 1)).startOfDay();
    }
    const QList<Visit> vs = Storage::instance().visits(search_->text().trimmed(), from, to, 1000);
    QDate last;
    const Palette& pal = Theme::instance().palette();
    const QIcon globe = Icons::get(Ic::Globe, pal.yordamchiMatn);
    for (const Visit& v : vs) {
        const QDate d = v.when.date();
        if (d != last) {
            headerItem(tree_, dayTitle(d));
            last = d;
        }
        const QString host = QUrl(v.url).host();
        const QString title = v.title.isEmpty() ? v.url : v.title;
        auto* it = new QTreeWidgetItem(tree_, {QStringLiteral("%1   %2").arg(v.when.toString(QStringLiteral("HH:mm")), title)});
        it->setIcon(0, globe);
        it->setToolTip(0, QStringLiteral("%1\n%2").arg(title, v.url));
        it->setData(0, Qt::UserRole, v.id);
        it->setData(0, Qt::UserRole + 1, v.url);
        it->setStatusTip(0, host);
    }
    empty_->setVisible(vs.isEmpty());
    empty_->setText(search_->text().isEmpty() && r == 0 ? tr("Tarix bo'sh") : tr("Hech narsa topilmadi"));
    tree_->setVisible(!vs.isEmpty());
}

void HistoryPage::clearMenu()
{
    QMenu m(this);
    QAction* hour = m.addAction(tr("Oxirgi soat"));
    QAction* day = m.addAction(tr("Bugun"));
    QAction* week = m.addAction(tr("Oxirgi 7 kun"));
    QAction* all = m.addAction(tr("Butun tarix"));
    QAction* a = m.exec(QCursor::pos());
    if (!a) {
        return;
    }
    QDateTime from;
    if (a == hour) {
        from = QDateTime::currentDateTime().addSecs(-3600);
    } else if (a == day) {
        from = QDate::currentDate().startOfDay();
    } else if (a == week) {
        from = QDate::currentDate().addDays(-6).startOfDay();
    } else if (a == all) {
        from = QDateTime();   // bo'sh — butun tarix
    }
    if (!confirm(this, tr("Tarixni tozalash"),
                 tr("«%1» davridagi tashriflar o'chiriladi. Buni qaytarib bo'lmaydi.").arg(a->text()), tr("O'chirish"))) {
        return;
    }
    Storage::instance().clearVisits(from, {});
}

// ------------------------------------------------------------------ BookmarksPage

BookmarksPage::BookmarksPage(QWidget* parent)
    : QWidget(parent)
{
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);
    search_ = new QLineEdit(this);
    search_->setPlaceholderText(tr("Xatcho'plardan qidirish"));
    search_->setAccessibleName(tr("Xatcho'plardan qidirish"));
    search_->setClearButtonEnabled(true);
    l->addWidget(search_);
    tree_ = makeTree(this);
    tree_->setRootIsDecorated(true);
    tree_->setIndentation(14);
    l->addWidget(tree_, 1);
    empty_ = emptyLabel(tr("Xatcho'plar yo'q.\nSahifani saqlash uchun manzil satridagi yulduzchani bosing (Ctrl+D)."), this);
    l->addWidget(empty_);

    connect(search_, &QLineEdit::textChanged, this, &BookmarksPage::reload);
    connect(&Storage::instance(), &Storage::bookmarksChanged, this, [this] {
        if (isVisible()) {
            reload();
        }
    });
    auto open = [this](QTreeWidgetItem* it) {
        const QString u = it->data(0, Qt::UserRole + 1).toString();
        if (!u.isEmpty()) {
            emit openUrl(QUrl(u), false);
        }
    };
    connect(tree_, &QTreeWidget::itemClicked, this, open);
    connect(tree_, &QTreeWidget::itemActivated, this, open);
    connect(tree_, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* it = tree_->itemAt(pos);
        if (!it) {
            return;
        }
        const qint64 id = it->data(0, Qt::UserRole).toLongLong();
        QMenu m(this);
        if (id == 0) {
            // Papka
            const QString folder = it->data(0, Qt::UserRole + 2).toString();
            QAction* ren = m.addAction(Icons::get(Ic::Edit), tr("Papka nomini o'zgartirish…"));
            QAction* del = m.addAction(Icons::get(Ic::Trash), tr("Papkani o'chirish (xatcho'plar qoladi)"));
            QAction* a = m.exec(tree_->viewport()->mapToGlobal(pos));
            if (a == ren) {
                bool ok = false;
                QDialog dlg(this);
                dlg.setWindowTitle(tr("Papka nomi"));
                auto* f = new QFormLayout(&dlg);
                auto* e = new QLineEdit(folder, &dlg);
                f->addRow(tr("Nomi"), e);
                auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
                bb->button(QDialogButtonBox::Ok)->setText(tr("Saqlash"));
                bb->button(QDialogButtonBox::Cancel)->setText(tr("Bekor qilish"));
                f->addRow(bb);
                connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
                connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
                ok = dlg.exec() == QDialog::Accepted;
                if (ok && !e->text().trimmed().isEmpty()) {
                    for (Bookmark b : Storage::instance().bookmarks()) {
                        if (b.folder == folder) {
                            b.folder = e->text().trimmed();
                            Storage::instance().updateBookmark(b);
                        }
                    }
                }
            } else if (a == del) {
                for (Bookmark b : Storage::instance().bookmarks()) {
                    if (b.folder == folder) {
                        b.folder.clear();
                        Storage::instance().updateBookmark(b);
                    }
                }
            }
            return;
        }
        const QUrl u(it->data(0, Qt::UserRole + 1).toString());
        QAction* open = m.addAction(tr("Ochish"));
        QAction* openNew = m.addAction(tr("Yangi varaqda ochish"));
        m.addSeparator();
        QAction* edit = m.addAction(Icons::get(Ic::Edit), tr("Tahrirlash…"));
        QAction* del = m.addAction(Icons::get(Ic::Trash), tr("O'chirish"));
        QAction* a = m.exec(tree_->viewport()->mapToGlobal(pos));
        if (a == open) {
            emit openUrl(u, false);
        } else if (a == openNew) {
            emit openUrl(u, true);
        } else if (a == edit) {
            for (const Bookmark& b : Storage::instance().bookmarks()) {
                if (b.id == id) {
                    BookmarkDialog d(b.id, b.title, b.url, b.folder, this);
                    d.exec();
                    break;
                }
            }
        } else if (a == del) {
            Storage::instance().removeBookmark(id);
        }
    });
}

void BookmarksPage::focusSearch()
{
    search_->setFocus();
}

void BookmarksPage::reload()
{
    tree_->clear();
    const QList<Bookmark> bs = Storage::instance().bookmarks(search_->text().trimmed());
    const Palette& pal = Theme::instance().palette();
    const QIcon folderIc = Icons::get(Ic::Folder, pal.yordamchiMatn);
    const QIcon starIc = Icons::get(Ic::Star, pal.yordamchiMatn);
    QHash<QString, QTreeWidgetItem*> folders;
    for (const Bookmark& b : bs) {
        QTreeWidgetItem* parent = nullptr;
        if (!b.folder.isEmpty()) {
            parent = folders.value(b.folder);
            if (!parent) {
                parent = new QTreeWidgetItem(tree_, {b.folder});
                parent->setIcon(0, folderIc);
                parent->setData(0, Qt::UserRole, 0);
                parent->setData(0, Qt::UserRole + 2, b.folder);
                parent->setExpanded(true);
                folders.insert(b.folder, parent);
            }
        }
        auto* it = parent ? new QTreeWidgetItem(parent, {b.title.isEmpty() ? b.url : b.title})
                          : new QTreeWidgetItem(tree_, {b.title.isEmpty() ? b.url : b.title});
        it->setIcon(0, starIc);
        it->setToolTip(0, b.url);
        it->setData(0, Qt::UserRole, b.id);
        it->setData(0, Qt::UserRole + 1, b.url);
    }
    tree_->expandAll();
    empty_->setVisible(bs.isEmpty());
    if (!search_->text().isEmpty()) {
        empty_->setText(tr("Hech narsa topilmadi"));
    } else {
        empty_->setText(tr("Xatcho'plar yo'q.\nSahifani saqlash uchun manzil satridagi yulduzchani bosing (Ctrl+D)."));
    }
    tree_->setVisible(!bs.isEmpty());
}

// ------------------------------------------------------------------ DownloadsPage

DownloadsPage::DownloadsPage(DownloadManager* dm, QWidget* parent)
    : QWidget(parent), dm_(dm)
{
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);
    auto* fr = new QHBoxLayout();
    folder_ = new QLabel(this);
    folder_->setObjectName(QStringLiteral("Muted"));
    folder_->setWordWrap(true);
    auto* change = new QPushButton(tr("O'zgartirish"), this);
    connect(change, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Yuklamalar papkasi"), Settings::instance().downloadDir());
        if (!d.isEmpty()) {
            Settings::instance().setDownloadDir(d);
            reload();
        }
    });
    fr->addWidget(folder_, 1);
    fr->addWidget(change);
    l->addLayout(fr);
    if (dm_->isPrivate()) {
        auto* note = new QLabel(tr("Maxfiy oynada yuklangan fayllar ham diskda qoladi."), this);
        note->setObjectName(QStringLiteral("Muted"));
        note->setWordWrap(true);
        l->addWidget(note);
    }
    auto* clear = new QPushButton(tr("Tugaganlarni ro'yxatdan olib tashlash"), this);
    connect(clear, &QPushButton::clicked, dm_, &DownloadManager::removeFinished);
    l->addWidget(clear);

    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* holder = new QWidget(scroll);
    holder->setObjectName(QStringLiteral("PanelHolder"));
    list_ = new QVBoxLayout(holder);
    list_->setContentsMargins(0, 0, 0, 0);
    list_->setSpacing(8);
    list_->addStretch(1);
    scroll->setWidget(holder);
    l->addWidget(scroll, 1);
    empty_ = emptyLabel(tr("Yuklamalar yo'q"), this);
    l->addWidget(empty_);
    connect(dm_, &DownloadManager::changed, this, &DownloadsPage::reload);
    reload();
}

void DownloadsPage::reload()
{
    folder_->setText(tr("Saqlanadigan joy: %1").arg(QDir::toNativeSeparators(Settings::instance().downloadDir())));
    while (list_->count() > 1) {
        QLayoutItem* it = list_->takeAt(0);
        delete it->widget();
        delete it;
    }
    const Palette& pal = Theme::instance().palette();
    const auto& items = dm_->items();
    for (int i = items.size() - 1; i >= 0; --i) {
        const DownloadItem& d = items[i];
        auto* card = new QFrame();
        card->setObjectName(QStringLiteral("DownloadCard"));
        card->setStyleSheet(QStringLiteral("QFrame#DownloadCard { background: %1; border: 1px solid %2; border-radius: 12px; }")
                                .arg(pal.uchinchiSirt.name(), pal.chegara.name()));
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(12, 10, 10, 10);
        cl->setSpacing(6);
        auto* top = new QHBoxLayout();
        auto* ic = new QLabel(card);
        ic->setPixmap(Icons::get(Ic::File, pal.yordamchiMatn).pixmap(18, 18));
        auto* name = new QLabel(card);
        name->setText(name->fontMetrics().elidedText(d.fileName, Qt::ElideMiddle, 230));
        name->setToolTip(d.fileName + QLatin1Char('\n') + d.url);
        name->setStyleSheet(QStringLiteral("font-weight: 600;"));
        top->addWidget(ic);
        top->addWidget(name, 1);
        cl->addLayout(top);
        QString status;
        switch (d.state) {
        case DownloadItem::State::Kutilmoqda:
            status = tr("Boshlanmoqda…");
            break;
        case DownloadItem::State::Yuklanmoqda:
            status = d.total > 0 ? tr("%1 / %2").arg(sizeText(d.received), sizeText(d.total)) : sizeText(d.received);
            break;
        case DownloadItem::State::Pauza:
            status = tr("To'xtatildi · %1").arg(sizeText(d.received));
            break;
        case DownloadItem::State::Tugadi:
            status = tr("Tayyor · %1").arg(sizeText(d.received));
            break;
        case DownloadItem::State::BekorQilindi:
            status = tr("Bekor qilindi");
            break;
        case DownloadItem::State::Xato:
            status = tr("Xato: %1").arg(d.error.isEmpty() ? tr("noma'lum") : d.error);
            break;
        }
        if (d.state == DownloadItem::State::Yuklanmoqda || d.state == DownloadItem::State::Pauza
            || d.state == DownloadItem::State::Kutilmoqda) {
            auto* bar = new QProgressBar(card);
            bar->setTextVisible(false);
            bar->setFixedHeight(4);
            if (d.total > 0) {
                bar->setRange(0, 1000);
                bar->setValue(int(1000.0 * d.received / d.total));
            } else {
                bar->setRange(0, 0);
            }
            bar->setStyleSheet(QStringLiteral("QProgressBar { background: %1; border: none; border-radius: 2px; }"
                                              "QProgressBar::chunk { background: %2; border-radius: 2px; }")
                                   .arg(pal.chegara.name(), pal.urgu.name()));
            cl->addWidget(bar);
        }
        auto* bottom = new QHBoxLayout();
        auto* st = new QLabel(status, card);
        st->setObjectName(QStringLiteral("Muted"));
        if (d.state == DownloadItem::State::Xato) {
            st->setStyleSheet(QStringLiteral("color: %1;").arg(pal.xato.name()));
        }
        bottom->addWidget(st, 1);
        auto btn = [card](const QString& t) {
            auto* b = new QPushButton(t, card);
            b->setCursor(Qt::PointingHandCursor);
            return b;
        };
        const int id = d.id;
        if (d.state == DownloadItem::State::Yuklanmoqda) {
            if (d.request) {
                auto* p = btn(tr("Pauza"));
                connect(p, &QPushButton::clicked, dm_, [this, id] { dm_->pause(id); });
                bottom->addWidget(p);
            }
        }
        if (d.state == DownloadItem::State::Pauza) {
            auto* r = btn(tr("Davom ettirish"));
            connect(r, &QPushButton::clicked, dm_, [this, id] { dm_->resume(id); });
            bottom->addWidget(r);
        }
        if (d.state == DownloadItem::State::Yuklanmoqda || d.state == DownloadItem::State::Pauza
            || d.state == DownloadItem::State::Kutilmoqda) {
            auto* c = btn(tr("Bekor qilish"));
            connect(c, &QPushButton::clicked, dm_, [this, id] { dm_->cancel(id); });
            bottom->addWidget(c);
        }
        if (d.state == DownloadItem::State::Tugadi) {
            auto* f = btn(tr("Papkada ko'rsatish"));
            connect(f, &QPushButton::clicked, dm_, [this, id] { dm_->showInFolder(id); });
            bottom->addWidget(f);
        }
        cl->addLayout(bottom);
        list_->insertWidget(list_->count() - 1, card);
    }
    empty_->setVisible(items.isEmpty());
}

// ------------------------------------------------------------------ SettingsPage

SettingsPage::SettingsPage(bool maxfiy, QWidget* parent)
    : QWidget(parent), maxfiy_(maxfiy)
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* holder = new QWidget(scroll);
    holder->setObjectName(QStringLiteral("PanelHolder"));
    auto* l = new QVBoxLayout(holder);
    l->setContentsMargins(0, 0, 8, 16);
    l->setSpacing(8);
    scroll->setWidget(holder);
    outer->addWidget(scroll);
    Settings& s = Settings::instance();

    auto section = [&](const QString& t) {
        auto* lab = new QLabel(t, holder);
        lab->setObjectName(QStringLiteral("SectionLabel"));
        l->addSpacing(10);
        l->addWidget(lab);
    };
    auto muted = [&](const QString& t) {
        auto* lab = new QLabel(t, holder);
        lab->setObjectName(QStringLiteral("Muted"));
        lab->setWordWrap(true);
        l->addWidget(lab);
    };

    // Qidiruv
    section(tr("QIDIRUV"));
    auto* engine = new QComboBox(holder);
    engine->setAccessibleName(tr("Qidiruv tizimi"));
    for (const auto& e : Settings::searchEngines()) {
        engine->addItem(e.name, e.key);
    }
    engine->setCurrentIndex(std::max(0, engine->findData(s.searchEngine().key)));
    connect(engine, &QComboBox::currentIndexChanged, this, [engine] { Settings::instance().setSearchEngine(engine->currentData().toString()); });
    l->addWidget(engine);
    muted(tr("Takliflar faqat kompyuteringizdagi tarix va xatcho'plardan olinadi."));

    // Boshlanish
    section(tr("ISHGA TUSHGANDA"));
    auto* rNew = new QRadioButton(tr("Yangi varaq ochilsin"), holder);
    auto* rRestore = new QRadioButton(tr("Oldingi varaqlar tiklansin"), holder);
    (s.startup() == QLatin1String("restore") ? rRestore : rNew)->setChecked(true);
    connect(rRestore, &QRadioButton::toggled, this, [](bool on) {
        Settings::instance().setStartup(on ? QStringLiteral("restore") : QStringLiteral("newtab"));
    });
    l->addWidget(rNew);
    l->addWidget(rRestore);
    auto* save = new QCheckBox(tr("Yopilganda ochiq varaqlarni eslab qolish"), holder);
    save->setChecked(s.saveSession());
    connect(save, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setSaveSession(on); });
    l->addWidget(save);
    muted(tr("Tiklashda avval faol varaq yuklanadi, qolganlari ularni ochganingizda yuklanadi."));

    // Ko'rinish
    section(tr("KO'RINISH"));
    auto* theme = new QComboBox(holder);
    theme->setAccessibleName(tr("Mavzu"));
    theme->addItem(tr("Tizim bo'yicha"), QStringLiteral("system"));
    theme->addItem(tr("Yorug'"), QStringLiteral("light"));
    theme->addItem(tr("Qorong'i"), QStringLiteral("dark"));
    theme->setCurrentIndex(std::max(0, theme->findData(s.theme())));
    connect(theme, &QComboBox::currentIndexChanged, this, [theme] { Settings::instance().setTheme(theme->currentData().toString()); });
    connect(&s, &Settings::changed, theme, [theme](const QString& k) {
        if (k == QLatin1String("appearance/theme")) {
            QSignalBlocker b(theme);
            theme->setCurrentIndex(std::max(0, theme->findData(Settings::instance().theme())));
        }
    });
    l->addWidget(theme);
    auto* motion = new QCheckBox(tr("Animatsiyalarni kamaytirish"), holder);
    motion->setChecked(s.reduceMotion());
    connect(motion, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setReduceMotion(on); });
    l->addWidget(motion);
    auto* smooth = new QCheckBox(tr("Silliq aylantirish"), holder);
    smooth->setObjectName(QStringLiteral("SmoothScrollCheck"));
    smooth->setChecked(s.smoothScroll());
    connect(smooth, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setSmoothScroll(on); });
    l->addWidget(smooth);
    muted(tr("Kuchsiz yoki band kompyuterda o'chiq turgani tezroq: sahifa g'ildirakka darhol ergashadi."));

    // Video karta
    auto* gpuRow = new QHBoxLayout();
    auto* gpuLab = new QLabel(tr("Video karta"), holder);
    auto* gpu = new QComboBox(holder);
    gpu->setObjectName(QStringLiteral("GraphicsMode"));
    gpu->setAccessibleName(tr("Video karta"));
    gpu->addItem(tr("Avtomatik (tavsiya)"), QStringLiteral("auto"));
    gpu->addItem(tr("Muqobil usul (OpenGL)"), QStringLiteral("opengl"));
    gpu->addItem(tr("O'chiq, faqat protsessor"), QStringLiteral("off"));
    gpu->setCurrentIndex(std::max(0, gpu->findData(s.graphicsMode())));
    gpuRow->addWidget(gpuLab, 1);
    gpuRow->addWidget(gpu);
    l->addLayout(gpuRow);
    auto* gpuNote = new QLabel(holder);
    gpuNote->setObjectName(QStringLiteral("Muted"));
    gpuNote->setWordWrap(true);
    gpuNote->setText(graphics::activeDescription());
    gpuNote->setVisible(!gpuNote->text().isEmpty());
    l->addWidget(gpuNote);
    connect(gpu, &QComboBox::currentIndexChanged, this, [gpu, gpuNote] {
        Settings::instance().setGraphicsMode(gpu->currentData().toString());
        gpuNote->setText(tr("Robin'ni yopib qayta ochganingizda kuchga kiradi."));
        gpuNote->setVisible(true);
    });
    muted(tr("Sahifalar sekin aylanayotgan bo'lsa: avval «Avtomatik», yordam bermasa «Muqobil usul». "
             "Video karta ishlayaptimi, «Holatini ko'rish» tugmasi ko'rsatadi: «Compositing» qatorida "
             "«Hardware accelerated» yozilgan bo'lishi kerak."));
    auto* gpuBtn = new QPushButton(tr("Holatini ko'rish"), holder);
    gpuBtn->setObjectName(QStringLiteral("GraphicsStatusButton"));
    connect(gpuBtn, &QPushButton::clicked, this, [this] { emit openUrl(QUrl(QStringLiteral("chrome://gpu")), true); });
    l->addWidget(gpuBtn, 0, Qt::AlignLeft);
    auto* zoomRow = new QHBoxLayout();
    auto* zl = new QLabel(tr("Standart masshtab"), holder);
    auto* zoom = new QComboBox(holder);
    zoom->setAccessibleName(tr("Standart masshtab"));
    for (int z : {67, 75, 80, 90, 100, 110, 125, 150, 175, 200}) {
        zoom->addItem(QStringLiteral("%1%").arg(z), z / 100.0);
    }
    zoom->setCurrentIndex(std::max(0, zoom->findData(s.defaultZoom())));
    connect(zoom, &QComboBox::currentIndexChanged, this, [zoom] { Settings::instance().setDefaultZoom(zoom->currentData().toDouble()); });
    zoomRow->addWidget(zl, 1);
    zoomRow->addWidget(zoom);
    l->addLayout(zoomRow);
    auto* compact = new QCheckBox(tr("Ixcham oyna sarlavhasi (tajribaviy)"), holder);
    compact->setChecked(s.compactTitleBar());
    connect(compact, &QCheckBox::toggled, this, [this](bool on) {
        Settings::instance().setCompactTitleBar(on);
        emit message(tr("Bu o'zgarish yangi oynada kuchga kiradi."));
    });
    l->addWidget(compact);
    muted(tr("Standart holatda Windows'ning o'z sarlavhasi ishlatiladi: Snap, Alt+F4 va chetdan o'lchamni o'zgartirish to'liq ishlaydi."));

    // Til
    section(tr("TIL"));
    auto* lang = new QComboBox(holder);
    lang->setAccessibleName(tr("Interfeys tili"));
    lang->addItem(QStringLiteral("O'zbekcha"), QStringLiteral("uz"));
    lang->addItem(QStringLiteral("Русский — tarjima tayyor emas"), QStringLiteral("ru"));
    lang->addItem(QStringLiteral("English — tarjima tayyor emas"), QStringLiteral("en"));
    lang->setCurrentIndex(0);
    connect(lang, &QComboBox::currentIndexChanged, this, [lang, this] {
        if (lang->currentIndex() != 0) {
            emit message(tr("Bu til hali tayyor emas. Interfeys o'zbekcha qoladi."));
            QSignalBlocker b(lang);
            lang->setCurrentIndex(0);
        }
    });
    l->addWidget(lang);

    // Yuklamalar
    section(tr("YUKLAMALAR"));
    auto* dirRow = new QHBoxLayout();
    auto* dir = new QLabel(QDir::toNativeSeparators(s.downloadDir()), holder);
    dir->setObjectName(QStringLiteral("Muted"));
    dir->setWordWrap(true);
    auto* dirBtn = new QPushButton(tr("O'zgartirish"), holder);
    connect(dirBtn, &QPushButton::clicked, this, [this, dir] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Yuklamalar papkasi"), Settings::instance().downloadDir());
        if (!d.isEmpty()) {
            Settings::instance().setDownloadDir(d);
            dir->setText(QDir::toNativeSeparators(d));
        }
    });
    dirRow->addWidget(dir, 1);
    dirRow->addWidget(dirBtn);
    l->addLayout(dirRow);
    muted(tr("Yuklangan fayllar hech qachon avtomatik ochilmaydi."));

    // «Faqat keraklisi»
    section(tr("«FAQAT KERAKLISI»"));
    auto* fd = new QCheckBox(tr("Qoidasi bor saytlarda avtomatik yoqilsin"), holder);
    fd->setChecked(s.focusDefaultOn());
    connect(fd, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setFocusDefaultOn(on); });
    l->addWidget(fd);

    // Tejamkorlik
    section(tr("TEJAMKORLIK"));
    auto* sleepOn = new QCheckBox(tr("Uzoq ishlatilmagan varaqlarni uxlatish"), holder);
    sleepOn->setObjectName(QStringLiteral("SleepTabs"));
    sleepOn->setChecked(s.tabSleepEnabled());
    l->addWidget(sleepOn);
    auto* sleepRow = new QHBoxLayout();
    auto* sleepLab = new QLabel(tr("Qancha vaqtdan keyin:"), holder);
    auto* sleepMin = new QComboBox(holder);
    sleepMin->setObjectName(QStringLiteral("SleepMinutes"));
    for (int m : {15, 30, 60, 120}) {
        sleepMin->addItem(m < 60 ? tr("%1 daqiqa").arg(m) : tr("%1 soat").arg(m / 60), m);
    }
    sleepMin->setCurrentIndex(std::max(0, sleepMin->findData(s.tabSleepMinutes())));
    sleepMin->setEnabled(s.tabSleepEnabled());
    sleepRow->addWidget(sleepLab);
    sleepRow->addWidget(sleepMin, 1);
    l->addLayout(sleepRow);
    connect(sleepOn, &QCheckBox::toggled, this, [sleepMin](bool on) {
        Settings::instance().setTabSleepEnabled(on);
        sleepMin->setEnabled(on);
    });
    connect(sleepMin, &QComboBox::currentIndexChanged, this,
            [sleepMin] { Settings::instance().setTabSleepMinutes(sleepMin->currentData().toInt()); });
    muted(tr("Uxlagan varaq xotiradan chiqadi, lekin ro'yxatda qoladi: bossangiz o'sha joyidan qayta ochiladi. "
             "Ovoz chiqarayotgan, kamera yoki mikrofon ishlatayotgan, fayl yuklayotgan va formasida "
             "yuborilmagan matn bor varaqlar hech qachon uxlatilmaydi. Varaq ustida o'ng tugma → «Varaqni uxlatish» bilan qo'lda ham bo'ladi."));
    auto* lowMem = new QCheckBox(tr("Kompyuter xotirasi tugay boshlasa, eski varaqlarni uxlatish"), holder);
    lowMem->setObjectName(QStringLiteral("LowMemorySleep"));
    lowMem->setChecked(s.lowMemorySleep());
    connect(lowMem, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setLowMemorySleep(on); });
    l->addWidget(lowMem);
    muted(tr("Xotiraning %1% dan ko'pi band bo'lsa, 30 daqiqadan beri ochilmagan fon varaqlari uxlaydi. "
             "Yuqoridagi uxlatish o'chiq bo'lsa ham ishlaydi.").arg(BrowserWindow::kLowMemoryLoad));
    auto* statRow = new QHBoxLayout();
    auto* stat = new QLabel(holder);
    stat->setObjectName(QStringLiteral("Muted"));
    stat->setWordWrap(true);
    auto* statBtn = new QPushButton(tr("Hozirgi holat"), holder);
    auto fillStat = [stat] {
        const MemoryUsage mu = ProcessStats::memory();
        int dormant = 0;
        int total = 0;
        for (BrowserWindow* w : BrowserWindow::windows()) {
            dormant += w->dormantCount();
            total += w->tabCount();
        }
        QString t = mu.ok ? tr("Robin hozir %1 MB xotira ishlatmoqda (%2 ta jarayon).")
                                .arg(QString::number(double(mu.bytes) / (1024.0 * 1024.0), 'f', 0))
                                .arg(mu.processes)
                          : tr("Xotirani o'lchab bo'lmadi.");
        t += QLatin1Char(' ') + tr("Varaqlar: %1, shundan uxlayotgani: %2.").arg(total).arg(dormant);
        const qint64 st = ProcessStats::startupMs();
        if (st >= 0) {
            t += QLatin1Char(' ') + tr("Oxirgi ishga tushish: %1 ms.").arg(st);
        }
        stat->setText(t);
    };
    connect(statBtn, &QPushButton::clicked, this, fillStat);
    statRow->addWidget(stat, 1);
    statRow->addWidget(statBtn, 0, Qt::AlignTop);
    l->addLayout(statRow);

    // Brauzer xotirasi
    section(tr("BRAUZER XOTIRASI"));
    auto* memOn = new QCheckBox(tr("Siz tanlagan saytlardagi sahifalarni eslab qolish"), holder);
    memOn->setObjectName(QStringLiteral("MemoryEnabled"));
    memOn->setChecked(s.memoryEnabled());
    l->addWidget(memOn);
    auto* memDaysRow = new QHBoxLayout();
    auto* memDays = new QComboBox(holder);
    memDays->setObjectName(QStringLiteral("MemoryDays"));
    memDays->setAccessibleName(tr("Saqlash muddati"));
    memDays->addItem(tr("30 kun"), 30);
    memDays->addItem(tr("90 kun"), 90);
    memDays->addItem(tr("1 yil"), 365);
    memDays->addItem(tr("Cheklanmagan"), 0);
    memDays->setCurrentIndex(std::max(0, memDays->findData(s.memoryDays())));
    auto* memSize = new QComboBox(holder);
    memSize->setObjectName(QStringLiteral("MemoryMaxMB"));
    memSize->setAccessibleName(tr("Eng ko'p hajm"));
    for (int m : {50, 200, 1000}) {
        memSize->addItem(tr("%1 MB gacha").arg(m), m);
    }
    memSize->setCurrentIndex(std::max(0, memSize->findData(s.memoryMaxMB())));
    // Tor panelda ham sig'ishi uchun ro'yxatlar matn uzunligiga qarab kengaymaydi.
    for (QComboBox* c : {memDays, memSize}) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(6);
    }
    memDaysRow->addWidget(new QLabel(tr("Saqlash:"), holder));
    memDaysRow->addWidget(memDays, 1);
    memDaysRow->addWidget(memSize, 1);
    l->addLayout(memDaysRow);
    auto* memClear = new QPushButton(tr("Xotirani butunlay o'chirish"), holder);
    memClear->setObjectName(QStringLiteral("Danger"));
    l->addWidget(memClear);
    auto memEnable = [memDays, memSize, memClear](bool on) {
        memDays->setEnabled(on);
        memSize->setEnabled(on);
        memClear->setEnabled(on || MemoryStore::instance().pageCount() > 0);
    };
    memEnable(s.memoryEnabled());
    connect(memOn, &QCheckBox::toggled, this, [memEnable](bool on) {
        Settings::instance().setMemoryEnabled(on);
        if (on && !MemoryStore::instance().isOpen()) {
            MemoryStore::instance().open();
        }
        memEnable(on);
    });
    connect(memDays, &QComboBox::currentIndexChanged, this, [memDays] {
        Settings::instance().setMemoryDays(memDays->currentData().toInt());
        if (MemoryStore::instance().isOpen()) {
            MemoryStore::instance().prune();
        }
    });
    connect(memSize, &QComboBox::currentIndexChanged, this, [memSize] {
        Settings::instance().setMemoryMaxMB(memSize->currentData().toInt());
        if (MemoryStore::instance().isOpen()) {
            MemoryStore::instance().prune();
        }
    });
    connect(memClear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Xotirani o'chirish"),
                    tr("Eslab qolingan barcha sahifalar, o'qilgan joylar, ish guruhlari va saytlar ro'yxati o'chiriladi."),
                    tr("O'chirish"))) {
            MemoryStore& ms = MemoryStore::instance();
            if (ms.isOpen() || ms.open()) {
                ms.clearAll();
            }
            emit message(tr("Brauzer xotirasi tozalandi"));
        }
    });
    muted(tr("Hammasi faqat shu kompyuterda saqlanadi va hech qayerga yuborilmaydi. Faqat siz «Xotira» panelida "
             "ruxsat bergan saytlar eslab qolinadi. Maxfiy oyna, kirish, to'lov va parol maydoni bor sahifalar, "
             "forma ichidagi yozuvlar hech qachon yozilmaydi. Muddat yoki hajm oshsa, eng eskilari o'zi o'chadi."));

    // Jonli bosh sahifa
    section(tr("JONLI BOSH SAHIFA"));
    auto* livePause = new QCheckBox(tr("Tekshiruvni to'xtatib turish"), holder);
    livePause->setObjectName(QStringLiteral("LivePaused"));
    livePause->setChecked(s.livePaused());
    l->addWidget(livePause);
    auto* liveNotify = new QCheckBox(tr("Windows bildirishnomasi ham chiqsin"), holder);
    liveNotify->setObjectName(QStringLiteral("LiveSystemNotify"));
    liveNotify->setChecked(s.liveSystemNotify());
    l->addWidget(liveNotify);
    auto* liveClear = new QPushButton(tr("Jonli kartalarni o'chirish"), holder);
    liveClear->setObjectName(QStringLiteral("Danger"));
    liveClear->setEnabled(LiveStore::instance().count() > 0);
    l->addWidget(liveClear);
    connect(&LiveStore::instance(), &LiveStore::changed, liveClear,
            [liveClear] { liveClear->setEnabled(LiveStore::instance().count() > 0); });
    connect(livePause, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setLivePaused(on); });
    connect(liveNotify, &QCheckBox::toggled, this, [](bool on) { Settings::instance().setLiveSystemNotify(on); });
    connect(liveClear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Jonli qiymatlarni o'chirish"),
                    tr("Yangi varaqdagi barcha jonli kartalar va ularning oldingi qiymatlari o'chiriladi."),
                    tr("O'chirish"))) {
            LiveStore::instance().clear();
            emit message(tr("Jonli bosh sahifa tozalandi"));
        }
    });
    muted(tr("Qiymat qo'shish: sahifada o'ng tugmani bosib «Bosh sahifaga qo'shish» ni tanlang. Robin har bir "
             "qiymatni siz tanlagan oraliqda (eng tez — 15 daqiqada bir marta) tekshiradi, sayt «keyinroq» desa "
             "kutadi. Windows bildirishnomasi faqat Robin oynasi faol bo'lmaganda chiqadi. Tekshirib bo'lmasa, karta eski qiymatni vaqti bilan ko'rsatadi. Maxfiy oyna, kirish va "
             "to'lov sahifalari kuzatilmaydi."));

    // Saytni moslash
    section(tr("SAYTNI MOSLASH"));
    auto* siteCountLabel = new QLabel(holder);
    siteCountLabel->setObjectName(QStringLiteral("SiteStyleCount"));
    siteCountLabel->setWordWrap(true);
    l->addWidget(siteCountLabel);
    auto* siteList = new QListWidget(holder);
    siteList->setObjectName(QStringLiteral("SiteStyleList"));
    siteList->setAccessibleName(tr("Moslangan saytlar"));
    siteList->setMaximumHeight(110);
    siteList->setMinimumWidth(0);
    l->addWidget(siteList);
    auto* siteRemove = new QPushButton(tr("Tanlangan saytni asliga qaytarish"), holder);
    siteRemove->setObjectName(QStringLiteral("SiteStyleRemove"));
    l->addWidget(siteRemove);
    auto* siteRow = new QHBoxLayout();
    auto* siteExport = new QPushButton(tr("Eksport…"), holder);
    siteExport->setObjectName(QStringLiteral("SiteStyleExport"));
    siteExport->setToolTip(tr("Moslamalarni faylga saqlash (boshqa kompyuterga ko'chirish uchun)"));
    auto* siteImport = new QPushButton(tr("Import…"), holder);
    siteImport->setObjectName(QStringLiteral("SiteStyleImport"));
    siteImport->setToolTip(tr("Fayldan moslamalarni olish — avval nima qo'shilishi ko'rsatiladi"));
    siteRow->addWidget(siteExport, 1);
    siteRow->addWidget(siteImport, 1);
    l->addLayout(siteRow);
    auto* siteClear = new QPushButton(tr("Hamma moslamalarni o'chirish"), holder);
    siteClear->setObjectName(QStringLiteral("Danger"));
    l->addWidget(siteClear);
    auto refreshSites = [siteCountLabel, siteList, siteRemove, siteExport, siteClear] {
        SiteStyleStore& st = SiteStyleStore::instance();
        const auto sum = st.summary();
        const int tpl = st.templates().size();
        siteCountLabel->setText(sum.isEmpty() && tpl == 0
                                    ? QObject::tr("Hali hech bir sayt moslanmagan.")
                                    : QObject::tr("%1 ta sayt moslangan, %2 ta blok shabloni saqlangan.").arg(sum.size()).arg(tpl));
        const QString keep = siteList->currentItem() ? siteList->currentItem()->data(Qt::UserRole).toString() : QString();
        siteList->clear();
        for (const auto& [domain, n] : sum) {
            auto* it = new QListWidgetItem(QObject::tr("%1 — %2 ta qoida").arg(domain).arg(n), siteList);
            it->setData(Qt::UserRole, domain);
            if (domain == keep) {
                siteList->setCurrentItem(it);
            }
        }
        siteList->setVisible(!sum.isEmpty());
        siteRemove->setVisible(!sum.isEmpty());
        siteRemove->setEnabled(siteList->currentItem() != nullptr);
        siteExport->setEnabled(!sum.isEmpty() || tpl > 0);
        siteClear->setEnabled(!sum.isEmpty() || tpl > 0);
    };
    refreshSites();
    connect(&SiteStyleStore::instance(), &SiteStyleStore::changed, siteList, refreshSites);
    connect(siteList, &QListWidget::currentItemChanged, siteRemove,
            [siteRemove](QListWidgetItem* cur) { siteRemove->setEnabled(cur != nullptr); });
    connect(siteRemove, &QPushButton::clicked, this, [this, siteList] {
        QListWidgetItem* it = siteList->currentItem();
        if (!it) {
            return;
        }
        const QString domain = it->data(Qt::UserRole).toString();
        if (confirm(this, tr("Saytni asliga qaytarish"),
                    tr("%1 uchun barcha moslamalar o'chiriladi va sayt asl ko'rinishiga qaytadi.").arg(domain),
                    tr("Qaytarish"))) {
            SiteStyleStore::instance().clearDomain(domain);
            emit message(tr("%1 asl ko'rinishiga qaytdi").arg(domain));
        }
    });
    connect(siteExport, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Moslamalarni saqlash"), QDir::home().filePath(QStringLiteral("robin-moslamalar.json")),
            tr("Robin moslamalari (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(SiteStyleStore::instance().exportPackage()) < 0) {
            QMessageBox::warning(this, tr("Eksport"), tr("Faylni yozib bo'lmadi: %1").arg(f.errorString()));
            return;
        }
        emit message(tr("Moslamalar saqlandi: %1").arg(QFileInfo(path).fileName()));
    });
    connect(siteImport, &QPushButton::clicked, this, [this] {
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
        const SiteImport imp = SiteStyleStore::parsePackage(f.read(2 * 1024 * 1024));
        SiteImportDialog dlg(imp, QFileInfo(path).fileName(), this);
        if (dlg.exec() == QDialog::Accepted && imp.usable()) {
            const int added = SiteStyleStore::instance().applyImport(imp);
            emit message(tr("Import qilindi: %1 ta yangi qoida").arg(added));
        }
    });
    connect(siteClear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Moslamalarni o'chirish"),
                    tr("Barcha saytlar asl ko'rinishiga qaytadi, blok shablonlari ham o'chiriladi."),
                    tr("O'chirish"))) {
            SiteStyleStore::instance().clearAll();
            emit message(tr("Sayt moslamalari o'chirildi"));
        }
    });
    muted(tr("Saytni moslash: sahifada o'ng tugmani bosib «Saytni moslash» ni tanlang, keyin elementni bosing. "
             "Yashirish, rang, ajratish va o'zingizning eslatmangiz faqat sizning kompyuteringizdagi ko'rinishni "
             "o'zgartiradi. Kirish, to'lov, parol, rozilik va ruxsat oynalariga tegib bo'lmaydi. Import faylida "
             "faqat qoidalar bo'ladi — skript hech qachon ishga tushirilmaydi."));

    // Tildan mustaqil o'qish (lug'at)
    section(tr("TILDAN MUSTAQIL O'QISH"));
    auto* dictCount = new QLabel(holder);
    dictCount->setObjectName(QStringLiteral("DictCount"));
    dictCount->setWordWrap(true);
    l->addWidget(dictCount);
    auto* dictRow = new QHBoxLayout();
    auto* dictExport = new QPushButton(tr("Eksport (CSV)…"), holder);
    dictExport->setObjectName(QStringLiteral("DictExport"));
    dictExport->setToolTip(tr("Lug'atni CSV faylga saqlash — Excel'da ochiladi"));
    auto* dictImport = new QPushButton(tr("Import (CSV)…"), holder);
    dictImport->setObjectName(QStringLiteral("DictImport"));
    dictImport->setToolTip(tr("CSV fayldan so'zlar olish — avval nima qo'shilishi ko'rsatiladi"));
    dictRow->addWidget(dictExport, 1);
    dictRow->addWidget(dictImport, 1);
    l->addLayout(dictRow);
    auto* dictClear = new QPushButton(tr("Lug'atni butunlay o'chirish"), holder);
    dictClear->setObjectName(QStringLiteral("Danger"));
    l->addWidget(dictClear);
    auto refreshDict = [dictCount, dictExport, dictClear] {
        DictionaryStore& ds = DictionaryStore::instance();
        const int n = ds.count();
        dictCount->setText(n == 0 ? QObject::tr("Lug'at bo'sh.")
                                  : QObject::tr("Lug'atda %1 ta so'z: yangi %2, o'rganyapman %3, bilaman %4.")
                                        .arg(n).arg(ds.count(0)).arg(ds.count(1)).arg(ds.count(2)));
        dictExport->setEnabled(n > 0);
        dictClear->setEnabled(n > 0);
    };
    refreshDict();
    connect(&DictionaryStore::instance(), &DictionaryStore::changed, dictCount, refreshDict);
    connect(dictExport, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Lug'atni saqlash"), QDir::home().filePath(QStringLiteral("robin-lugat.csv")),
            tr("CSV fayl (*.csv)"));
        if (path.isEmpty()) {
            return;
        }
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(DictionaryStore::instance().exportCsv()) < 0) {
            QMessageBox::warning(this, tr("Eksport"), tr("Faylni yozib bo'lmadi: %1").arg(f.errorString()));
            return;
        }
        emit message(tr("Lug'at saqlandi: %1").arg(QFileInfo(path).fileName()));
    });
    connect(dictImport, &QPushButton::clicked, this, [this] {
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
        const DictImport imp = DictionaryStore::instance().parseCsv(f.read(dict::kMaxImportBytes + 1));
        DictImportDialog dlg(imp, QFileInfo(path).fileName(), this);
        if (dlg.exec() == QDialog::Accepted && imp.usable()) {
            const int added = DictionaryStore::instance().applyImport(imp);
            emit message(tr("Lug'atga %1 ta so'z qo'shildi").arg(added));
        }
    });
    connect(dictClear, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Lug'atni o'chirish"),
                    tr("Lug'atdagi barcha %1 ta so'z, izoh va misollar o'chiriladi. Buni qaytarib bo'lmaydi — "
                       "kerak bo'lsa avval eksport qiling.").arg(DictionaryStore::instance().count()),
                    tr("O'chirish"))) {
            DictionaryStore::instance().clearAll();
            emit message(tr("Lug'at o'chirildi"));
        }
    });
    muted(tr("Sahifada so'zni belgilang, o'ng tugma → «Lug'atga qo'shish» (Ctrl+Shift+Y). O'zingizning izohingiz, "
             "darajangiz va so'z uchragan gap saqlanadi. Lug'at panelida ochiq sahifada uchragan so'zlaringiz "
             "ko'rinadi. Hammasi shu kompyuterda; kiritish maydonlari, maxfiy oyna va to'lov/kirish sahifalaridan "
             "so'z olinmaydi."));
    muted(tr("Tarjima va ikki tilli subtitr hozircha o'chiq: ular tarjima xizmati yoki modelni talab qiladi. "
             "Hech bir matn tashqariga yuborilmaydi."));

    // Bolalar bo'limi (alohida vidjet: ui/KidsSettings)
    if (!maxfiy_) {
        section(tr("BOLALAR BO'LIMI"));
        auto* kids = new KidsSettings(holder);
        connect(kids, &KidsSettings::message, this, &SettingsPage::message);
        l->addWidget(kids);
    }

    // Ruxsatlar va maxfiylik
    section(tr("RUXSATLAR VA MAXFIYLIK"));
    muted(tr("Joylashuv, kamera, mikrofon va bildirishnomalar: sayt so'raganda har safar sizdan so'raladi. "
             "Javob bermasangiz — rad etiladi. Ruxsat faqat shu sahifa ochiq turganda amal qiladi."));
    muted(tr("Sertifikat xatolari hech qachon avtomatik qabul qilinmaydi. Robin hech qanday telemetriya yubormaydi."));

    section(tr("MA'LUMOTLARNI TOZALASH"));
    auto* clearRow = new QHBoxLayout();
    auto* cHist = new QPushButton(tr("Tarix"), holder);
    auto* cCache = new QPushButton(tr("Kesh"), holder);
    auto* cCookie = new QPushButton(tr("Cookie fayllar"), holder);
    for (auto* b : {cHist, cCache, cCookie}) {
        b->setObjectName(QStringLiteral("Danger"));
        clearRow->addWidget(b);
    }
    l->addLayout(clearRow);
    connect(cHist, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Tarixni tozalash"), tr("Butun tashriflar tarixi o'chiriladi."), tr("O'chirish"))) {
            Storage::instance().clearVisits();
            emit message(tr("Tarix tozalandi"));
        }
    });
    connect(cCache, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Keshni tozalash"), tr("Saytlarning vaqtinchalik fayllari o'chiriladi."), tr("O'chirish"))) {
            ProfileManager::instance().clearCache();
            emit message(tr("Kesh tozalandi"));
        }
    });
    connect(cCookie, &QPushButton::clicked, this, [this] {
        if (confirm(this, tr("Cookie fayllarni o'chirish"),
                    tr("Barcha saytlardagi kirishlar (login) bekor bo'ladi."), tr("O'chirish"))) {
            ProfileManager::instance().clearCookies();
            emit message(tr("Cookie fayllar o'chirildi"));
        }
    });
    if (maxfiy_) {
        muted(tr("Bu maxfiy oyna. Uning ma'lumotlari oyna yopilganda o'zi o'chadi; yuqoridagi tugmalar oddiy profilga tegishli."));
    }
    l->addStretch(1);
}

// ------------------------------------------------------------------ SidePanel

SidePanel::SidePanel(bool maxfiy, DownloadManager* dm, QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("SidePanel"));
    setAttribute(Qt::WA_StyledBackground);
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(18, 14, 14, 14);
    l->setSpacing(10);
    auto* head = new QHBoxLayout();
    title_ = new QLabel(this);
    title_->setObjectName(QStringLiteral("PanelTitle"));
    close_ = new QToolButton(this);
    close_->setAutoRaise(true);
    close_->setFixedSize(32, 32);
    close_->setIconSize(QSize(18, 18));
    close_->setToolTip(tr("Yopish (Esc)"));
    close_->setAccessibleName(tr("Panelni yopish"));
    connect(close_, &QToolButton::clicked, this, &SidePanel::closePanel);
    head->addWidget(title_, 1);
    head->addWidget(close_);
    l->addLayout(head);
    stack_ = new QStackedWidget(this);
    history_ = new HistoryPage(maxfiy, stack_);
    memory_ = new MemoryPage(maxfiy, stack_);
    dictionary_ = new DictionaryPage(maxfiy, stack_);
    bookmarks_ = new BookmarksPage(stack_);
    downloads_ = new DownloadsPage(dm, stack_);
    settings_ = new SettingsPage(maxfiy, stack_);
    stack_->addWidget(history_);
    stack_->addWidget(memory_);
    stack_->addWidget(dictionary_);
    stack_->addWidget(bookmarks_);
    stack_->addWidget(downloads_);
    stack_->addWidget(settings_);
    l->addWidget(stack_, 1);
    connect(history_, &HistoryPage::openUrl, this, &SidePanel::openUrl);
    connect(bookmarks_, &BookmarksPage::openUrl, this, &SidePanel::openUrl);
    connect(settings_, &SettingsPage::message, this, &SidePanel::message);
    connect(settings_, &SettingsPage::openUrl, this, &SidePanel::openUrl);
    connect(memory_, &MemoryPage::message, this, &SidePanel::message);
    connect(memory_, &MemoryPage::openTarget, this, &SidePanel::openMemory);
    connect(memory_, &MemoryPage::restoreGroup, this, &SidePanel::restoreGroup);
    connect(memory_, &MemoryPage::rememberSite, this, [this] { emit memoryAction(QStringLiteral("rememberSite")); });
    connect(memory_, &MemoryPage::forgetSite, this, [this] { emit memoryAction(QStringLiteral("forgetSite")); });
    connect(memory_, &MemoryPage::rememberPage, this, [this] { emit memoryAction(QStringLiteral("rememberPage")); });
    connect(dictionary_, &DictionaryPage::message, this, &SidePanel::message);
    connect(dictionary_, &DictionaryPage::findInPage, this, &SidePanel::findInPage);
    connect(dictionary_, &DictionaryPage::openUrl, this, [this](const QUrl& u) { emit openUrl(u, true); });
    connect(dictionary_, &DictionaryPage::removed, this, &SidePanel::dictionaryRemoved);
    connect(&Theme::instance(), &Theme::changed, this, [this] {
        close_->setIcon(Icons::get(Ic::Close, Theme::instance().palette().matn));
        if (!current_.isEmpty()) {
            showPage(current_);
        }
    });
    close_->setIcon(Icons::get(Ic::Close, Theme::instance().palette().matn));
    hide();
}

void SidePanel::showPage(const QString& key)
{
    current_ = key;
    if (key == QLatin1String("history")) {
        title_->setText(tr("Tarix"));
        stack_->setCurrentWidget(history_);
        history_->reload();
        history_->focusSearch();
    } else if (key == QLatin1String("memory")) {
        title_->setText(tr("Xotira"));
        stack_->setCurrentWidget(memory_);
        emit memoryShown();
        memory_->reload();
        memory_->focusSearch();
    } else if (key == QLatin1String("dictionary")) {
        title_->setText(tr("Lug'at"));
        stack_->setCurrentWidget(dictionary_);
        dictionary_->reload();
        emit dictionaryShown();
        dictionary_->focusSearch();
    } else if (key == QLatin1String("bookmarks")) {
        title_->setText(tr("Xatcho'plar"));
        stack_->setCurrentWidget(bookmarks_);
        bookmarks_->reload();
        bookmarks_->focusSearch();
    } else if (key == QLatin1String("downloads")) {
        title_->setText(tr("Yuklamalar"));
        stack_->setCurrentWidget(downloads_);
        downloads_->reload();
        close_->setFocus();
    } else {
        current_ = QStringLiteral("settings");
        title_->setText(tr("Sozlamalar"));
        stack_->setCurrentWidget(settings_);
        close_->setFocus();
    }
    reposition();
    show();
    raise();
}

void SidePanel::closePanel()
{
    if (isHidden()) {
        return;
    }
    hide();
    current_.clear();
    emit closed();
}

void SidePanel::reposition()
{
    if (!parentWidget()) {
        return;
    }
    const QWidget* p = parentWidget();
    const int w = std::min(kKenglik, p->width() - 24);
    setGeometry(p->width() - w - 10, 10, w, p->height() - 20);
}

bool SidePanel::eventFilter(QObject* obj, QEvent* e)
{
    return QFrame::eventFilter(obj, e);
}

void SidePanel::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        closePanel();
        return;
    }
    QFrame::keyPressEvent(e);
}

// ------------------------------------------------------------------ BookmarkDialog

BookmarkDialog::BookmarkDialog(qint64 id, const QString& title, const QString& url, const QString& folder, QWidget* parent)
    : QDialog(parent), id_(id)
{
    setWindowTitle(id ? tr("Xatcho'pni tahrirlash") : tr("Xatcho'p qo'shish"));
    setMinimumWidth(440);
    auto* f = new QFormLayout(this);
    f->setContentsMargins(20, 20, 20, 16);
    f->setSpacing(12);
    title_ = new QLineEdit(title, this);
    url_ = new QLineEdit(url, this);
    folder_ = new QComboBox(this);
    folder_->setEditable(true);
    folder_->addItem(tr("(papkasiz)"), QString());
    for (const QString& fo : Storage::instance().folders()) {
        folder_->addItem(fo, fo);
    }
    if (!folder.isEmpty()) {
        const int i = folder_->findData(folder);
        folder_->setCurrentIndex(i >= 0 ? i : 0);
    }
    folder_->lineEdit()->setPlaceholderText(tr("Yangi papka nomini yozing"));
    f->addRow(tr("Nomi"), title_);
    f->addRow(tr("Manzil"), url_);
    f->addRow(tr("Papka"), folder_);
    auto* bb = new QDialogButtonBox(this);
    QPushButton* save = bb->addButton(tr("Saqlash"), QDialogButtonBox::AcceptRole);
    save->setObjectName(QStringLiteral("Primary"));
    save->setDefault(true);
    bb->addButton(tr("Bekor qilish"), QDialogButtonBox::RejectRole);
    if (id) {
        QPushButton* del = bb->addButton(tr("O'chirish"), QDialogButtonBox::DestructiveRole);
        del->setObjectName(QStringLiteral("Danger"));
        connect(del, &QPushButton::clicked, this, [this] {
            Storage::instance().removeBookmark(id_);
            reject();
        });
    }
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(bb, &QDialogButtonBox::accepted, this, [this] {
        const auto r = UrlInput::resolve(url_->text(), QString());
        if (r.kind != UrlInputResult::Kind::Manzil) {
            url_->setFocus();
            url_->setStyleSheet(QStringLiteral("border: 2px solid %1;").arg(Theme::instance().palette().xato.name()));
            return;
        }
        QString folder = folder_->currentText().trimmed();
        if (folder == tr("(papkasiz)")) {
            folder.clear();
        }
        const QString t = title_->text().trimmed().isEmpty() ? r.url.host() : title_->text().trimmed();
        if (id_) {
            Bookmark b;
            b.id = id_;
            b.title = t;
            b.url = r.url.toString();
            b.folder = folder;
            Storage::instance().updateBookmark(b);
        } else {
            Storage::instance().addBookmark(t, r.url.toString(), folder);
        }
        accept();
    });
    title_->setFocus();
    title_->selectAll();
}

void BookmarkDialog::editForPage(const QString& title, const QUrl& url, QWidget* parent)
{
    if (url.isEmpty()) {
        return;
    }
    const auto existing = Storage::instance().bookmarkForUrl(url.toString());
    if (existing) {
        BookmarkDialog d(existing->id, existing->title, existing->url, existing->folder, parent);
        d.exec();
    } else {
        BookmarkDialog d(0, title, url.toString(), QString(), parent);
        d.exec();
    }
}

} // namespace robin
