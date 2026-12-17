#include "CaptureScript.h"

namespace robin::capturescript {

namespace {

const char* const kScript = R"JS((function (R) {
  var out = { ok: true, text: '', code: false, latex: [], latexFrom: [], tables: [], fields: [], media: 0,
              skipped: { fields: 0, hidden: 0, covered: 0, frames: 0 } };
  if (document.querySelector('input[type=password]')) return JSON.stringify({ ok: false, why: 'password' });
  var body = document.body;
  if (!body) return JSON.stringify(out);
  var X1 = R.x, Y1 = R.y, X2 = R.x + R.w, Y2 = R.y + R.h;
  var LIMIT = 200000;
  function inter(r) { return r.width > 0 && r.height > 0 && r.right > X1 && r.left < X2 && r.bottom > Y1 && r.top < Y2; }
  function centerIn(r) {
    var cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    return r.width > 0 && r.height > 0 && cx >= X1 && cx <= X2 && cy >= Y1 && cy <= Y2;
  }
  var FIELD = { INPUT: 1, TEXTAREA: 1, SELECT: 1, OPTION: 1, BUTTON: 0 };
  var SKIP = { SCRIPT: 1, STYLE: 1, NOSCRIPT: 1, TEMPLATE: 1, HEAD: 1, TITLE: 1 };
  var ATOMIC = 'math, .katex, mjx-container';

  // Ko'rinadimi: yashirin, shaffof, xiralashtirilgan, aria-hidden, forma maydoni — yo'q.
  var vis = new Map();
  function visible(el) {
    if (!el || el === document.documentElement || el === body) return true;
    if (vis.has(el)) return vis.get(el);
    var ok = true;
    if (SKIP[el.tagName] || FIELD[el.tagName] || el.isContentEditable || el.hidden ||
        el.getAttribute('aria-hidden') === 'true') {
      ok = false;
    } else {
      var cs = getComputedStyle(el);
      if (cs.display === 'none' || cs.visibility === 'hidden' || cs.visibility === 'collapse' ||
          parseFloat(cs.opacity) < 0.1 || (cs.filter && cs.filter.indexOf('blur') >= 0) ||
          /rgba\([^)]*,\s*0\)$/.test(cs.color)) {
        ok = false;
      } else {
        ok = visible(el.parentElement);
      }
    }
    vis.set(el, ok);
    return ok;
  }
  // Ustidan boshqa narsa yopmaganmi (parda, oyna, reklama qatlami).
  function shown(el, r) {
    var x = Math.min(Math.max((r.left + r.right) / 2, X1 + 1), X2 - 1);
    var y = Math.min(Math.max((r.top + r.bottom) / 2, Y1 + 1), Y2 - 1);
    x = Math.min(Math.max(x, 0), innerWidth - 1);
    y = Math.min(Math.max(y, 0), innerHeight - 1);
    var hit = document.elementFromPoint(x, y);
    return !!hit && (hit === el || el.contains(hit) || hit.contains(el));
  }

  // Maydonlar: matni olinmaydi, rasmda ham yopiladi.
  var fs = document.querySelectorAll('input, textarea, select, [contenteditable]');
  for (var i = 0; i < fs.length && out.fields.length < 200; i++) {
    var f = fs[i];
    if (f.tagName === 'INPUT' && /^(hidden)$/i.test(f.type)) continue;
    if (!f.tagName.match(/^(INPUT|TEXTAREA|SELECT)$/) && !f.isContentEditable) continue;
    var fr = f.getBoundingClientRect();
    if (!inter(fr)) continue;
    out.fields.push([fr.left, fr.top, fr.width, fr.height]);
    out.skipped.fields++;
  }

  var tokens = [];   // {t, l, r, top, bot, pre, blk, cell, node}
  var total = 0;
  function push(tok) {
    if (total > LIMIT) return;
    total += tok.t.length + 1;
    tokens.push(tok);
  }

