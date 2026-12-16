// «Faqat keraklisi» — sahifaga alohida (izolyatsiya qilingan) dunyoda qo'shiladi.
// Sahifa skriptlari bu kodni ko'rmaydi va unga ta'sir qila olmaydi.
// Faqat bitta <style id="robin-focus-style"> qo'shiladi yoki olib tashlanadi:
// hech bir element o'chirilmaydi, shuning uchun o'chirilganda sahifa asliga qaytadi.
(function () {
    'use strict';
    var ID = 'robin-focus-style';
    var RF = window.__robinFocus;
    if (!RF) {
        RF = window.__robinFocus = { css: null, obs: null };
        RF.root = function (cb) {
            if (document.documentElement) { cb(); return; }
            var o = new MutationObserver(function () {
                if (document.documentElement) { o.disconnect(); cb(); }
            });
            o.observe(document, { childList: true });
        };
        RF.attach = function () {
            var el = document.getElementById(ID);
            if (!el) {
                el = document.createElement('style');
                el.id = ID;
                (document.head || document.documentElement).appendChild(el);
            }
            if (el.textContent !== RF.css) { el.textContent = RF.css; }
        };
        RF.watch = function () {
            if (RF.obs) { return; }
            // Sayt <head> ni qayta qurgan bo'lsa, uslubni qayta qo'yamiz (yengil kuzatuv).
            RF.obs = new MutationObserver(function () {
                if (RF.css && !document.getElementById(ID)) { RF.attach(); }
            });
            RF.obs.observe(document.documentElement, { childList: true });
            if (document.head) { RF.obs.observe(document.head, { childList: true }); }
        };
        RF.apply = function (css) {
            RF.css = css;
            RF.root(function () { RF.attach(); RF.watch(); });
        };
        RF.off = function () {
            RF.css = null;
            if (RF.obs) { RF.obs.disconnect(); RF.obs = null; }
            var el = document.getElementById(ID);
            if (el) { el.remove(); }
        };
        RF.match = function (map) {
            var h = location.hostname;
            for (var d in map) {
                if (h === d || h.endsWith('.' + d)) { return map[d]; }
            }
            return null;
        };
    }
    var MAP = __ROBIN_MAP__;     // { "youtube.com": "css...", ... } — faqat yoqilganlar
    var MODE = '__ROBIN_MODE__'; // "boot" — sahifa ochilganda; "live" — tugma bosilganda
    var css = RF.match(MAP);
    if (css) { RF.apply(css); } else if (MODE === 'live') { RF.off(); }
    return css ? 'on' : 'off';
})();
