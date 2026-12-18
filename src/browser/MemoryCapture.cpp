#include "MemoryCapture.h"

#include "BrowserTab.h"
#include "MemoryText.h"
#include "Settings.h"
#include "WebPage.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPdfDocument>
#include <QTemporaryFile>
#include <QThread>
#include <QTimer>
#include <QWebEngineScript>

#include <memory>

namespace robin {

namespace {

constexpr int kMaxItems = 1500;
constexpr int kMaxChars = 600000;
constexpr int kMaxPdfPages = 500;
constexpr qint64 kMaxPdfBytes = 60LL * 1024 * 1024;

// Matn olinadigan elementlar. Ichida shu turdagi boshqa element bo'lsa — o'zi emas, ichkisi olinadi.
const char* kSelector = "h1,h2,h3,h4,h5,h6,p,li,blockquote,pre,td,th,dd,dt,figcaption,summary";

QString extractScript()
{
    return QStringLiteral(R"JS(
(function () {
  var SEL = '%1';
  var res = { pw: false, items: [], tracks: 0 };
  if (document.querySelector('input[type=password]')) { res.pw = true; return JSON.stringify(res); }
  var skip = 'form,nav,footer,[contenteditable=""],[contenteditable=true],[aria-hidden=true],script,style,noscript,template,dialog,[role=dialog],[role=navigation]';
  var nodes = document.querySelectorAll(SEL);
  var total = 0;
  for (var i = 0; i < nodes.length && res.items.length < %2 && total < %3; i++) {
    var n = nodes[i];
    if (n.closest(skip)) continue;
    if (n.querySelector(SEL)) continue;
    var r = n.getClientRects();
    if (!r || r.length === 0) continue;   // ko'rinmaydigan
    var t = (n.innerText || '').replace(/\s+/g, ' ').trim();
    var head = /^H[1-6]$/.test(n.tagName);
    if (t.length < (head ? 3 : 25)) continue;
    res.items.push({ t: t.slice(0, 6000), h: head ? 1 : 0 });
    total += t.length;
  }
  // Subtitr treklari: o'chiq treklar yashirin rejimda yuklanadi (ko'rinmaydi), keyin asl holiga qaytariladi.
  var media = document.querySelectorAll('video,audio');
  window.__robinTrekRejim = [];
  for (var m = 0; m < media.length; m++) {
    var tt = media[m].textTracks;
    for (var k = 0; tt && k < tt.length; k++) {
      var tr = tt[k];
      if (tr.kind !== 'subtitles' && tr.kind !== 'captions') continue;
      res.tracks++;
      if (tr.mode === 'disabled') { window.__robinTrekRejim.push(tr); tr.mode = 'hidden'; }
    }
  }
  return JSON.stringify(res);
})()
)JS").arg(QLatin1String(kSelector)).arg(kMaxItems).arg(kMaxChars);
}

QString cuesScript()
{
    return QStringLiteral(R"JS(
(function () {
  var out = [];
  var media = document.querySelectorAll('video,audio');
  for (var m = 0; m < media.length; m++) {
    var tt = media[m].textTracks;
    for (var k = 0; tt && k < tt.length; k++) {
      var tr = tt[k];
      if (tr.kind !== 'subtitles' && tr.kind !== 'captions') continue;
      if (!tr.cues) continue;
      for (var c = 0; c < tr.cues.length && out.length < 20000; c++) {
        var cue = tr.cues[c];
        var text = (cue.text || '').replace(/<[^>]*>/g, '').replace(/\s+/g, ' ').trim();
        if (text) out.push({ s: Math.floor(cue.startTime), t: text });
      }
      break;   // bitta trek yetarli (birinchisi)
    }
  }
  var keep = window.__robinTrekRejim || [];
  for (var i = 0; i < keep.length; i++) { try { keep[i].mode = 'disabled'; } catch (e) {} }
  window.__robinTrekRejim = [];
  return JSON.stringify(out);
})()
)JS");
}

QString placeScript()
{
    return QStringLiteral(R"JS(
(function () {
  var SEL = '%1';
  var y = Math.round(window.innerHeight * 0.3);
  var el = document.elementFromPoint(Math.round(window.innerWidth / 2), y);
  var n = el && el.closest ? el.closest(SEL) : null;
  if (!n) {
    var all = document.querySelectorAll(SEL);
    for (var i = 0; i < all.length; i++) {
      var r = all[i].getBoundingClientRect();
      if (r.bottom > y && r.height > 0) { n = all[i]; break; }
    }
  }
  var a = n ? (n.innerText || '').replace(/\s+/g, ' ').trim().slice(0, 200) : '';
  var h = Math.max(1, document.documentElement.scrollHeight - window.innerHeight);
  var v = document.querySelector('video');
  return JSON.stringify({ a: a, f: Math.min(1, Math.max(0, window.scrollY / h)),
                          t: v && v.currentTime > 5 ? Math.floor(v.currentTime) : -1 });
})()
)JS").arg(QLatin1String(kSelector));
}

QString restoreScript(const QString& anchor, double fraction, qint64 seconds)
{
    const QString a = QString::fromUtf8(QJsonDocument(QJsonArray{anchor.simplified().left(160)}).toJson(QJsonDocument::Compact));
    return QStringLiteral(R"JS(
(function () {
  var SEL = '%1';
  var want = %2[0];
  var frac = %3, sec = %4;
  if (sec >= 0) {
    var v = document.querySelector('video,audio');
    if (v) { v.currentTime = sec; return JSON.stringify({ found: true, video: true }); }
  }
  function norm(s) { return (s || '').replace(/\s+/g, ' ').trim(); }
  function find(prefix) {
    if (!prefix) return null;
    var all = document.querySelectorAll(SEL);
    for (var i = 0; i < all.length; i++) {
      if (all[i].querySelector(SEL)) continue;
      if (norm(all[i].innerText).indexOf(prefix) >= 0) return all[i];
    }
    return null;
  }
  var n = find(want) || find(want.slice(0, 60));
  if (n) {
    n.scrollIntoView({ block: 'center' });
    var old = n.style.outline, oldOff = n.style.outlineOffset;
    n.style.outline = '3px solid rgba(240,138,36,0.85)';
    n.style.outlineOffset = '4px';
    setTimeout(function () { n.style.outline = old; n.style.outlineOffset = oldOff; }, 1600);
    return JSON.stringify({ found: true });
  }
  if (frac > 0) {
    var h = Math.max(1, document.documentElement.scrollHeight - window.innerHeight);
    window.scrollTo(0, Math.round(frac * h));
  }
  return JSON.stringify({ found: false });
})()
)JS").arg(QLatin1String(kSelector), a).arg(fraction, 0, 'f', 4).arg(seconds);
}

QList<MemoryChunk> cueChunks(const QJsonArray& cues)
{
    // Subtitrlar ~30 soniyalik bo'laklarga yig'iladi: qidiruv natijasi daqiqani ko'rsatadi.
    QList<MemoryChunk> out;
    MemoryChunk cur;
    for (const auto& v : cues) {
        const QJsonObject o = v.toObject();
        const qint64 s = qint64(o.value(QStringLiteral("s")).toDouble());
        const QString t = o.value(QStringLiteral("t")).toString();
        if (cur.loc < 0) {
            cur.loc = s;
        }
        if (s - cur.loc >= 30 || cur.body.size() > 700) {
            out << cur;
            cur = MemoryChunk{};
            cur.loc = s;
        }
        if (!cur.body.isEmpty()) {
            cur.body += QLatin1Char(' ');
        }
        cur.body += t;
    }
    if (!cur.body.isEmpty()) {
        out << cur;
    }
    return out;
}

} // namespace

MemoryCapture::MemoryCapture(QObject* parent) : QObject(parent) {}

bool MemoryCapture::allowed(const QUrl& url, bool privateWindow, bool force)
{
    if (privateWindow || !Settings::instance().memoryEnabled() || !url.isValid()) {
        return false;
    }
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen() && !ms.open()) {
        return false;
    }
    if (memtext::isSensitiveUrl(url)) {
        return false;
    }
    return force || ms.isSiteAllowed(memtext::siteKey(url));
}

