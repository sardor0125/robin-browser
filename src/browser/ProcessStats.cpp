#include "ProcessStats.h"

#include <QElapsedTimer>

#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#else
#include <QDir>
#include <QFile>
#include <QStringList>
#include <unistd.h>
#endif

namespace robin {

namespace {
QElapsedTimer& startTimer()
{
    static QElapsedTimer t;
    return t;
}
qint64 g_startupMs = -1;
qint64 g_firstPageMs = -1;
} // namespace

void ProcessStats::markStart()
{
    startTimer().start();
}

void ProcessStats::markFirstWindowShown()
{
    if (g_startupMs < 0 && startTimer().isValid()) {
        g_startupMs = startTimer().elapsed();
    }
}

qint64 ProcessStats::startupMs()
{
    return g_startupMs;
}

void ProcessStats::markFirstPageReady()
{
    if (g_firstPageMs < 0 && startTimer().isValid()) {
        g_firstPageMs = startTimer().elapsed();
    }
}

qint64 ProcessStats::firstPageMs()
{
    return g_firstPageMs;
}

QString ProcessStats::memoryKind()
{
#ifdef Q_OS_WIN
    return QStringLiteral("Windows shaxsiy xotirasi (Private Bytes)");
#else
    return QStringLiteral("rezident xotira (RSS)");
#endif
}

#ifdef Q_OS_WIN

MemoryUsage ProcessStats::memory()
{
    MemoryUsage m;
    const DWORD self = GetCurrentProcessId();
    std::vector<std::pair<DWORD, DWORD>> all;   // (pid, ota pid)
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return m;
    }
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            all.emplace_back(pe.th32ProcessID, pe.th32ParentProcessID);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    // Robin va uning barcha avlodlari (sahifa, GPU va boshqa yordamchi jarayonlar).
    std::vector<DWORD> mine{self};
    for (size_t i = 0; i < mine.size(); ++i) {
        for (const auto& [pid, parent] : all) {
            if (parent == mine[i] && pid != self && pid != 0) {
                bool seen = false;
                for (DWORD x : mine) {
                    seen = seen || x == pid;
                }
                if (!seen) {
                    mine.push_back(pid);
                }
            }
        }
    }
    for (DWORD pid : mine) {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h) {
            continue;
        }
        PROCESS_MEMORY_COUNTERS_EX pmc{};
        if (GetProcessMemoryInfo(h, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
            m.bytes += qint64(pmc.PrivateUsage);
            ++m.processes;
        }
        CloseHandle(h);
    }
    m.ok = m.processes > 0;
    return m;
}

#else

namespace {
qint64 rssOf(const QString& pid)
{
    QFile f(QStringLiteral("/proc/%1/status").arg(pid));
    if (!f.open(QIODevice::ReadOnly)) {
        return -1;
    }
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray& line : lines) {
        if (line.startsWith("VmRSS:")) {
            const QList<QByteArray> parts = line.simplified().split(' ');
            if (parts.size() >= 2) {
                return parts[1].toLongLong() * 1024;
            }
        }
    }
    return -1;
}

QString parentOf(const QString& pid)
{
    QFile f(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray s = f.readAll();
    const int close = s.lastIndexOf(')');
    if (close < 0) {
        return {};
    }
    const QList<QByteArray> parts = s.mid(close + 2).split(' ');
    return parts.size() > 1 ? QString::fromLatin1(parts[1]) : QString();
}
} // namespace

MemoryUsage ProcessStats::memory()
{
    MemoryUsage m;
    const QString self = QString::number(::getpid());
    QList<QPair<QString, QString>> all;
    const QStringList pids = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& p : pids) {
        bool num = false;
        p.toInt(&num);
        if (num) {
            all.append({p, parentOf(p)});
        }
    }
    QStringList mine{self};
    for (int i = 0; i < mine.size(); ++i) {
        for (const auto& [pid, parent] : std::as_const(all)) {
            if (parent == mine[i] && !mine.contains(pid)) {
                mine.append(pid);
            }
        }
    }
    for (const QString& pid : std::as_const(mine)) {
        const qint64 r = rssOf(pid);
        if (r >= 0) {
            m.bytes += r;
            ++m.processes;
        }
    }
    m.ok = m.processes > 0;
    return m;
}

#endif

int ProcessStats::systemMemoryLoad()
{
#ifdef Q_OS_WIN
    MEMORYSTATUSEX st;
    st.dwLength = sizeof(st);
    if (GlobalMemoryStatusEx(&st)) {
        return int(st.dwMemoryLoad);
    }
    return -1;
#else
    QFile f(QStringLiteral("/proc/meminfo"));
    if (!f.open(QIODevice::ReadOnly)) {
        return -1;
    }
    qint64 total = 0;
    qint64 avail = -1;
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray& line : lines) {
        const QList<QByteArray> parts = line.simplified().split(' ');
        if (parts.size() < 2) {
            continue;
        }
        if (parts[0] == "MemTotal:") {
            total = parts[1].toLongLong();
        } else if (parts[0] == "MemAvailable:") {
            avail = parts[1].toLongLong();
        }
    }
    if (total <= 0 || avail < 0) {
        return -1;
    }
    return int(100 - (avail * 100) / total);
#endif
}

} // namespace robin
