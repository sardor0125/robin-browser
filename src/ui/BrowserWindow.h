// BrowserWindow — Robin oynasi. Bu yerda faqat «yig'uvchi» mantiq:
// yon panel, asboblar qatori, varaqlar va qatlamlarni bir-biriga ulaydi.
// Har bir qism alohida faylda, shuning uchun o'zgartirish oson.
#pragma once

#include "BrowserTab.h"
#include "SessionStore.h"

#include <QList>
#include <QMainWindow>
#include <QPointer>
#include <QUrl>

class QStackedLayout;
class QMenu;

namespace robin {

class Sidebar;
class Toolbar;
class SidePanel;
class CommandPalette;
class FindBar;
class Toast;
class LoadingBar;
class PermissionBar;
class StatusBubble;
class FocusController;
class DownloadManager;
struct Suggestion;
struct PaletteItem;

class BrowserWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit BrowserWindow(bool maxfiy, QWidget* parent = nullptr);
    ~BrowserWindow() override;

    bool isPrivate() const { return maxfiy_; }
    static QList<BrowserWindow*> windows();

    // Varaqlar
    BrowserTab* addTab(const QUrl& url = {}, bool activate = true, bool afterCurrent = true);
    void closeTab(int index);
    void setCurrent(int index);
    int currentIndex() const { return current_; }
    int tabCount() const { return tabs_.size(); }
    BrowserTab* tabAt(int i) const { return tabs_.value(i); }
    BrowserTab* currentTab() const { return tabs_.value(current_); }
    void moveTab(int from, int to);
    void reopenClosedTab();
    void restoreSession(const WindowState& st);
    WindowState sessionState() const;

    // Sinovlar va skrinshotlar uchun
    Sidebar* sidebar() const { return sidebar_; }
    Toolbar* toolbar() const { return toolbar_; }
    SidePanel* sidePanel() const { return panel_; }
    CommandPalette* palette() const { return palette_; }
    void openPanel(const QString& key);
    void toggleFocusMode();
    void showToast(const QString& text);

protected:
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;
    void changeEvent(QEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    void buildUi();
    void buildActions();
    void connectTab(BrowserTab* tab);
    void refreshTabs();
    void scheduleRefresh(bool chrome);
    void refreshChrome();
    void layoutOverlays();
    void showTabMenu(int index, const QPoint& globalPos);
    void showMoreMenu();
    void showSiteInfo();
    void fillHistoryMenu(QMenu* menu, bool forward);
    void onSuggestion(const Suggestion& s);
    QList<Suggestion> tabSuggestions() const;
    QList<PaletteItem> paletteItems();
    void find(const QString& text, bool backward, bool caseSensitive);
    void zoomBy(int step);
    void toggleFullScreen();
    void onPermission();
    void applyDarkCaption();
    void updateFrameMode();
    void saveSessionIfLast();

    bool maxfiy_;
    bool refreshPending_ = false;
    bool refreshChromePending_ = false;
    QUrl bookmarkCheckedUrl_;
    bool bookmarkedCached_ = false;
    bool bookmarksDirty_ = true;
    bool compact_ = false;
    QList<BrowserTab*> tabs_;
    int current_ = -1;
    QList<TabState> closed_;

    QWidget* root_ = nullptr;
    Sidebar* sidebar_ = nullptr;
    Toolbar* toolbar_ = nullptr;
    QWidget* content_ = nullptr;
    QStackedLayout* stack_ = nullptr;
    SidePanel* panel_ = nullptr;
    CommandPalette* palette_ = nullptr;
    FindBar* findBar_ = nullptr;
    Toast* toast_ = nullptr;
    LoadingBar* loading_ = nullptr;
    PermissionBar* permission_ = nullptr;
    StatusBubble* status_ = nullptr;
    FocusController* focus_ = nullptr;
    DownloadManager* downloads_ = nullptr;

    bool webFullScreen_ = false;
    bool sidebarWasVisible_ = true;
    bool closing_ = false;
};

} // namespace robin