bool MemoryCapture::isPdfUrl(const QUrl& url)
{
    return url.path().endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive);
}

bool MemoryCapture::stillValid(quint64 generation, bool force, const QString& cleanUrl)
{
    // Kechikkan ish yozishdan oldin: xotira hali yoqiqmi, oradan tozalanmadi/o'chirilmadimi, sayt ruxsati turibdimi.
    MemoryStore& ms = MemoryStore::instance();
    if (!Settings::instance().memoryEnabled() || !ms.isOpen() || ms.generation() != generation) {
        return false;
    }
    return force || ms.isSiteAllowed(memtext::siteKey(QUrl(cleanUrl)));
}

QNetworkAccessManager* MemoryCapture::net()
{
    if (!net_) {
        net_ = new QNetworkAccessManager(this);
    }
    return net_;
}

void MemoryCapture::capture(BrowserTab* tab, bool force, Done done)
{
    auto fail = [done](const QString& e) {
        if (done) {
            done(0, e);
        }
    };
    if (!tab || !tab->page() || tab->isNewTab()) {
        fail(tr("Bu varaqda eslab qolinadigan sahifa yo'q."));
        return;
    }
    QUrl url = tab->page()->url();
    if (url.isEmpty() && isPdfUrl(tab->url())) {
        url = tab->url();   // PDF ko'ruvchisi sahifa manzilini bermagan bo'lishi mumkin
    }
    if (!allowed(url, tab->isPrivate(), force)) {
        if (tab->isPrivate()) {
            fail(tr("Maxfiy oynadagi sahifalar eslab qolinmaydi."));
        } else if (!Settings::instance().memoryEnabled()) {
            fail(tr("Brauzer xotirasi o'chiq. Sozlamalarda yoqing."));
        } else if (memtext::isSensitiveUrl(url)) {
            fail(tr("Kirish, to'lov va hisob sahifalari eslab qolinmaydi."));
        } else {
            fail(tr("Bu sayt xotira uchun ruxsat etilmagan."));
        }
        return;
    }
    const QString clean = memtext::cleanUrl(url).toString();
    const QString title = tab->page()->title();
    QPointer<BrowserTab> self(tab);
    const quint64 gen = MemoryStore::instance().generation();
    if (isPdfUrl(url)) {
        capturePdf(self, url, title, gen, force, done);
        return;
    }
    // Varaq hali aynan shu sahifadami (boshqa sahifaga o'tib ketilmaganmi).
    auto samePage = [self, clean] {
        return self && self->page() && memtext::cleanUrl(self->page()->url()).toString() == clean;
    };
    QPointer<MemoryCapture> me(this);
    tab->page()->runJavaScript(extractScript(), QWebEngineScript::ApplicationWorld, [=](const QVariant& v) {
        if (!me || !self) {
            return;
        }
        if (!samePage()) {
            fail(tr("Sahifa almashdi — saqlash bekor qilindi."));
            return;
        }
        const QJsonObject r = QJsonDocument::fromJson(v.toString().toUtf8()).object();
        if (r.isEmpty()) {
            fail(tr("Sahifa matnini o'qib bo'lmadi."));
            return;
        }
        if (r.value(QStringLiteral("pw")).toBool()) {
            fail(tr("Sahifada parol maydoni bor — u eslab qolinmaydi."));
            return;
        }
        QList<MemoryChunk> chunks;
        for (const auto& it : r.value(QStringLiteral("items")).toArray()) {
            for (const QString& part : memtext::chunk(it.toObject().value(QStringLiteral("t")).toString())) {
                chunks.append({part, -1});
            }
        }
        const int tracks = r.value(QStringLiteral("tracks")).toInt();
        auto finish = [=](QList<MemoryChunk> all, MemoryKind kind) {
            if (all.isEmpty()) {
                fail(tr("Sahifada eslab qolinadigan matn topilmadi."));
                return;
            }
            if (!stillValid(gen, force, clean)) {
                fail(tr("Xotira shu orada o'chirildi yoki tozalandi — sahifa saqlanmadi."));
                return;
            }
            const qint64 id = MemoryStore::instance().indexPage(clean, title, kind, all);
            if (done) {
                done(id > 0 ? int(all.size()) : 0, id > 0 ? QString() : MemoryStore::instance().lastError());
            }
        };
        if (tracks == 0) {
            finish(chunks, MemoryKind::Sahifa);
            return;
        }
        // Subtitrlar yuklanishi uchun bir oz kutamiz.
        QTimer::singleShot(1500, me, [=] {
            // Kutish orasida boshqa sahifaga o'tilgan bo'lsa — subtitr yangi sahifadan olinmaydi.
            if (!me || !samePage()) {
                finish(chunks, MemoryKind::Sahifa);
                return;
            }
            self->page()->runJavaScript(cuesScript(), QWebEngineScript::ApplicationWorld, [=](const QVariant& cv) {
                if (!me || !samePage()) {
                    finish(chunks, MemoryKind::Sahifa);
                    return;
                }
                QList<MemoryChunk> all = chunks;
                const QList<MemoryChunk> cc = cueChunks(QJsonDocument::fromJson(cv.toString().toUtf8()).array());
                all += cc;
                finish(all, cc.isEmpty() ? MemoryKind::Sahifa : MemoryKind::Video);
            });
        });
    });
}

