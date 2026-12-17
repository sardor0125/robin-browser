#include "DictHighlight.h"

#include "DictScript.h"
#include "MemoryText.h"
#include "Settings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QWebEnginePage>
#include <QWebEngineScript>

namespace robin::dicthl {

namespace {

constexpr int kMaxWords = 300;
constexpr int kMaxNote = 300;

// Sahifa skripti. data = {items:[{k,w,n,l}], levels:[...], noNote:"..."}.
const char* kJs = R"JS((function (data) {
  var K = '__robinLugat';
  var old = window[K];
  if (old) { try { old.destroy(); } catch (e) {} }
  window[K] = null;
  if (!data || !data.items || !data.items.length || !document.body || !document.documentElement) return 0;

  var APOS = '\u2019\u02BC\u02BB\u2018`\u00B4';
  var APO_RE = new RegExp('[' + APOS + ']', 'g');
  var EDGE_RE = new RegExp('^[\'' + APOS + '\\-]$');
  var TOK = new RegExp('[\\p{L}\\p{N}\\p{M}\'' + APOS + '+#\\-]+', 'gu');
  function norm(s) { return s.replace(APO_RE, "'").toLowerCase(); }

  var single = new Map(), phrase = new Map();
  data.items.forEach(function (it) {
    var t = String(it.k).split(' ');
    if (t.length === 1) { single.set(t[0], it); return; }
    var l = phrase.get(t[0]);
    if (!l) { l = []; phrase.set(t[0], l); }
    l.push({ t: t, it: it });
  });

  var SKIP = { SCRIPT: 1, STYLE: 1, NOSCRIPT: 1, TEXTAREA: 1, INPUT: 1, SELECT: 1, OPTION: 1, TEMPLATE: 1, svg: 1 };
  var MAX = 400;
  var marks = [], byNode = new Map();
  var host, layer, tip, tipFor = null;
  var drawRaf = 0, moveRaf = 0, lastX = 0, lastY = 0, rescanTimer = 0, lastScan = 0;

  function scan() {
    marks = []; byNode = new Map();
    var seen = new WeakMap(), b = document.body;
    function ok(el) {
      if (!el) return true;
      if (seen.has(el)) return seen.get(el);
      var r;
      if (SKIP[el.tagName] || el.isContentEditable || el.getAttribute('aria-hidden') === 'true') r = false;
      else if (el !== b && el.getClientRects().length === 0) r = false;
      else r = el === b ? true : ok(el.parentElement);
      seen.set(el, r);
      return r;
    }
    var w = document.createTreeWalker(b, NodeFilter.SHOW_TEXT), n;
    while ((n = w.nextNode()) && marks.length < MAX) {
      var t = n.nodeValue;
      if (!t || t.length < 2 || !ok(n.parentElement)) continue;
      var toks = [], m;
      TOK.lastIndex = 0;
      while ((m = TOK.exec(t))) {
        var s = m.index, e = s + m[0].length;
        while (s < e && EDGE_RE.test(t.charAt(s))) s++;
        while (e > s && EDGE_RE.test(t.charAt(e - 1))) e--;
        if (e > s) toks.push({ k: norm(t.slice(s, e)), s: s, e: e });
      }
      for (var i = 0; i < toks.length && marks.length < MAX; i++) {
        var hit = null, end = i, ph = phrase.get(toks[i].k);
        if (ph) {
          for (var p = 0; p < ph.length; p++) {
            var pt = ph[p].t, len = pt.length;
            if (i + len > toks.length || (hit && len <= end - i + 1)) continue;
            var same = true;
            for (var q = 1; q < len && same; q++) same = toks[i + q].k === pt[q];
            if (same) { hit = ph[p].it; end = i + len - 1; }
          }
        }
        if (!hit && single.has(toks[i].k)) hit = single.get(toks[i].k);
        if (!hit) continue;
        var r = document.createRange();
        r.setStart(n, toks[i].s);
        r.setEnd(n, toks[end].e);
        var mk = { r: r, it: hit, n: n, s: toks[i].s, e: toks[end].e };
        marks.push(mk);
        var list = byNode.get(n);
        if (!list) { list = []; byNode.set(n, list); }
        list.push(mk);
        i = end;
      }
    }
    lastScan = Date.now();
  }

