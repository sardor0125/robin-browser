// SessionKeeper — ochiq oddiy oynalar sessiyasini saqlash va qayta ochish.
//
//   * Har o'zgarishdan ~2 soniya keyin barcha oddiy (maxfiy bo'lmagan) oynalar birga
//     session.json'ga yoziladi — Robin kutilmaganda yopilsa ham varaqlar yo'qolmaydi.
//   * Ilova butunlay yopilayotganda (quit) hamma oynalar bitta faylga birga saqlanadi:
//     oynalar ketma-ket yopilganda bir-birining sessiyasini ustidan yozib yubormaydi.
//   * «Sessiyani saqlash» o'chirilsa — eski fayl o'chiriladi va «Davom etish» taklif qilinmaydi.
//   * Ishga tushganda oldingi seans xotirada turadi: yangi varaqdagi «Davom etish» uni
//     (barcha oynalari bilan) shu yerdan oladi.
#pragma once

#include "SessionStore.h"

#include <QList>
#include <QObject>
#include <QStringList>

class QTimer;

namespace robin {

class BrowserWindow;

class SessionKeeper : public QObject {
    Q_OBJECT
public:
    static SessionKeeper& instance();

    // O'zgarish bo'ldi: bir necha soniyadan keyin saqlanadi (ketma-ket chaqiruvlar birlashadi).
    void schedule();
    // Hozir saqlash. false — yozib bo'lmadi (foydalanuvchiga bir marta aytiladi).
    bool saveNow();
    int saveCount() const { return saves_; }
    void setDelayMs(int ms);

    // Butun ilova yopilmoqda: hamma oynalar birga saqlanadi, keyin oynalar yopiladi.
    void quitAll();
    bool quitting() const { return quitting_; }

    // Oldingi seans (yangi varaqdagi «Davom etish» uchun).
    void setPending(const QList<WindowState>& s);
    const QList<WindowState>& pending() const { return pending_; }
    bool hasPending() const { return SessionStore::realTabCount(pending_) > 0; }
    void clearPending();
    // «Davom etish» bosildi: birinchi oyna `into` ga, qolganlari yangi oynalarga tiklanadi.
    void resumeInto(BrowserWindow* into);

    // Ishga tushish: sessiya (sozlamaga qarab tiklanadi yoki taklif qilinadi) va buyruq
    // qatoridagi manzillar (ikkala holatda ham ochiladi, oxirgisi faol bo'ladi).
    // Birinchi oyna qaytariladi (hali ko'rsatilmagan).
    static BrowserWindow* openStartup(const QStringList& args);

signals:
    void saveFailed();

private:
    SessionKeeper();
    QList<WindowState> collect() const;

    QTimer* timer_ = nullptr;
    bool quitting_ = false;
    bool failReported_ = false;
    int saves_ = 0;
    QList<WindowState> pending_;
};

} // namespace robin