MemoryCapture::~MemoryCapture()
{
    cancelPdf();
}

void MemoryCapture::cancelPdf(const QString& cleanUrl)
{
    for (auto it = pdfJobs_.cbegin(); it != pdfJobs_.cend(); ++it) {
        if (cleanUrl.isEmpty() || it.key() == cleanUrl) {
            it.value()->cancel = true;
        }
    }
}

void MemoryCapture::capturePdf(QPointer<BrowserTab> tab, const QUrl& url, const QString& title, quint64 gen,
                               bool force, Done done)
{
    Q_UNUSED(tab)
    const QString clean = memtext::cleanUrl(url).toString();
    const QString name = title.isEmpty() ? url.fileName() : title;
    if (pdfJobs_.contains(clean)) {
        // Shu PDF allaqachon o'qilmoqda — ikkinchi nusxa ishga tushirilmaydi.
        if (done) {
            done(0, tr("Bu PDF hozir o'qilmoqda."));
        }
        return;
    }
    auto job = std::make_shared<PdfJob>();
    pdfJobs_.insert(clean, job);
    if (url.isLocalFile()) {
        indexPdfFile(url.toLocalFile(), clean, name, gen, force, done, nullptr);
        return;
    }
    // Tarmoqdagi PDF alohida (cookie'siz) yuklab olinadi: faqat ochiq PDF'lar eslab qolinadi.
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setMaximumRedirectsAllowed(5);
    QNetworkReply* reply = net()->get(req);
    auto* tmp = new QTemporaryFile(reply);
    tmp->open();
    auto tooBig = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::readyRead, reply, [reply, tmp, job, tooBig] {
        if (job->cancel) {
            reply->abort();
            return;
        }
        if (tmp->size() + reply->bytesAvailable() > kMaxPdfBytes) {
            *tooBig = true;
            reply->abort();
            return;
        }
        tmp->write(reply->readAll());
    });
    // Yuklab olish paytida ham «Bekor qilish» darhol ishlasin.
    auto* poll = new QTimer(reply);
    connect(poll, &QTimer::timeout, reply, [this, reply, job, clean] {
        if (job->cancel) {
            reply->abort();
        } else {
            emit pdfProgress(clean, 0, 0);
        }
    });
    poll->start(250);
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        if (job->cancel || *tooBig || reply->error() != QNetworkReply::NoError) {
            pdfJobs_.remove(clean);
            if (done) {
                done(0, job->cancel ? tr("PDF o'qish bekor qilindi.")
                         : *tooBig  ? tr("PDF juda katta (%1 MB dan ortiq) — eslab qolinmadi.").arg(kMaxPdfBytes / (1024 * 1024))
                                    : tr("PDF faylini olib bo'lmadi (%1).").arg(reply->errorString()));
            }
            return;
        }
        tmp->write(reply->readAll());
        tmp->flush();
        tmp->setParent(nullptr);   // ishchi oqim tugaguncha fayl o'chmasin
        indexPdfFile(tmp->fileName(), clean, name, gen, force, done, tmp);
    });
}

