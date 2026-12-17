#include "SiteScript.h"

namespace robin::sitescript {

namespace {

// Dvigatel: bir marta aniqlanadi (window.__robinSS — izolyatsiyalangan dunyoda).
const char* kEngine = R"JS(
(function () {
  if (window.__robinSS) return;
  var S = window.__robinSS = { rules: [], obs: null, timer: 0, passes: 0, last: null };
  var WORDS = /(^|[\s_\-])(cookies?|consent|gdpr|cmp|paywall|regwall|piano|tp-modal|tp-backdrop|captcha|recaptcha|hcaptcha|payment|payments|checkout|billing|login|log-in|signin|sign-in|signup|sign-up|password|auth|oauth|permission|permissions)([\s_\-]|$)/i;
  function words(el) {
    var s = (typeof el.className === 'string' ? el.className : '') + ' ' + (el.id || '') + ' ' +
            (el.getAttribute('aria-label') || '') + ' ' + (el.getAttribute('name') || '');
    return WORDS.test(s.replace(/([a-z])([A-Z])/g, '$1-$2'));
  }
  S.unsafe = function (el) {
    if (!el || el.nodeType !== 1) return 'Element topilmadi.';
    var tag = el.tagName.toLowerCase();
    if (tag === 'html' || tag === 'body' || tag === 'head') return 'Butun sahifani o\'zgartirib bo\'lmaydi — kichikroq blokni tanlang.';
    if (el.matches('input[type=password],[autocomplete^="cc-"],[autocomplete="current-password"],[autocomplete="new-password"]') ||
        el.querySelector('input[type=password],[autocomplete^="cc-"],[autocomplete="current-password"],[autocomplete="new-password"]'))
      return 'Parol yoki to\'lov maydoni bor qism o\'zgartirilmaydi.';
    if (el.closest('form') && el.closest('form').querySelector('input[type=password],[autocomplete^="cc-"]'))
      return 'Kirish yoki to\'lov formasi o\'zgartirilmaydi.';
    if (el.closest('dialog,[role=dialog],[role=alertdialog],[aria-modal=true]'))
      return 'Sayt oynalari (kirish, rozilik, ruxsat, ogohlantirish) o\'zgartirilmaydi.';
    for (var p = el; p && p !== document.body && p.nodeType === 1; p = p.parentElement) {
      if (words(p)) return 'Kirish, rozilik (cookie), to\'lov, ruxsat yoki obuna cheklovi bilan bog\'liq qism o\'zgartirilmaydi.';
    }
    var fr = tag === 'iframe' ? el : null;
    if (fr && /captcha|pay|checkout|consent|login|auth/i.test(fr.getAttribute('src') || ''))
      return 'Bu ichki oyna (kirish, to\'lov yoki tekshiruv) o\'zgartirilmaydi.';
    try {
      for (var q = el; q && q !== document.body && q.nodeType === 1; q = q.parentElement) {
        var cs = getComputedStyle(q);
        if (cs.position === 'fixed') {
          var r = q.getBoundingClientRect();
          var vw = innerWidth || 1, vh = innerHeight || 1;
          var area = Math.max(0, Math.min(r.right, vw) - Math.max(r.left, 0)) * Math.max(0, Math.min(r.bottom, vh) - Math.max(r.top, 0));
          if (area > 0.5 * vw * vh)
            return 'Sahifani to\'sib turgan qatlam o\'zgartirilmaydi (u pulli kirish yoki rozilik oynasi bo\'lishi mumkin).';
        }
      }
    } catch (e) {}
    return '';
  };
  S.clear = function () {
    var st = document.getElementById('robin-site-style');
    if (st) st.remove();
    var marked = document.querySelectorAll('[data-robin-ss]');
    for (var i = 0; i < marked.length; i++) marked[i].removeAttribute('data-robin-ss');
    var blocks = document.querySelectorAll('[data-robin-ss-block]');
    for (var k = 0; k < blocks.length; k++) blocks[k].remove();
  };
  var BASE =
    '[data-robin-ss~="h"]{display:none!important}' +
    '[data-robin-ss~="x"]{outline:3px solid #e8a317!important;outline-offset:2px!important;background-color:rgba(232,163,23,.14)!important}' +
    '[data-robin-ss-block]{all:initial!important;display:block!important;box-sizing:border-box!important;margin:12px 0!important;' +
      'font:15px/1.5 "Segoe UI",system-ui,sans-serif!important;color:#1f2328!important;white-space:pre-wrap!important;' +
      'overflow-wrap:anywhere!important;max-width:100%!important}' +
    '[data-robin-ss-block="note"]{background:#fff6d6!important;border-left:4px solid #e8a317!important;padding:10px 14px!important;border-radius:8px!important}' +
    '[data-robin-ss-block="heading"]{background:#e9f0ff!important;color:#14254a!important;font-size:21px!important;font-weight:700!important;padding:8px 14px!important;border-radius:8px!important}' +
    '[data-robin-ss-block="divider"]{height:0!important;border-top:2px dashed #8a94a3!important;margin:18px 0!important}';
  function mark(el, tok) {
    var cur = (el.getAttribute('data-robin-ss') || '').split(' ').filter(Boolean);
    if (cur.indexOf(tok) < 0) cur.push(tok);
    el.setAttribute('data-robin-ss', cur.join(' '));
  }
  var NAMES = { img: 'rasm', picture: 'rasm', a: 'havola', button: 'tugma', nav: 'menyu', aside: 'yon blok',
    header: 'yuqori qism', footer: 'pastki qism', video: 'video', ul: 'ro\'yxat', ol: 'ro\'yxat', li: 'ro\'yxat bandi',
    table: 'jadval', p: 'matn', h1: 'sarlavha', h2: 'sarlavha', h3: 'sarlavha', h4: 'sarlavha', h5: 'sarlavha',
    h6: 'sarlavha', iframe: 'ichki oyna', form: 'forma', span: 'matn', section: 'bo\'lim', article: 'maqola' };
  S.norm = function (s) { return (s || '').replace(/\s+/g, ' ').trim(); };
  var norm = S.norm;
  S.labelOf = function (el) {
    var tag = el.tagName.toLowerCase(), name = NAMES[tag] || 'blok';
    var t = norm(el.getAttribute('aria-label') || el.getAttribute('alt') || (el.textContent || '').slice(0, 300)).slice(0, 48);
    return t ? name + ' «' + t + '»' : name;
  }
  function find(sel) { try { return document.querySelector(sel); } catch (e) { return null; } }
  // G05: qoida yo'li joyga bog'liq. Sayt bloklarning o'rnini almashtirsa, yo'l boshqa blokni ko'rsatadi —
  // shunda tavsifi (label) aynan mos keladigan yagona blok qidiriladi. Topilmasa — yo'ldagi element qoladi
  // (masalan, blok o'rni o'sha, faqat ichidagi matn yangilangan).
  function lastTag(sel) {
    var last = String(sel || '').split('>').pop().trim();
    return /^[a-z][a-z0-9-]*/.test(last) ? last.match(/^[a-z][a-z0-9-]*/)[0] : '';
  }
  S.similar = function (el, want, limit) {
    var tag = el ? el.tagName.toLowerCase() : '', out = [];
    if (!tag || !want) return out;
    var all = document.getElementsByTagName(tag);
    if (all.length > 3000) return out;
    for (var i = 0; i < all.length && out.length < (limit || 50); i++) {
      var c = all[i];
      if (c.closest('[data-robin-ss-ui],[data-robin-ss-block]')) continue;
      if (norm(S.labelOf(c)).slice(0, 80) === want) out.push(c);
    }
    return out;
  };
  function locate(r) {
    var el = find(r.selector);
    var want = norm(r.label || '').slice(0, 80);
    var tag = lastTag(r.selector);
    if (!want || !tag) return el;
    if (el && norm(S.labelOf(el)).slice(0, 80) === want) return el;
    var probe = el || document.createElement(tag);
    var same = S.similar(probe, want, 2);
    if (same.length === 1) return same[0];
    return el;
  }
  S.run = function () {
    S.clear();
    var css = BASE, res = { applied: 0, skipped: 0, missing: 0, reasons: [] };
    for (var i = 0; i < S.rules.length; i++) {
      var r = S.rules[i], el = locate(r);
      if (!el) { res.missing++; continue; }
      var why = S.unsafe(el);
      if (why) { res.skipped++; if (res.reasons.indexOf(why) < 0) res.reasons.push(why); continue; }
      if (r.action === 'hide') mark(el, 'h');
      else if (r.action === 'highlight') mark(el, 'x');
      else if (r.action === 'color') {
        var t = 'c' + i, decl = '';
        if (/^#[0-9a-f]{6}$/i.test(r.color || '')) decl += 'color:' + r.color + '!important;';
        if (/^#[0-9a-f]{6}$/i.test(r.background || '')) decl += 'background-color:' + r.background + '!important;';
        css += '[data-robin-ss~="' + t + '"]{' + decl + '}';
        mark(el, t);
      } else if (r.action === 'note' || r.action === 'heading' || r.action === 'divider') {
        if (!el.parentNode) { res.missing++; continue; }
        var b = document.createElement('div');
        b.setAttribute('data-robin-ss-block', r.action);
        b.setAttribute('data-robin-ss-rule', String(i));
        if (r.action === 'heading') { b.setAttribute('role', 'heading'); b.setAttribute('aria-level', '2'); }
        if (r.action === 'divider') b.setAttribute('role', 'separator');
        else b.textContent = String(r.text || '');
        el.parentNode.insertBefore(b, r.position === 'before' ? el : el.nextSibling);
      } else { res.skipped++; continue; }
      res.applied++;
    }
    var st = document.createElement('style');
    st.id = 'robin-site-style';
    st.textContent = css;
    (document.head || document.documentElement).appendChild(st);
    S.last = res;
    return res;
  };
  function complete() {
    if (!document.getElementById('robin-site-style')) return false;
    for (var i = 0; i < S.rules.length; i++) {
      var r = S.rules[i], el = locate(r);
      if (!el) { if (S.last && S.last.missing === 0) return false; continue; }
      if (r.action === 'note' || r.action === 'heading' || r.action === 'divider') {
        if (!document.querySelector('[data-robin-ss-rule="' + i + '"]')) return false;
      } else if (!el.hasAttribute('data-robin-ss') && !S.unsafe(el)) return false;
    }
    return true;
  }
  S.watch = function () {
    if (S.obs || !document.body) return;
    S.obs = new MutationObserver(function () {
      if (S.timer || !S.rules.length) return;
      S.timer = setTimeout(function () {
        S.timer = 0;
        if (S.passes >= 30 || complete()) return;
        S.passes++;
        S.run();
      }, 500);
    });
    S.obs.observe(document.body, { childList: true, subtree: true });
  };
  S.apply = function (rules) {
    S.rules = Array.isArray(rules) ? rules : [];
    S.passes = 0;
    var res = S.run();
    if (S.rules.length) S.watch();
    else if (S.obs) { S.obs.disconnect(); S.obs = null; }
    return res;
  };
  S.key = function () {
    var h = (location.hostname || '').toLowerCase();
    return h.indexOf('www.') === 0 ? h.slice(4) : h;
  };
})();
)JS";

const char* kBoot = R"JS(
(function () {
  var MAP = __ROBIN_SS_MAP__;
  var S = window.__robinSS, rules = MAP[S.key()];
  if (!rules || !rules.length) return;
  function go() { S.apply(rules); }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', go, { once: true });
  else go();
})();
)JS";

const char* kPicker = R"JS(
(function () {
  var S = window.__robinSS;
  if (S.pick) return;
  var P = S.pick = { queue: [], hover: null, sel: null };
  function box(color, fill) {
    var b = document.createElement('div');
    b.setAttribute('data-robin-ss-ui', '1');
    b.style.cssText = 'position:fixed;pointer-events:none;z-index:2147483647;box-sizing:border-box;display:none;' +
      'border:2px solid ' + color + ';background:' + fill + ';border-radius:4px;transition:all .06s';
    document.documentElement.appendChild(b);
    return b;
  }
  P.hoverBox = box('#2f80ed', 'rgba(47,128,237,.10)');
  P.selBox = box('#e8a317', 'rgba(232,163,23,.12)');
  P.tip = document.createElement('div');
  P.tip.setAttribute('data-robin-ss-ui', '1');
  P.tip.style.cssText = 'position:fixed;pointer-events:none;z-index:2147483647;display:none;max-width:360px;' +
    'background:#1f2328;color:#fff;font:12px/1.4 "Segoe UI",system-ui,sans-serif;padding:4px 8px;border-radius:6px;' +
    'white-space:nowrap;overflow:hidden;text-overflow:ellipsis';
  document.documentElement.appendChild(P.tip);
  var norm = S.norm, labelOf = S.labelOf;
  function okTag(t) { return /^[a-z][a-z0-9-]{0,39}$/.test(t); }
  function pathOf(el) {
    var parts = [], whole = false;
    while (el && el.nodeType === 1) {
      if (el === document.documentElement) { whole = true; break; }
      if (el.id && /^[A-Za-z][A-Za-z0-9_-]{0,63}$/.test(el.id) && document.querySelectorAll('#' + el.id).length === 1) {
        parts.unshift('#' + el.id);
        whole = true;
        break;
      }
      var tag = el.tagName.toLowerCase();
      if (!okTag(tag)) return '';
      var i = 1, s = el;
      while ((s = s.previousElementSibling)) { if (s.tagName === el.tagName) i++; }
      parts.unshift(tag + ':nth-of-type(' + i + ')');
      el = el.parentElement;
    }
    // Shadow DOM ichidagi element hujjat boshidan topilmaydi — bunday yo'l saqlanmaydi.
    return (!whole || !parts.length || parts.length > 40) ? '' : parts.join(' > ');
  }
  function place(b, el) {
    if (!el) { b.style.display = 'none'; return; }
    var r = el.getBoundingClientRect();
    if (!el.isConnected || (r.width === 0 && r.height === 0)) { b.style.display = 'none'; return; }
    b.style.display = 'block';
    b.style.left = r.left + 'px'; b.style.top = r.top + 'px';
    b.style.width = Math.max(r.width, 4) + 'px'; b.style.height = Math.max(r.height, 4) + 'px';
  }
  function ours(el) { return !el || (el.closest && el.closest('[data-robin-ss-ui],[data-robin-ss-block]')); }
  function target(e) {
    var el = e.target;
    if (el && el.nodeType !== 1) el = el.parentElement;
    if (ours(el)) return null;
    // Svg ichidagi bo'laklarni emas, butun rasmni olamiz.
    if (el.closest && el.closest('svg')) el = el.closest('svg').parentElement || el;
    return el;
  }
  P.choose = function (el) {
    if (!el) return;
    P.sel = el;
    place(P.selBox, el);
    var path = pathOf(el);
    var lab = labelOf(el);
    var sim = path ? S.similar(el, norm(lab).slice(0, 80), 50).length : 0;
    P.queue.push({ path: path, label: lab, similar: Math.max(0, sim - 1), reason: path ? S.unsafe(el) : 'Bu elementning manzilini aniqlab bo\'lmadi — atrofidagi blokni tanlang.' });
  };
  P.onMove = function (e) {
    var el = target(e);
    P.hover = el;
    place(P.hoverBox, el);
    if (el) {
      P.tip.textContent = labelOf(el);
      P.tip.style.display = 'block';
      var y = e.clientY + 18 > innerHeight - 30 ? e.clientY - 30 : e.clientY + 18;
      P.tip.style.left = Math.min(e.clientX + 12, innerWidth - 370) + 'px';
      P.tip.style.top = y + 'px';
    } else P.tip.style.display = 'none';
  };
  P.stop = function (e) {
    if (ours(e.target)) return;
    e.preventDefault(); e.stopPropagation(); e.stopImmediatePropagation();
  };
  P.onClick = function (e) {
    if (ours(e.target)) return;
    P.stop(e);
    P.choose(target(e));
  };
  P.onKey = function (e) {
    if (e.key === 'Escape') { P.stop(e); P.queue.push({ cancel: true }); }
  };
  P.onScroll = function () { place(P.selBox, P.sel); place(P.hoverBox, P.hover); };
  addEventListener('mousemove', P.onMove, true);
  addEventListener('click', P.onClick, true);
  addEventListener('mousedown', P.stop, true);
  addEventListener('mouseup', P.stop, true);
  addEventListener('auxclick', P.stop, true);
  addEventListener('dblclick', P.stop, true);
  addEventListener('contextmenu', P.stop, true);
  addEventListener('keydown', P.onKey, true);
  addEventListener('scroll', P.onScroll, true);
  addEventListener('resize', P.onScroll, true);
  document.documentElement.style.setProperty('cursor', 'crosshair', 'important');
})();
)JS";

} // namespace

