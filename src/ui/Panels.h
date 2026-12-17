// Panels — o'ng tomondagi yon panel va uning sahifalari:
//   Tarix, Xatcho'plar, Yuklamalar, Sozlamalar (bir vaqtda bittasi).
// Panel kontent ustida suzib turadi va sahifani siqmaydi. Esc yopadi.
// Shu yerda xatcho'p tahrirlash oynasi (BookmarkDialog) ham bor.
#pragma once

#include <QDialog>
#include <QFrame>
#include <QHash>
#include <QUrl>

#include "MemoryCapture.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;

namespace robin {

class DictionaryPage;
class DownloadManager;
class MemoryPage;
struct DictEntry;
struct Bookmark;

class HistoryPage : public QWidget {
    Q_OBJECT
public:
    explicit HistoryPage(bool maxfiy, QWidget* parent = nullptr);
    void reload();
    void focusSearch();

signals:
    void openUrl(const QUrl& url, bool newTab);

private:
    void clearMenu();
    QLineEdit* search_;
    QComboBox* range_;
    QTreeWidget* tree_;
    QLabel* empty_;
};

class BookmarksPage : public QWidget {
    Q_OBJECT
public:
    explicit BookmarksPage(QWidget* parent = nullptr);
    void reload();
    void focusSearch();

signals:
    void openUrl(const QUrl& url, bool newTab);

private:
    QLineEdit* search_;
    QTreeWidget* tree_;
    QLabel* empty_;
};

class DownloadsPage : public QWidget {
    Q_OBJECT
public:
    DownloadsPage(DownloadManager* dm, QWidget* parent = nullptr);
    void reload();

private:
    DownloadManager* dm_;
    QLabel* folder_;
    QVBoxLayout* list_;
    QLabel* empty_;
};

class SettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit SettingsPage(bool maxfiy, QWidget* parent = nullptr);

signals:
    void message(const QString& text);
    void openUrl(const QUrl& url, bool newTab);

private:
    bool maxfiy_;
};

class SidePanel : public QFrame {
    Q_OBJECT
public:
    SidePanel(bool maxfiy, DownloadManager* dm, QWidget* parent = nullptr);

    QString current() const { return current_; }
    void showPage(const QString& key);   // history / memory / dictionary / bookmarks / downloads / settings
    MemoryPage* memoryPage() const { return memory_; }
    DictionaryPage* dictionaryPage() const { return dictionary_; }
    void closePanel();
    void reposition();

    static constexpr int kKenglik = 392;

signals:
    void openUrl(const QUrl& url, bool newTab);
    void closed();
    void message(const QString& text);
    void openMemory(const robin::MemoryTarget& target, bool newTab);
    void restoreGroup(const robin::MemoryGroup& group);
    void memoryAction(const QString& action);   // rememberSite / forgetSite / rememberPage
    void memoryShown();
    void dictionaryShown();
    void findInPage(const QString& text);
    void dictionaryRemoved(const robin::DictEntry& entry);

protected:
    bool eventFilter(QObject* obj, QEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    QLabel* title_;
    QToolButton* close_;
    QStackedWidget* stack_;
    HistoryPage* history_;
    MemoryPage* memory_;
    DictionaryPage* dictionary_;
    BookmarksPage* bookmarks_;
    DownloadsPage* downloads_;
    SettingsPage* settings_;
    QString current_;
};

class BookmarkDialog : public QDialog {
    Q_OBJECT
public:
    // id == 0 — yangi xatcho'p.
    BookmarkDialog(qint64 id, const QString& title, const QString& url, const QString& folder, QWidget* parent = nullptr);

    // Joriy sahifa uchun: bor bo'lsa tahrirlash, yo'q bo'lsa qo'shish oynasi.
    static void editForPage(const QString& title, const QUrl& url, QWidget* parent);

private:
    qint64 id_;
    QLineEdit* title_;
    QLineEdit* url_;
    QComboBox* folder_;
};

} // namespace robin