  // ---- Formula: MathML -> LaTeX
  var SYM = { '\u03b1': '\\alpha', '\u03b2': '\\beta', '\u03b3': '\\gamma', '\u03b4': '\\delta', '\u03b5': '\\varepsilon',
    '\u03b8': '\\theta', '\u03bb': '\\lambda', '\u03bc': '\\mu', '\u03c0': '\\pi', '\u03c1': '\\rho', '\u03c3': '\\sigma',
    '\u03c4': '\\tau', '\u03c6': '\\varphi', '\u03c9': '\\omega', '\u0394': '\\Delta', '\u03a3': '\\Sigma', '\u03a9': '\\Omega',
    '\u221e': '\\infty' };
  var OPS = { '\u00d7': '\\times', '\u00b7': '\\cdot', '\u22c5': '\\cdot', '\u2264': '\\le', '\u2265': '\\ge', '\u2260': '\\ne',
    '\u00b1': '\\pm', '\u2192': '\\to', '\u2211': '\\sum', '\u222b': '\\int', '\u220f': '\\prod', '\u2212': '-', '\u2062': '',
    '\u2061': '', '\u2248': '\\approx', '\u2208': '\\in', '\u2202': '\\partial', '\u2207': '\\nabla' };
  function grp(s) { return s.length === 1 ? s : '{' + s + '}'; }
  function joinTex(parts) {
    var s = '';
    for (var i = 0; i < parts.length; i++) {
      var p = parts[i];
      if (!p) continue;
      if (/\\[a-zA-Z]+$/.test(s) && /^[a-zA-Z0-9]/.test(p)) s += ' ';
      s += p;
    }
    return s;
  }
  function mml(n) {
    if (n.nodeType === 3) return n.nodeValue.trim();
    if (n.nodeType !== 1) return '';
    var kids = Array.prototype.slice.call(n.children);
    function k(i) { return kids[i] ? mml(kids[i]) : ''; }
    var t = (n.localName || '').toLowerCase(), s;
    switch (t) {
      case 'mi': case 'mn':
        s = n.textContent.trim();
        return SYM[s] || s;
      case 'mo':
        s = n.textContent.trim();
        return OPS.hasOwnProperty(s) ? OPS[s] : (SYM[s] || s);
      case 'mtext': return '\\text{' + n.textContent.trim() + '}';
      case 'mspace': return '\\,';
      case 'msup': return grp(k(0)) + '^' + grp(k(1));
      case 'msub': return grp(k(0)) + '_' + grp(k(1));
      case 'msubsup': return grp(k(0)) + '_' + grp(k(1)) + '^' + grp(k(2));
      case 'mfrac': return '\\frac{' + k(0) + '}{' + k(1) + '}';
      case 'msqrt': return '\\sqrt{' + joinTex(kids.map(mml)) + '}';
      case 'mroot': return '\\sqrt[' + k(1) + ']{' + k(0) + '}';
      case 'mover':
        s = kids[1] ? kids[1].textContent.trim() : '';
        if (s === '\u00af' || s === '\u203e' || s === '_') return '\\overline{' + k(0) + '}';
        if (s === '^' || s === '\u02c6') return '\\hat{' + k(0) + '}';
        if (s === '\u2192' || s === '\u20d7') return '\\vec{' + k(0) + '}';
        if (s === '~' || s === '\u02dc') return '\\tilde{' + k(0) + '}';
        return '\\overset{' + k(1) + '}{' + k(0) + '}';
      case 'munder': return grp(k(0)) + '_' + grp(k(1));
      case 'munderover': return grp(k(0)) + '_' + grp(k(1)) + '^' + grp(k(2));
      case 'mtable':
        return '\\begin{matrix} ' + kids.map(function (row) {
          return Array.prototype.map.call(row.children, mml).join(' & ');
        }).join(' \\\\ ') + ' \\end{matrix}';
      case 'mtd': case 'mtr': return joinTex(kids.map(mml));
      case 'semantics': return k(0);
      case 'annotation': case 'annotation-xml': case 'mphantom': return '';
      default: return joinTex(kids.map(mml));
    }
  }
  // H05: formula qayerdan olingani — 'tex' (sahifadagi asl LaTeX), 'mathml' (MathML'dan o'girilgan, taxminiy),
  // 'text' (faqat ko'rinib turgan matn, taxminiy).
  var texFrom = '';
  function texOf(el) {
    var ann = el.querySelector('annotation[encoding="application/x-tex"], annotation[encoding="TeX"], annotation[encoding="text/x-tex"]');
    if (ann && ann.textContent.trim()) { texFrom = 'tex'; return ann.textContent.trim(); }
    var m = (el.localName === 'math') ? el : el.querySelector('math');
    if (m && m.getAttribute('alttext')) { texFrom = 'tex'; return m.getAttribute('alttext').trim(); }
    if (m) { texFrom = 'mathml'; return mml(m); }
    texFrom = 'text';
    return (el.textContent || '').trim();
  }
  var atoms = document.querySelectorAll(ATOMIC);
  for (var a = 0; a < atoms.length; a++) {
    var at = atoms[a];
    if (at.parentElement && at.parentElement.closest(ATOMIC)) continue;
    var ar = at.getBoundingClientRect();
    if (!centerIn(ar)) continue;
    var holder = at.closest('[aria-hidden="true"]');
    if (!visible(at.parentElement) || (holder && holder !== at) || getComputedStyle(at).display === 'none') { out.skipped.hidden++; continue; }
    if (!shown(at, ar)) { out.skipped.covered++; continue; }
    var tex = texOf(at);
    if (!tex) continue;
    out.latex.push(tex);
    out.latexFrom.push(texFrom);
    push({ t: '$' + tex + '$', l: ar.left, r: ar.right, top: ar.top, bot: ar.bottom, pre: false, blk: null, cell: at.closest('td,th'), node: at, order: at });
  }