void MemoryCapture::indexPdfFile(const QString& path, const QString& url, const QString& title, quint64 gen,
                                 bool force, Done done, QTemporaryFile* tmp)
{
    // Betlardan matn olish alohida oqimda: katta PDF interfeysni qotirmaydi.
    struct Result {
        bool opened = false;
        bool cancelled = false;
        QList<MemoryChunk> chunks;
        QString title;
        int total = 0;
    };
    auto result = std::make_shared<Result>();
    std::shared_ptr<PdfJob> job = pdfJobs_.value(url);
    if (!job) {
        job = std::make_shared<PdfJob>();
        pdfJobs_.insert(url, job);
    }
    QThread* worker = QThread::create([path, result, job] {
        QPdfDocument doc;
        if (doc.load(path) != QPdfDocument::Error::None) {
            return;
        }
        result->opened = true;
        result->total = doc.pageCount();
        const int pages = std::min(doc.pageCount(), kMaxPdfPages);
        job->total = pages;
        for (int i = 0; i < pages; ++i) {
            if (job->cancel) {
                result->cancelled = true;
                return;
            }
            const QString text = doc.getAllText(i).text();
            for (const QString& part : memtext::chunk(text)) {
                if (part.size() >= 3) {
                    result->chunks.append({part, i + 1});
                }
            }
            job->page = i + 1;
        }
        result->title = doc.metaData(QPdfDocument::MetaDataField::Title).toString();
    });
    // Jarayon foizi: ishchi oqim faqat sonlarni yozadi, xabar asosiy oqimdan chiqadi.
    auto* poll = new QTimer(worker);
    QPointer<MemoryCapture> me(this);
    connect(poll, &QTimer::timeout, this, [me, job, url] {
        if (me && job->total > 0) {
            emit me->pdfProgress(url, job->page, job->total);
        }
    });
    poll->start(250);
    connect(worker, &QThread::finished, this, [me, worker, result, url, title, gen, force, done, tmp, job] {
        worker->deleteLater();
        delete tmp;
        if (!me) {
            return;
        }
        if (me->pdfJobs_.value(url) == job) {
            me->pdfJobs_.remove(url);
        }
        auto reply = [done](int n, const QString& e) {
            if (done) {
                done(n, e);
            }
        };
        if (result->cancelled || job->cancel) {
            reply(0, tr("PDF o'qish bekor qilindi."));
            return;
        }
        if (job->total > 0) {
            emit me->pdfProgress(url, job->page, job->total);   // oxirgi holat (100%) har doim chiqadi
        }
        if (!result->opened) {
            reply(0, tr("PDF faylini ochib bo'lmadi."));
            return;
        }
        const QString t = result->title.trimmed().isEmpty() ? title : result->title;
        if (result->chunks.isEmpty()) {
            reply(0, tr("PDF ichida matn topilmadi (skanerlangan rasm bo'lishi mumkin)."));
            return;
        }
        if (!stillValid(gen, force, url)) {
            reply(0, tr("Xotira shu orada o'chirildi yoki tozalandi — PDF saqlanmadi."));
            return;
        }
        const qint64 id = MemoryStore::instance().indexPage(url, t, MemoryKind::Pdf, result->chunks);
        if (id <= 0) {
            reply(0, MemoryStore::instance().lastError());
        } else if (result->total > kMaxPdfPages) {
            // Muvaffaqiyat, lekin hammasi emas — qaysi betgacha olinganini aytamiz.
            reply(int(result->chunks.size()),
                  tr("Faqat birinchi %1 bet saqlandi (jami %2 bet).").arg(kMaxPdfPages).arg(result->total));
        } else {
            reply(int(result->chunks.size()), QString());
        }
    });
    worker->start();
}

