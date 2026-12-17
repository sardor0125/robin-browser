#include "Panels.h"

#include <QApplication>

#include "Notice.h"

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
#include <QScrollBar>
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
    // B08: ko'rsatilgan yozuvlar soni va davomini olish.
    count_ = new QLabel(this);
    count_->setObjectName(QStringLiteral("Muted"));
    count_->setAccessibleName(tr("Ko'rsatilgan yozuvlar soni"));
    more_ = new QPushButton(tr("Yana ko'rsatish"), this);
    more_->setObjectName(QStringLiteral("HistoryMore"));
    auto* foot = new QHBoxLayout();
    foot->addWidget(count_, 1);
    foot->addWidget(more_);
    l->addLayout(foot);
    connect(more_, &QPushButton::clicked, this, [this] {
        limit_ += kPageSize;
        const int keep = tree_->verticalScrollBar()->value();
        reload();
        tree_->verticalScrollBar()->setValue(keep);
    });

    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(180);
    connect(search_, &QLineEdit::textChanged, timer, qOverload<>(&QTimer::start));
    connect(search_, &QLineEdit::textChanged, this, [this] { limit_ = kPageSize; });
    connect(timer, &QTimer::timeout, this, &HistoryPage::reload);
    connect(range_, &QComboBox::currentIndexChanged, this, [this] {
        limit_ = kPageSize;
        reload();
    });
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
            if (!Storage::instance().removeVisit(id)) {
                notice::failed(this, tr("Tashrif tarixdan o'chirilmadi."), Storage::instance().lastError());
            }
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
    // Bitta ortiqcha yozuv so'raladi — davomi bormi, shundan bilinadi. Tartib (vaqt, id) bo'yicha
    // qat'iy, shuning uchun kengaytirilgan ro'yxatda takror yozuv bo'lmaydi.
    QList<Visit> vs = Storage::instance().visits(search_->text().trimmed(), from, to, limit_ + 1);
    const bool davomi = vs.size() > limit_;
    if (davomi) {
        vs.removeLast();
    }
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
    count_->setVisible(!vs.isEmpty());
    count_->setText(davomi ? tr("Oxirgi %1 ta yozuv ko'rsatilmoqda").arg(vs.size())
                           : tr("%1 ta yozuv").arg(vs.size()));
    more_->setVisible(davomi);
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
    if (Storage::instance().clearVisits(from, {}) < 0) {
        notice::failed(this, tr("Tarix tozalanmadi."), Storage::instance().lastError());
    }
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
                    int failed = 0;
                    for (Bookmark b : Storage::instance().bookmarks()) {
                        if (b.folder == folder) {
                            b.folder = e->text().trimmed();
                            failed += Storage::instance().updateBookmark(b) ? 0 : 1;
                        }
                    }
                    if (failed > 0) {
                        notice::failed(this, tr("%1 ta xatcho'p yangi papkaga o'tmadi.").arg(failed),
                                       Storage::instance().lastError());
                    }
                }
            } else if (a == del) {
                int failed = 0;
                for (Bookmark b : Storage::instance().bookmarks()) {
                    if (b.folder == folder) {
                        b.folder.clear();
                        failed += Storage::instance().updateBookmark(b) ? 0 : 1;
                    }
                }
                if (failed > 0) {
                    notice::failed(this, tr("%1 ta xatcho'p papkadan chiqarilmadi.").arg(failed),
                                   Storage::instance().lastError());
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
            if (!Storage::instance().removeBookmark(id)) {
                notice::failed(this, tr("Xatcho'p o'chirilmadi."), Storage::instance().lastError());
            }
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
    scroll_ = scroll;
    scroll->setObjectName(QStringLiteral("DownloadsScroll"));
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
    connect(dm_, &DownloadManager::itemChanged, this, &DownloadsPage::updateItem);
    reload();
}

namespace {
QString downloadStatus(const DownloadItem& d)
{
    switch (d.state) {
    case DownloadItem::State::Kutilmoqda:
        return QObject::tr("Boshlanmoqda…");
    case DownloadItem::State::Yuklanmoqda:
        return d.total > 0 ? QObject::tr("%1 / %2").arg(sizeText(d.received), sizeText(d.total)) : sizeText(d.received);
    case DownloadItem::State::Pauza:
        return QObject::tr("To'xtatildi · %1").arg(sizeText(d.received));
    case DownloadItem::State::Tugadi:
        return QObject::tr("Tayyor · %1").arg(sizeText(d.received));
    case DownloadItem::State::BekorQilindi:
        return QObject::tr("Bekor qilindi");
    case DownloadItem::State::Xato:
        return QObject::tr("Xato: %1").arg(d.error.isEmpty() ? QObject::tr("noma'lum") : d.error);
    }
    return {};
}

void setBarValue(QProgressBar* bar, const DownloadItem& d)
{
    if (d.total > 0) {
        bar->setRange(0, 1000);
        bar->setValue(int(1000.0 * d.received / d.total));
    } else {
        bar->setRange(0, 0);
    }
}
} // namespace

void DownloadsPage::updateItem(int id)
{
    const auto it = cards_.constFind(id);
    if (it == cards_.constEnd()) {
        return;
    }
    for (const DownloadItem& d : dm_->items()) {
        if (d.id == id) {
            if (it->status) {
                it->status->setText(downloadStatus(d));
            }
            if (it->bar) {
                setBarValue(it->bar, d);
            }
            return;
        }
    }
}

void DownloadsPage::reload()
{
    ++rebuilds_;
    folder_->setText(tr("Saqlanadigan joy: %1").arg(QDir::toNativeSeparators(Settings::instance().downloadDir())));
    // Qayta qurishdan oldin: surish joyi va qaysi kartaning qaysi tugmasida fokus turgani.
    const int surish = scroll_ ? scroll_->verticalScrollBar()->value() : 0;
    int fokusId = 0;
    QString fokusTugma;
    if (QWidget* f = QApplication::focusWidget(); f && isAncestorOf(f)) {
        fokusId = f->property("downloadId").toInt();
        fokusTugma = f->objectName();
    }
    cards_.clear();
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
        const QString status = downloadStatus(d);
        CardRefs refs;
        if (d.state == DownloadItem::State::Yuklanmoqda || d.state == DownloadItem::State::Pauza
            || d.state == DownloadItem::State::Kutilmoqda) {
            auto* bar = new QProgressBar(card);
            bar->setTextVisible(false);
            bar->setFixedHeight(4);
            setBarValue(bar, d);
            refs.bar = bar;
            bar->setStyleSheet(QStringLiteral("QProgressBar { background: %1; border: none; border-radius: 2px; }"
                                              "QProgressBar::chunk { background: %2; border-radius: 2px; }")
                                   .arg(pal.chegara.name(), pal.urgu.name()));
            cl->addWidget(bar);
        }
        auto* bottom = new QHBoxLayout();
        auto* st = new QLabel(status, card);
        st->setObjectName(QStringLiteral("Muted"));
        refs.status = st;
        if (d.state == DownloadItem::State::Xato) {
            st->setStyleSheet(QStringLiteral("color: %1;").arg(pal.xato.name()));
        }
        bottom->addWidget(st, 1);
        const int id = d.id;
        auto btn = [card, id](const QString& t, const char* nom) {
            auto* b = new QPushButton(t, card);
            b->setCursor(Qt::PointingHandCursor);
            b->setObjectName(QLatin1String(nom));
            b->setProperty("downloadId", id);
            return b;
        };
        if (d.state == DownloadItem::State::Yuklanmoqda) {
            if (d.request) {
                auto* p = btn(tr("Pauza"), "DownloadPause");
                connect(p, &QPushButton::clicked, dm_, [this, id] { dm_->pause(id); });
                bottom->addWidget(p);
            }
        }
        if (d.state == DownloadItem::State::Pauza) {
            auto* r = btn(tr("Davom ettirish"), "DownloadResume");
            connect(r, &QPushButton::clicked, dm_, [this, id] { dm_->resume(id); });
            bottom->addWidget(r);
        }
        if (d.state == DownloadItem::State::Yuklanmoqda || d.state == DownloadItem::State::Pauza
            || d.state == DownloadItem::State::Kutilmoqda) {
            auto* c = btn(tr("Bekor qilish"), "DownloadCancel");
            connect(c, &QPushButton::clicked, dm_, [this, id] { dm_->cancel(id); });
            bottom->addWidget(c);
        }
        if (d.state == DownloadItem::State::Tugadi) {
            auto* f = btn(tr("Papkada ko'rsatish"), "DownloadShow");
            connect(f, &QPushButton::clicked, dm_, [this, id] { dm_->showInFolder(id); });
            bottom->addWidget(f);
        }
        cl->addLayout(bottom);
        list_->insertWidget(list_->count() - 1, card);
        cards_.insert(id, refs);
    }
    empty_->setVisible(items.isEmpty());
    if (scroll_) {
        if (QWidget* h = scroll_->widget(); h && h->layout()) {
            h->layout()->activate();
        }
        scroll_->verticalScrollBar()->setValue(surish);
    }
    if (fokusId > 0) {
        // Fokus o'sha yuklamaning o'sha (yoki birinchi mavjud) tugmasiga qaytadi.
        QPushButton* topildi = nullptr;
        for (QPushButton* b : findChildren<QPushButton*>()) {
            if (b->property("downloadId").toInt() == fokusId) {
                if (!topildi || b->objectName() == fokusTugma) {
                    topildi = b;
                }
            }
        }
        if (topildi) {
            topildi->setFocus(Qt::OtherFocusReason);
        }
    }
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
        // "settings/lugat" — sozlamalarning ma'lum bo'limiga to'g'ridan-to'g'ri.
        const QString section = key.startsWith(QLatin1String("settings/")) ? key.mid(9) : QString();
        current_ = QStringLiteral("settings");
        title_->setText(tr("Sozlamalar"));
        stack_->setCurrentWidget(settings_);
        close_->setFocus();
        if (!section.isEmpty()) {
            reposition();
            show();
            raise();
            QTimer::singleShot(0, settings_, [this, section] { settings_->showSection(section); });
            return;
        }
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
    // Sozlamalar keng: chapda bo'limlar, o'ngda kartalar. Qolgan panellar tor.
    const int want = current_ == QLatin1String("settings") ? SettingsPage::kKenglik : kKenglik;
    const int w = std::min(want, p->width() - 24);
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
            if (!Storage::instance().removeBookmark(id_)) {
                notice::failed(this, tr("Xatcho'p o'chirilmadi."), Storage::instance().lastError());
                return;
            }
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
            if (!Storage::instance().updateBookmark(b)) {
                notice::failed(this, tr("Xatcho'p saqlanmadi."), Storage::instance().lastError());
                return;   // oyna ochiq qoladi — yozilganlar yo'qolmaydi
            }
        } else if (Storage::instance().addBookmark(t, r.url.toString(), folder) == 0) {
            notice::failed(this, tr("Xatcho'p saqlanmadi."), Storage::instance().lastError());
            return;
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