  // ---- Kod bloklari: qatorlar butunligicha, chekinish bilan.
  var preCache = new Map();
  function preBlock(el) {
    // Eng tashqi "pre" ko'rinishli blok (white-space: pre/pre-wrap/break-spaces).
    if (preCache.has(el)) return preCache.get(el);
    var res = null;
    for (var e = el; e && e !== body; e = e.parentElement) {
      if (e.tagName === 'PRE') { res = e; continue; }
      var ws = getComputedStyle(e).whiteSpace;
      if (ws === 'pre' || ws === 'pre-wrap' || ws === 'break-spaces') {
        var d = getComputedStyle(e).display;
        if (d !== 'inline') res = e;
      }
    }
    preCache.set(el, res);
    return res;
  }
  var doneBlocks = new Set();
  function takePre(blk) {
    doneBlocks.add(blk);
    if (!visible(blk)) { if (inter(blk.getBoundingClientRect())) out.skipped.hidden++; return; }
    var w = document.createTreeWalker(blk, NodeFilter.SHOW_TEXT);
    var parts = [], n, full = '';
    while ((n = w.nextNode())) {
      if (n.parentElement.closest(ATOMIC) || !visible(n.parentElement)) continue;
      parts.push({ n: n, at: full.length });
      full += n.nodeValue;
    }
    if (!parts.length) return;
    function pos(off) {
      for (var i = parts.length - 1; i >= 0; i--) {
        if (parts[i].at <= off) return { n: parts[i].n, o: Math.min(off - parts[i].at, parts[i].n.nodeValue.length) };
      }
      return { n: parts[0].n, o: 0 };
    }
    var lines = full.split('\n'), starts = [], s0 = 0;
    for (var i = 0; i < lines.length; i++) { starts.push(s0); s0 += lines[i].length + 1; }
    var first = -1, last = -1, rects = [], covered = false;
    var rg = document.createRange();
    for (i = 0; i < lines.length; i++) {
      rects.push(null);
      if (!/\S/.test(lines[i])) continue;
      var a = pos(starts[i]), b = pos(starts[i] + lines[i].length);
      try { rg.setStart(a.n, a.o); rg.setEnd(b.n, b.o); } catch (e) { continue; }
      var r = rg.getBoundingClientRect();
      if (!inter(r)) continue;
      // Qatorning o'rtasi hududda bo'lsin (chetga yarim tushgan qator olinmaydi).
      var cy = (r.top + r.bottom) / 2;
      if (cy < Y1 || cy > Y2) continue;
      if (!shown(a.n.parentElement, r)) { covered = true; continue; }
      rects[i] = r;
      if (first < 0) first = i;
      last = i;
    }
    if (covered) out.skipped.covered++;
    if (first < 0) return;
    var lh = 0;
    for (i = first; i <= last; i++) if (rects[i]) { lh = rects[i].height; break; }
    for (i = first; i <= last; i++) {
      var rr = rects[i];
      var top = rr ? rr.top : (tokens.length ? tokens[tokens.length - 1].bot : 0);
      push({ t: lines[i].replace(/\s+$/, ''), l: rr ? rr.left : X1, r: rr ? rr.right : X1, top: top, bot: rr ? rr.bottom : top + lh,
             pre: true, blk: blk, cell: blk.closest('td,th'), node: blk, order: blk });
    }
  }

  // ---- Oddiy matn: so'zma-so'z, markazi hududda bo'lganlari.
  var walker = document.createTreeWalker(body, NodeFilter.SHOW_TEXT);
  var node, range = document.createRange(), counted = new Set();
  while ((node = walker.nextNode())) {
    if (total > LIMIT) break;
    var txt = node.nodeValue;
    if (!txt || !/\S/.test(txt)) continue;
    var pe = node.parentElement;
    if (!pe) continue;
    range.selectNodeContents(node);
    var nr = range.getBoundingClientRect();
    if (!inter(nr)) continue;
    if (pe.closest(ATOMIC)) continue;
    var blk = preBlock(pe);
    if (blk) { if (!doneBlocks.has(blk)) takePre(blk); continue; }
    if (!visible(pe)) { out.skipped.hidden++; continue; }
    var cell = pe.closest('td,th');
    var re = /\S+/g, m, any = false, cov = false;
    while ((m = re.exec(txt))) {
      range.setStart(node, m.index);
      range.setEnd(node, m.index + m[0].length);
      var wr = range.getBoundingClientRect();
      if (!centerIn(wr)) continue;
      if (!shown(pe, wr)) { cov = true; continue; }
      any = true;
      push({ t: m[0], l: wr.left, r: wr.right, top: wr.top, bot: wr.bottom, pre: false, blk: null, cell: cell, node: node, order: node });
    }
    if (cov) out.skipped.covered++;
  }

