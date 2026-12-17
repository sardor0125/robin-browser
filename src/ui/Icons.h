// Icons — Robin ikonkalari. Hammasi bir xil uslubdagi vektor (SVG) chiziqlar:
// 24×24 maydon, 1.8 px chiziq, yumaloq uchlar. Ekran masshtabi (100–200%)
// qanday bo'lsa ham aniq chiziladi, chunki har o'lchamda qayta render qilinadi.
// Rang mavzudan olinadi, shuning uchun mavzu almashganda ikonkalarni qayta so'rang.
#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace robin {

enum class Ic {
    Back, Forward, Reload, Stop, Close, Plus, Globe, Lock, Warning, Star, StarFilled,
    Filter, FilterActive, More, SidebarCollapse, SidebarExpand, History, Bookmark, Download,
    Settings, Search, Sliders, Speaker, SpeakerMuted, Pin, Minimize, Maximize, Restore,
    Folder, Trash, Edit, Private, Pause, Play, Check, Duplicate, Info, Reopen, Fullscreen,
    File, Puzzle, Memory, Dictionary, Palette, Gauge, Pulse, Kids, Shield, Focus, Brush, Download2
};

class Icons {
public:
    // `rang` bo'sh bo'lsa joriy mavzuning asosiy matn rangi olinadi.
    static QIcon get(Ic nom, const QColor& rang = QColor(), const QColor& faolRang = QColor());
    static QString svg(Ic nom, const QColor& rang);
    // Logotip (assets/Robin.png) — kerakli o'lchamda, silliq kichraytirilgan.
    static QPixmap logo(int logicalSize, qreal dpr);
};

} // namespace robin
