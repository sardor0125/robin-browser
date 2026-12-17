#include "DictScript.h"

namespace robin::dictscript {

QString selection()
{
    return QStringLiteral(R"JS((function () {
  function editable(e) {
    for (; e; e = e.parentElement) {
      if (e.isContentEditable) return true;
      var t = e.tagName;
      if (t === 'INPUT' || t === 'TEXTAREA' || t === 'SELECT') return true;
    }
    return false;
  }
  if (document.querySelector('input[type=password]')) return JSON.stringify({ ok: false, why: 'password' });
  var ae = document.activeElement;
  if (ae && ae !== document.body && editable(ae)) return JSON.stringify({ ok: false, why: 'field' });
  var s = window.getSelection();
  if (!s || s.rangeCount === 0) return JSON.stringify({ ok: false, why: 'none' });
  var text = String(s.toString()).replace(/\s+/g, ' ').trim();
  if (!text) return JSON.stringify({ ok: false, why: 'none' });
  var n = s.anchorNode;
  var el = n && (n.nodeType === 1 ? n : n.parentElement);
  if (!el || editable(el)) return JSON.stringify({ ok: false, why: 'field' });
  // So'z turgan blok: eng yaqin blok element.
  var block = el;
  for (var k = 0; block && k < 12; k++) {
    var d = getComputedStyle(block).display;
    if (d === 'block' || d === 'list-item' || d === 'table-cell' || d === 'flex' || d === 'grid') break;
    block = block.parentElement;
  }
  var ctx = '';
  if (block) {
    var full = String(block.innerText || block.textContent || '').replace(/\s+/g, ' ').trim().slice(0, 4000);
    var i = full.toLowerCase().indexOf(text.toLowerCase());
    if (i >= 0) {
      var a = i, b = i + text.length;
      while (a > 0 && !/[.!?\u2026\u3002]/.test(full.charAt(a - 1))) a--;
      while (b < full.length && !/[.!?\u2026\u3002]/.test(full.charAt(b))) b++;
      if (b < full.length) b++;
      ctx = full.slice(a, b).trim();
      if (ctx.length > 300) {
        var mid = i - a, from = Math.max(0, mid - 140);
        ctx = (from > 0 ? '\u2026' : '') + ctx.slice(from, from + 280).trim() + '\u2026';
      }
    }
  }
  var lang = '';
  var lp = el.closest('[lang]');
  if (lp) lang = lp.getAttribute('lang') || '';
  if (!lang && document.documentElement) lang = document.documentElement.lang || '';
  return JSON.stringify({ ok: true, text: text.slice(0, 400), context: ctx, lang: String(lang).slice(0, 20) });
})())JS");
}

QString pageText()
{
    // Faqat ko'rinadigan oddiy matn: forma maydonlari, tahrirlanadigan bloklar, skript/uslublar
    // va yashirin elementlar olinmaydi.
    return QStringLiteral(R"JS((function () {
  var b = document.body;
  if (!b) return '';
  var skip = { SCRIPT: 1, STYLE: 1, NOSCRIPT: 1, TEXTAREA: 1, INPUT: 1, SELECT: 1, OPTION: 1, TEMPLATE: 1, svg: 1 };
  var seen = new WeakMap();
  function ok(el) {
    if (!el) return true;
    if (seen.has(el)) return seen.get(el);
    var r;
    if (skip[el.tagName] || el.isContentEditable || el.getAttribute('aria-hidden') === 'true') r = false;
    else if (el !== b && el.getClientRects().length === 0) r = false;
    else r = el === b ? true : ok(el.parentElement);
    seen.set(el, r);
    return r;
  }
  var w = document.createTreeWalker(b, NodeFilter.SHOW_TEXT);
  var out = [], len = 0, n;
  while ((n = w.nextNode()) && len <= LIMIT) {
    var t = n.nodeValue;
    if (!t || !/\S/.test(t) || !ok(n.parentElement)) continue;
    out.push(t);
    len += t.length + 1;
  }
  return out.join(' ').slice(0, LIMIT + 1);
})())JS").replace(QLatin1String("LIMIT"), QString::number(kPageTextLimit));
}

} // namespace robin::dictscript