  // Hujjat tartibida (atomlar va kod bloklari o'z joyida) saralaymiz.
  tokens.forEach(function (t, i) { t.i = i; });
  tokens.sort(function (a, b) {
    if (a.order === b.order) return a.i - b.i;
    var p = a.order.compareDocumentPosition(b.order);
    if (p & Node.DOCUMENT_POSITION_FOLLOWING) return -1;
    if (p & Node.DOCUMENT_POSITION_PRECEDING) return 1;
    return a.i - b.i;
  });

  // ---- Qatorlarni yig'ish.
  var text = '', prev = null, lineTop = 0, lineBot = 0, preChars = 0, allChars = 0;
  for (var q = 0; q < tokens.length; q++) {
    var tk = tokens[q];
    allChars += tk.t.length;
    if (tk.pre) preChars += tk.t.length;
    if (!prev) { text = tk.t; lineTop = tk.top; lineBot = tk.bot; prev = tk; continue; }
    var h = Math.max(1, Math.min(tk.bot - tk.top, prev.bot - prev.top));
    var mid = (tk.top + tk.bot) / 2;
    var sameLine = !tk.pre && !prev.pre && mid >= lineTop - 1 && mid <= lineBot + 1 && tk.l >= prev.r - h * 0.5;
    if (tk.pre && prev.pre && tk.blk === prev.blk) {
      text += '\n' + tk.t;
    } else if (sameLine) {
      var sep;
      if (tk.cell !== prev.cell) sep = '\t';
      else if (tk.node === prev.node) sep = ' ';
      else sep = (tk.l - prev.r > h * 0.12) ? ' ' : '';
      text += sep + tk.t;
      lineTop = Math.min(lineTop, tk.top);
      lineBot = Math.max(lineBot, tk.bot);
    } else {
      var gap = tk.top - lineBot;
      var blank = gap > h * 0.6 || tk.pre !== prev.pre;
      text += (blank ? '\n\n' : '\n') + tk.t;
      lineTop = tk.top;
      lineBot = tk.bot;
    }
    prev = tk;
  }
  out.text = text;
  out.code = allChars > 0 && preChars * 2 > allChars;

  // ---- Jadvallar.
  var tables = document.querySelectorAll('table');
  for (var ti = 0; ti < tables.length && out.tables.length < 10; ti++) {
    var tb = tables[ti];
    if (!inter(tb.getBoundingClientRect()) || !visible(tb)) continue;
    if (tb.parentElement && tb.parentElement.closest('table')) continue;
    var rows = [], maxCols = 0;
    for (var ri = 0; ri < tb.rows.length && rows.length < 5000; ri++) {
      var row = tb.rows[ri];
      if (!visible(row)) continue;
      var rr2 = row.getBoundingClientRect();
      var my = (rr2.top + rr2.bottom) / 2;
      if (rr2.height <= 0 || my < Y1 || my > Y2) continue;
      var cells = [];
      for (var ci = 0; ci < row.cells.length; ci++) {
        var c = row.cells[ci];
        var cr = c.getBoundingClientRect();
        var mx = (cr.left + cr.right) / 2;
        if (cr.width <= 0 || mx < X1 || mx > X2) continue;
        var ct = visible(c) && shown(c, cr) ? String(c.innerText || '').replace(/\s+/g, ' ').trim() : '';
        cells.push(ct);
        for (var sp = 1; sp < (c.colSpan || 1) && sp < 50; sp++) cells.push('');
      }
      if (cells.length) { rows.push(cells); maxCols = Math.max(maxCols, cells.length); }
    }
    if (rows.length >= 2 || maxCols >= 2) out.tables.push(rows);
  }

  // ---- Rasm, kanvas, video — matni rasmdan tanilishi mumkin.
  var media = document.querySelectorAll('img, canvas, video, svg, picture, embed, object');
  for (var mi = 0; mi < media.length; mi++) {
    if (media[mi].closest(ATOMIC)) continue;
    if (inter(media[mi].getBoundingClientRect())) out.media++;
  }
  var frames = document.querySelectorAll('iframe, frame');
  for (var fi = 0; fi < frames.length; fi++) if (inter(frames[fi].getBoundingClientRect())) out.skipped.frames++;
  return JSON.stringify(out);
}))JS";

} // namespace

QString collect(double x, double y, double w, double h)
{
    return QString::fromUtf8(kScript) +
           QStringLiteral("({x:%1,y:%2,w:%3,h:%4})")
               .arg(QString::number(x, 'f', 2), QString::number(y, 'f', 2), QString::number(w, 'f', 2), QString::number(h, 'f', 2));
}

} // namespace robin::capturescript