void MemoryCapture::indexPdfForTest(const QString& path, Done done)
{
    const QUrl url = QUrl::fromLocalFile(path);
    indexPdfFile(path, memtext::cleanUrl(url).toString(), url.fileName(), MemoryStore::instance().generation(), true,
                 done, nullptr);
}

void MemoryCapture::savePlace(BrowserTab* tab, std::function<void()> done)
{
    if (!tab || !tab->page() || tab->isDormant() || tab->isPrivate() || !Settings::instance().memoryEnabled()) {
        if (done) {
            done();
        }
        return;
    }
    const QUrl url = tab->page()->url();
    const QString clean = memtext::cleanUrl(url).toString();
    MemoryStore& ms = MemoryStore::instance();
    if (!ms.isOpen() || !ms.hasPage(clean) || isPdfUrl(url)) {
        if (done) {
            done();
        }
        return;
    }
    tab->page()->runJavaScript(placeScript(), QWebEngineScript::ApplicationWorld, [clean, done](const QVariant& v) {
        const QJsonObject o = QJsonDocument::fromJson(v.toString().toUtf8()).object();
        if (!o.isEmpty()) {
            MemoryPlace p;
            p.anchor = o.value(QStringLiteral("a")).toString();
            p.fraction = o.value(QStringLiteral("f")).toDouble();
            p.loc = qint64(o.value(QStringLiteral("t")).toDouble(-1));
            MemoryStore::instance().savePlace(clean, p);
        }
        if (done) {
            done();
        }
    });
}

void MemoryCapture::restore(BrowserTab* tab, const MemoryTarget& target, std::function<void(bool)> done)
{
    if (!tab || !tab->page()) {
        if (done) {
            done(false);
        }
        return;
    }
    if (target.kind == MemoryKind::Pdf) {
        // PDF ko'ruvchisi #page=N ni o'zi tushunadi — manzil shu bilan ochiladi.
        QUrl u(target.url);
        if (target.loc > 0) {
            u.setFragment(QStringLiteral("page=%1").arg(target.loc));
        }
        tab->load(u);
        if (done) {
            done(true);
        }
        return;
    }
    const qint64 sec = target.kind == MemoryKind::Video ? target.loc : -1;
    tab->page()->runJavaScript(restoreScript(target.anchor, target.fraction, sec), QWebEngineScript::ApplicationWorld,
                               [done](const QVariant& v) {
                                   const QJsonObject o = QJsonDocument::fromJson(v.toString().toUtf8()).object();
                                   if (done) {
                                       done(o.value(QStringLiteral("found")).toBool());
                                   }
                               });
}

} // namespace robin