  function draw() {
    drawRaf = 0;
    if (!layer) return;
    var sx = window.scrollX, sy = window.scrollY, frag = document.createDocumentFragment();
    for (var i = 0; i < marks.length; i++) {
      var mk = marks[i];
      if (!mk.n.isConnected) continue;
      var rs = mk.r.getClientRects();
      for (var j = 0; j < rs.length; j++) {
        var b = rs[j];
        if (b.width < 1 || b.height < 1) continue;
        var d = document.createElement('div');
        d.className = 'u l' + mk.it.l;
        d.style.left = (b.left + sx) + 'px';
        d.style.top = (b.top + sy) + 'px';
        d.style.width = b.width + 'px';
        d.style.height = b.height + 'px';
        frag.appendChild(d);
      }
    }
    layer.textContent = '';
    layer.appendChild(frag);
  }
  function schedule() { if (!drawRaf) drawRaf = requestAnimationFrame(draw); }

  function hideTip() { if (tip && tipFor) { tip.style.display = 'none'; tipFor = null; } }
  function showTip(mk, b) {
    tipFor = mk;
    tip.textContent = '';
    var h = document.createElement('div');
    var w = document.createElement('b');
    w.textContent = mk.it.w;
    h.appendChild(w);
    var lv = document.createElement('span');
    lv.className = 'lv lv' + mk.it.l;
    lv.textContent = data.levels[mk.it.l] || '';
    h.appendChild(lv);
    tip.appendChild(h);
    var n = document.createElement('div');
    n.className = mk.it.n ? 'n' : 'n muted';
    n.textContent = mk.it.n || data.noNote;
    tip.appendChild(n);
    tip.style.display = 'block';
    var tw = tip.offsetWidth, th = tip.offsetHeight;
    var x = Math.min(Math.max(8, b.left), window.innerWidth - tw - 8);
    var y = b.bottom + 8;
    if (y + th > window.innerHeight - 8) y = b.top - th - 8;
    tip.style.left = Math.max(8, x) + 'px';
    tip.style.top = Math.max(8, y) + 'px';
  }
  function hover() {
    moveRaf = 0;
    var cr = document.caretRangeFromPoint ? document.caretRangeFromPoint(lastX, lastY) : null;
    if (cr && cr.startContainer.nodeType === 3) {
      var list = byNode.get(cr.startContainer);
      if (list) {
        for (var i = 0; i < list.length; i++) {
          var mk = list[i];
          if (cr.startOffset < mk.s || cr.startOffset > mk.e) continue;
          var rs = mk.r.getClientRects();
          for (var j = 0; j < rs.length; j++) {
            var b = rs[j];
            if (lastX >= b.left && lastX <= b.right && lastY >= b.top - 2 && lastY <= b.bottom + 2) {
              if (tipFor !== mk) showTip(mk, b);
              return;
            }
          }
        }
      }
    }
    hideTip();
  }
  function onMove(ev) {
    lastX = ev.clientX; lastY = ev.clientY;
    if (!moveRaf) moveRaf = requestAnimationFrame(hover);
  }
  function onScroll(ev) {
    hideTip();
    if (ev.target !== document && ev.target !== document.documentElement) schedule();
  }
  function onMutate() {
    if (rescanTimer) return;
    var wait = Math.max(700, 2000 - (Date.now() - lastScan));
    rescanTimer = setTimeout(function () { rescanTimer = 0; scan(); schedule(); }, wait);
  }

  scan();
  if (!marks.length) return 0;

  host = document.createElement('robin-lugat');
  host.setAttribute('aria-hidden', 'true');
  host.style.cssText = 'all:initial;position:absolute;left:0;top:0;width:0;height:0;'
    + 'z-index:2147483646;pointer-events:none;';
  var root = host.attachShadow({ mode: 'closed' });
  var st = document.createElement('style');
  st.textContent =
    '.u{position:absolute;box-sizing:border-box;border-radius:3px 3px 1px 1px;pointer-events:none}'
    + '.l0{background:rgba(79,140,255,.12);border-bottom:2px solid rgba(79,140,255,.85)}'
    + '.l1{background:rgba(232,163,61,.14);border-bottom:2px solid rgba(232,163,61,.9)}'
    + '.tip{position:fixed;display:none;max-width:300px;padding:8px 12px 9px;border-radius:10px;'
    + 'background:#1b2130;color:#e9edf5;border:1px solid rgba(255,255,255,.08);'
    + 'box-shadow:0 8px 28px rgba(0,0,0,.28);font:13px/1.45 "Segoe UI",system-ui,sans-serif;'
    + 'white-space:normal;word-wrap:break-word;pointer-events:none}'
    + '.tip b{font-weight:600;font-size:14px}'
    + '.lv{display:inline-block;margin-left:8px;padding:0 8px;border-radius:9px;font-size:11px;'
    + 'line-height:18px;vertical-align:1px}'
    + '.lv0{background:rgba(79,140,255,.22);color:#a9c6ff}.lv1{background:rgba(232,163,61,.22);color:#f4c784}'
    + '.n{margin-top:4px}.muted{color:#98a2b5}';
  root.appendChild(st);
  layer = document.createElement('div');
  root.appendChild(layer);
  tip = document.createElement('div');
  tip.className = 'tip';
  root.appendChild(tip);
  document.documentElement.appendChild(host);

