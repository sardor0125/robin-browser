// WebView — QWebEngineView: o'zbekcha kontekst menyusi va sichqonchaning
// yon tugmalari (orqaga/oldinga) NavigationController orqali.
#pragma once

#include <QWebEngineView>

namespace robin {

class WebView : public QWebEngineView {
    Q_OBJECT
public:
    explicit WebView(QWidget* parent = nullptr);

    void localizeActions();

signals:
    void backRequested();
    void forwardRequested();
    void liveAddRequested();   // «Bosh sahifaga qo'shish» — qiymatni kuzatish
    void siteEditRequested();  // «Saytni moslash» rejimi
    void dictAddRequested(const QString& selected);   // «Lug'atga qo'shish»
    void captureRequested();   // «Hududdan olish» (Alt+C)

protected:
    void contextMenuEvent(QContextMenuEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;
    void childEvent(QChildEvent* e) override;
};

} // namespace robin
