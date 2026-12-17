#include "LiveScript.h"

#include <QJsonArray>
#include <QJsonDocument>

namespace robin::livescript {

namespace {

// Umumiy yordamchilar: element yo'li, yonidagi yozuv, jadval qatorlari, xavfli joylar.
const char* kHelpers = R"JS(
  function norm(s) { return (s || '').replace(/\s+/g, ' ').trim(); }
  function pathOf(el) {
    var parts = [];
    while (el && el.nodeType === 1 && el !== document.documentElement) {
      if (el.id && /^[A-Za-z][\w-]*$/.test(el.id) && document.querySelectorAll('#' + el.id).length === 1) {
        parts.unshift('#' + el.id);
        break;
      }
      var tag = el.tagName.toLowerCase(), i = 1, s = el;
      while ((s = s.previousElementSibling)) { if (s.tagName === el.tagName) i++; }
      parts.unshift(tag + ':nth-of-type(' + i + ')');
      el = el.parentElement;
    }
    return parts.join(' > ');
  }
  // Zaxira kalit: jadval katagi uchun — qatorning birinchi katagi va ustun raqami;
  // boshqa elementlar uchun — oldingi qo'shni yoki ota elementdagi yozuv.
  function labelOf(el) {
    var cell = el.closest ? el.closest('td,th') : null;
    if (cell && cell.parentElement) {
      var row = cell.parentElement;
      return 'row:' + norm(row.cells[0] ? row.cells[0].innerText : '').slice(0, 60) + '#' + cell.cellIndex;
    }
    var p = el.previousElementSibling;
    while (p && !norm(p.innerText)) p = p.previousElementSibling;
    if (p) return 'prev:' + norm(p.innerText).slice(0, 60);
    var par = el.parentElement;
    if (par) {
      var t = norm(par.innerText), own = norm(el.innerText);
      var k = own ? t.indexOf(own) : -1;
      if (k > 0) return 'parent:' + t.slice(Math.max(0, k - 60), k).trim();
    }
    return '';
  }
  // Yozuvni solishtirish kaliti: ichidagi raqamlar (vaqt, sana) o'zgarsa ham yozuv o'sha deb olinadi.
  // Jadval yozuvidagi ustun raqami («#1») o'zgarmaydi.
  function labelKey(l) {
    l = l || '';
    var col = '', k = l.lastIndexOf('#');
    if (l.indexOf('row:') === 0 && k > 0) { col = l.slice(k); l = l.slice(0, k); }
    return l.replace(/[0-9]+/g, '#') + col;
  }
  // Birlik: qiymatning o'zidagi raqam bo'lmagan qism ($, %, so'm) va ota elementda undan keyin
  // turgan birinchi so'z. Faqat raqamli qiymatlar uchun; aks holda null.
  function unitOf(el, text) {
    if (!/[0-9]/.test(text || '')) return null;
    var own = norm(text.replace(/[0-9\s.,'\u2019+\-\u2212]/g, '')).toLowerCase();
    var after = '';
    var par = el && el.parentElement;
    if (par) {
      var t = norm(par.innerText), k = text ? t.indexOf(text) : -1;
      if (k >= 0) after = (t.slice(k + text.length).trim().split(' ')[0] || '').replace(/[0-9.,:;()]/g, '').toLowerCase();
    }
    return own + '|' + after;
  }
  function rowsOf(table) {
    var out = [];
    for (var r = 0; r < table.rows.length && out.length < 20; r++) {
      var row = [], cells = table.rows[r].cells;
      for (var c = 0; c < cells.length && c < 8; c++) row.push(norm(cells[c].innerText).slice(0, 80));
      if (row.join('')) out.push(row);
    }
    return out;
  }
  function unsafe(el) {
    if (document.querySelector('input[type=password]')) return 'Bu sahifada parol maydoni bor — uni kuzatib bo\'lmaydi.';
    if (!el || !el.closest) return 'Element topilmadi.';
    if (el.closest('input,textarea,select,option,button,[contenteditable=""],[contenteditable=true],[role=textbox]'))
      return 'Forma maydoni yoki tugmani kuzatib bo\'lmaydi — matn yoki raqam ustiga bosing.';
    if (el.closest('dialog,[role=dialog],[aria-modal=true]')) return 'Sayt oynasidagi elementni kuzatib bo\'lmaydi.';
    return '';
  }
)JS";

} // namespace

QString pickerInstall()
{
    return QStringLiteral(R"JS(
(function () {
  if (window.__robinLiveOn) return true;
  %1
  var st = { el: null, outline: '', offset: '' };
  window.__robinLiveOn = true;
  window.__robinLive = '';
  var bar = document.createElement('div');
  bar.setAttribute('data-robin-live', '1');
  bar.textContent = 'Robin: kuzatmoqchi bo\u2018lgan qiymat (narx, vaqt, matn yoki jadval) ustiga bosing.  Esc \u2014 bekor qilish';
  bar.style.cssText = 'position:fixed;left:50%;top:12px;transform:translateX(-50%);z-index:2147483647;'
    + 'background:#1f2430;color:#fff;font:14px/1.4 system-ui,sans-serif;padding:10px 18px;border-radius:10px;'
    + 'box-shadow:0 6px 24px rgba(0,0,0,.25);pointer-events:none;';
  (document.body || document.documentElement).appendChild(bar);
  function unmark() {
    if (st.el) { st.el.style.outline = st.outline; st.el.style.outlineOffset = st.offset; st.el = null; }
  }
  function over(e) {
    var el = e.target;
    if (!el || el === st.el || el.nodeType !== 1) return;
    unmark();
    st.el = el; st.outline = el.style.outline; st.offset = el.style.outlineOffset;
    el.style.outline = '2px solid #e8590c'; el.style.outlineOffset = '2px';
  }
  function block(e) { e.preventDefault(); e.stopPropagation(); e.stopImmediatePropagation(); }
  function click(e) {
    block(e);
    var el = e.target;
    var why = unsafe(el);
    if (why) { window.__robinLive = JSON.stringify({ error: why }); return; }
    var table = el.tagName === 'TABLE' ? el : (el.closest ? el.closest('table') : null);
    var txt = norm(el.innerText).slice(0, 300);
    var res = { path: pathOf(el), tag: el.tagName.toLowerCase(), label: labelOf(el),
                text: txt, title: document.title };
    var u = unitOf(el, txt);
    if (u !== null && el !== table) res.unit = u;
    if (table) { res.tablePath = pathOf(table); res.rows = rowsOf(table); res.wholeTable = el === table; }
    window.__robinLive = JSON.stringify(res);
  }
  function key(e) {
    if (e.key === 'Escape') { block(e); window.__robinLive = JSON.stringify({ cancel: true }); }
  }
  window.__robinLiveOff = function () {
    unmark();
    document.removeEventListener('mouseover', over, true);
    document.removeEventListener('click', click, true);
    document.removeEventListener('mousedown', block, true);
    document.removeEventListener('mouseup', block, true);
    document.removeEventListener('keydown', key, true);
    if (bar.parentNode) bar.parentNode.removeChild(bar);
    window.__robinLiveOn = false;
  };
  document.addEventListener('mouseover', over, true);
  document.addEventListener('click', click, true);
  document.addEventListener('mousedown', block, true);
  document.addEventListener('mouseup', block, true);
  document.addEventListener('keydown', key, true);
  return true;
})()
)JS").arg(QLatin1String(kHelpers));
}

QString pickerPoll()
{
    return QStringLiteral("(function(){ var r = window.__robinLive || ''; window.__robinLive = ''; return r; })()");
}

QString pickerCleanup()
{
    return QStringLiteral("(function(){ if (window.__robinLiveOff) window.__robinLiveOff(); return true; })()");
}

QString extract(const QString& selectorJson, bool table)
{
    const QString sel = QString::fromUtf8(QJsonDocument(QJsonArray{selectorJson}).toJson(QJsonDocument::Compact));
    return QStringLiteral(R"JS(
(function () {
  %1
  var s = {};
  try { s = JSON.parse(%2[0]); } catch (e) { return JSON.stringify({ ok: false, why: 'selector' }); }
  var wantTable = %3;
  var el = null;
  var path = wantTable ? (s.tablePath || s.path) : s.path;
  try { el = path ? document.querySelector(path) : null; } catch (e) { el = null; }
  // Yo'l bo'yicha topilgan element boshqa yozuv yonida bo'lsa — sayt tuzilishi o'zgargan bo'lishi
  // mumkin: avval o'sha yozuv yonidagi elementni qidiramiz, topilmasa yo'ldagisini olamiz.
  // E04: yozuv bor-u, u hech qayerda topilmasa — yo'ldagi element boshqa qiymat bo'lishi mumkin,
  // shuning uchun begona qiymat olinmaydi («moved»): eski qiymat saqlanadi, qayta tanlash taklif qilinadi.
  var byPath = el;
  // Yagona id bilan topilgan element ishonchli: sayt id'ni odatda o'zgartirmaydi (birlik baribir tekshiriladi).
  var byId = /^#[A-Za-z][\w-]*$/.test(path || '');
  if (el && !wantTable && !byId && s.label && labelKey(labelOf(el)) !== labelKey(s.label)) el = null;
  if (!el && !wantTable && s.label && s.tag) {
    var all = document.getElementsByTagName(s.tag);
    for (var i = 0; i < all.length; i++) { if (labelKey(labelOf(all[i])) === labelKey(s.label)) { el = all[i]; break; } }
    if (!el && byPath) return JSON.stringify({ ok: false, why: 'moved' });
  }
  if (!el) el = byPath;
  if (!el) return JSON.stringify({ ok: false, why: 'notfound' });
  if (unsafe(el)) return JSON.stringify({ ok: false, why: 'unsafe' });
  if (wantTable) {
    var t = el.tagName === 'TABLE' ? el : el.closest('table');
    if (!t) return JSON.stringify({ ok: false, why: 'notfound' });
    var rows = rowsOf(t);
    if (!rows.length) return JSON.stringify({ ok: false, why: 'empty' });
    return JSON.stringify({ ok: true, rows: rows });
  }
  var text = norm(el.innerText).slice(0, 300);
  if (!text) return JSON.stringify({ ok: false, why: 'empty' });
  // Birlik o'zgargan bo'lsa (so'm o'rniga $, yoki raqam o'rniga matn) — boshqa qiymat bo'lishi mumkin.
  if (typeof s.unit === 'string') {
    var u = unitOf(el, text);
    if (u === null || u !== s.unit) return JSON.stringify({ ok: false, why: 'unit' });
  }
  return JSON.stringify({ ok: true, text: text });
})()
)JS").arg(QLatin1String(kHelpers), sel, table ? QStringLiteral("true") : QStringLiteral("false"));
}

} // namespace robin::livescript