  var mo = new MutationObserver(onMutate);
  mo.observe(document.body, { childList: true, subtree: true, characterData: true });
  var ro = window.ResizeObserver ? new ResizeObserver(schedule) : null;
  if (ro) ro.observe(document.body);
  document.addEventListener('mousemove', onMove, { passive: true, capture: true });
  document.addEventListener('scroll', onScroll, { passive: true, capture: true });
  document.addEventListener('mouseleave', hideTip, true);
  window.addEventListener('resize', schedule);
  if (document.fonts && document.fonts.ready) document.fonts.ready.then(schedule);
  draw();

  window[K] = {
    count: function () { return marks.length; },
    destroy: function () {
      mo.disconnect();
      if (ro) ro.disconnect();
      if (rescanTimer) clearTimeout(rescanTimer);
      if (drawRaf) cancelAnimationFrame(drawRaf);
      if (moveRaf) cancelAnimationFrame(moveRaf);
      document.removeEventListener('mousemove', onMove, { capture: true });
      document.removeEventListener('scroll', onScroll, { capture: true });
      document.removeEventListener('mouseleave', hideTip, true);
      window.removeEventListener('resize', schedule);
      host.remove();
      layer = null;
    }
  };
  return marks.length;
}))JS";

} // namespace

QString script(const QList<DictMatch>& matches)
{
    QJsonArray items;
    for (const DictMatch& m : matches) {
        if (m.entry.level >= 2 || items.size() >= kMaxWords) {
            continue;
        }
        const QString key = DictionaryStore::wordKey(m.entry.word);
        if (key.isEmpty()) {
            continue;
        }
        QString note = m.entry.note.simplified();
        if (note.size() > kMaxNote) {
            note = note.left(kMaxNote - 1) + QChar(0x2026);
        }
        items.append(QJsonObject{{QStringLiteral("k"), key},
                                 {QStringLiteral("w"), m.entry.word},
                                 {QStringLiteral("n"), note},
                                 {QStringLiteral("l"), m.entry.level}});
    }
    const QJsonObject data{{QStringLiteral("items"), items},
                           {QStringLiteral("levels"),
                            QJsonArray{DictionaryStore::levelName(0), DictionaryStore::levelName(1)}},
                           {QStringLiteral("noNote"), QObject::tr("Izoh yozilmagan")}};
    return QString::fromUtf8(kJs) + QLatin1Char('(')
           + QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)) + QLatin1Char(')');
}

QString countScript()
{
    return QStringLiteral("(window.__robinLugat ? window.__robinLugat.count() : -1)");
}

bool eligible(const QUrl& url)
{
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https") && scheme != QLatin1String("file")) {
        return false;
    }
    return !memtext::isSensitiveUrl(url);
}

void refresh(QWebEnginePage* page, const QUrl& url)
{
    if (!page) {
        return;
    }
    DictionaryStore& ds = DictionaryStore::instance();
    if (!Settings::instance().dictHighlight() || !eligible(url) || ds.count(0) + ds.count(1) == 0) {
        page->runJavaScript(script({}), QWebEngineScript::ApplicationWorld);
        return;
    }
    QPointer<QWebEnginePage> guard(page);
    page->runJavaScript(dictscript::pageText(), QWebEngineScript::ApplicationWorld, [guard, url](const QVariant& v) {
        if (!guard || guard->url() != url) {
            return;
        }
        const QList<DictMatch> m = DictionaryStore::instance().matchText(v.toString(), 600);
        guard->runJavaScript(script(m), QWebEngineScript::ApplicationWorld);
    });
}

} // namespace robin::dicthl