QString boot(const QString& mapJson)
{
    QString s = QString::fromUtf8(kBoot);
    s.replace(QLatin1String("__ROBIN_SS_MAP__"), mapJson.isEmpty() ? QStringLiteral("{}") : mapJson);
    return QString::fromUtf8(kEngine) + s;
}

QString apply(const QString& rulesJson)
{
    return QString::fromUtf8(kEngine) + QStringLiteral("JSON.stringify(window.__robinSS.apply(%1));").arg(rulesJson);
}

QString clear()
{
    return QString::fromUtf8(kEngine) + QStringLiteral("window.__robinSS.apply([]); 'ok';");
}

QString pickerInstall()
{
    return QString::fromUtf8(kEngine) + QString::fromUtf8(kPicker);
}

QString pickerPoll()
{
    return QStringLiteral(
        "(function(){var P=window.__robinSS&&window.__robinSS.pick; if(!P) return '[{\"missing\":true}]';"
        " var q=P.queue; P.queue=[];"
        " if(P.sel && !P.sel.isConnected){P.sel=null; q.push({lost:true});} P.onScroll();"
        " return JSON.stringify(q);})()");
}

QString pickerParent()
{
    return QStringLiteral(
        "(function(){var P=window.__robinSS&&window.__robinSS.pick; if(!P||!P.sel) return 'no';"
        " var p=P.sel.parentElement; if(!p||p===document.body||p===document.documentElement) return 'top';"
        " P.choose(p); return 'ok';})()");
}

QString pickerCleanup()
{
    return QStringLiteral(
        "(function(){var S=window.__robinSS, P=S&&S.pick; if(!P) return;"
        " removeEventListener('mousemove',P.onMove,true); removeEventListener('click',P.onClick,true);"
        " removeEventListener('mousedown',P.stop,true); removeEventListener('mouseup',P.stop,true);"
        " removeEventListener('auxclick',P.stop,true); removeEventListener('dblclick',P.stop,true);"
        " removeEventListener('contextmenu',P.stop,true); removeEventListener('keydown',P.onKey,true);"
        " removeEventListener('scroll',P.onScroll,true); removeEventListener('resize',P.onScroll,true);"
        " P.hoverBox.remove(); P.selBox.remove(); P.tip.remove();"
        " document.documentElement.style.removeProperty('cursor'); S.pick=null;})()");
}

} // namespace robin::sitescript
