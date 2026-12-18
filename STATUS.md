# Robin Browser — holat

**Versiya:** 0.2.1 · **Yangilangan:** 2026-12-18 (kechki yangilanish: 1f-bo‘lim) · **Yig‘ish:** Debug (uyda) va Release paket (GitHub Actions, ruxsatingiz bilan).

Har bir yig‘ish o‘z belgisini oladi: `Robin 0.2.1 · <commit> · <sana>`. Bu qator Sozlamalar oynasining eng pastida, Windows paketidagi `VERSIYA.txt` faylida (shu yig‘ishdagi sinov natijasi bilan birga) va CI yig‘ish sahifasida bir xil ko‘rinadi. Xato haqida yozganda shu qatorni yuboring.

**Bosqichlar:** A tasdiqlangan. B, Robin Kids, Sozlamalar/Robin Focus/Lug‘at/5 dizayn va texnik tahlil bo‘yicha tuzatishlar topshirildi, sizning tekshiruvingizni kutmoqda. C bosqichi va installer faqat ruxsatingiz bilan.

## 0. Funksiyalar holati

Uch alohida belgi: **Yozildi** — kod bor. **Avtomatik sinov** — sinov dasturi Windows’da (CI) va Linux’da o‘tadi. **Siz tasdiqladingiz** — o‘z kompyuteringizda ko‘rib, ma’qul dedingiz.

| Funksiya | Yozildi | Avtomatik sinov | Siz tasdiqladingiz |
|---|---|---|---|
| A bosqichi: oyna, varaqlar, manzil qatori, tarix, xatcho‘plar, yuklamalar, maxfiy oyna | ✓ | ✓ (`test_browser`, yadro sinovlari) | ✓ 2026-12-17 |
| Windows paketi (Robin.exe + kerakli DLL’lar) | ✓ | ✓ (toza papkada ochilish sinovi) | ✓ 2026-12-17 |
| B/1 Tejamkorlik (fondagi varaqlarni uxlatish) | ✓ | ✓ | kutilmoqda |
| B/2 Brauzer xotirasi | ✓ | ✓ | kutilmoqda |
| B/3 Jonli bosh sahifa | ✓ | ✓ | kutilmoqda |
| B/4 Saytni moslash | ✓ | ✓ | kutilmoqda |
| B/5 Lug‘at (tildan mustaqil o‘qish) | ✓ | ✓ | kutilmoqda |
| B/6 Alt+C hududdan olish (rang, matn, rasm) | ✓ | ✓ (OCR tillari Windows’da sinalmagan) | kutilmoqda |
| Robin Focus (RF) | ✓ | ✓ | kutilmoqda |
| Robin Kids | ✓ | ✓ (`test_kids`) | kutilmoqda |
| Sozlamalar oynasi | ✓ | ✓ | kutilmoqda |
| 5 dizayn: Original, Aurora, Pearl, Eclipse, Samarqand | ✓ | ✓ (`test_browser`, `test_tahlil`) | kutilmoqda |
| Sahifa aylantirish tezligi (video karta rejimi) | ✓ | qisman: CI’da video karta yo‘q | kutilmoqda (sekinlik haqida aytgansiz) |
| Texnik tahlil (72 band) bo‘yicha tuzatishlar | ✓ | ✓ (`test_tahlil` va boshqalar) | kutilmoqda — ro‘yxat: `docs/TAHLIL_TUZATISHLAR.md` |
| Asboblar qatorida «Kids» tugmasi (2026-12-18) | ✓ | ✓ (`test_kids`: `asboblarQatoridagiTugma`) | kutilmoqda |
| Varaq guruhlari rangli chizig‘i (2026-12-18) | ✓ | ✓ (`test_browser`: `guruhRangliChiziq`) | kutilmoqda |
| C bosqichi, installer | — | — | ruxsatingizni kutadi |

---

Belgilar: **O‘tdi** — ishlaydi va dalil bor. **Qisman** — ishlaydi, lekin cheklov bor. **Sinab bo‘lmadi** — kod yozilgan, lekin bu muhitda tekshirib bo‘lmaydi (Windows ro‘yxatiga qo‘shilgan). **Xato** — ishlamaydi.

---

## 1. Qayerda va qanday tekshirildi

| | |
|---|---|
| Muhit | Linux konteyner: Ubuntu 24.04, GCC 13.3, CMake 3.28, Ninja 1.11, **Qt 6.4.2** (Chromium 102), xvfb |
| Windows | Bu muhitda Windows, MSVC va Qt 6.8 yo‘q. MSVC yig‘ishi va Windows’ga xos qismlar **Sinab bo‘lmadi** |
| Internet | Konteyner tashqi saytlarga chiqa olmaydi. Haqiqiy saytlar (YouTube, kun.uz va boshqalar) **Sinab bo‘lmadi**. Sinovlar o‘sha saytlarni taqlid qiladigan lokal sahifalarda o‘tdi |
| Qt versiyasi | Kod Qt 6.8 uchun yozilgan. 6.5+ va 6.8+ API’lari `QT_VERSION_CHECK` bilan ajratilgan, shuning uchun 6.4 da ham yig‘iladi |

Bajarilgan buyruqlar va natijalar:

```
cmake -S . -B /tmp/build-core -DROBIN_BUILD_GUI=OFF -G Ninja   # Qt qidirilmaydi
cmake --build /tmp/build-core && ctest                           # 25/25 o'tdi
cmake -S . -B /tmp/build-gui -DROBIN_BUILD_GUI=ON -G Ninja
cmake --build /tmp/build-gui                                     # ogohlantirishsiz (-Wall -Wextra -Wpedantic)
QTWEBENGINE_DISABLE_SANDBOX=1 ctest                              # 29/29 o'tdi (3 marta ketma-ket)
tools/make_screenshots.sh /tmp/build-gui docs/screenshots        # 20 ta skrinshot
```

`QTWEBENGINE_DISABLE_SANDBOX=1` faqat konteynerda kerak (u yerda hamma narsa root nomidan ishlaydi). Dastur kodida va CMake’da sandbox o‘chirilmaydi.

Yadro AddressSanitizer bilan ham tekshirilgan: bitta xato topilib tuzatildi (commit `0febc04`).

---

## 1f. 2026-12-18 kechki yangilanish

| Nima | Qanday |
|---|---|
| **«Kids» tugmasi asboblar qatorida** | Robin Focus («RF») va «…» orasida, Robin ko‘ksidagi iliq rangda. Bir bosishda Robin Kids ochiladi. Oyna torayganda (asboblar qatori < 880 px) faqat belgi qoladi, juda torda (< 680 px) yashirinadi — Robin Kids «…» menyusida va Ctrl+K’da doim bor. Sozlamalar → «ROBIN KIDS» → «Asboblar qatorida «Kids» tugmasi» bilan o‘chirib qo‘yish mumkin (barcha oynalarda darrov). Menyudagi Robin Kids belgisi yulduzchadan bolalar belgisiga almashtirildi |
| **PDF → xotira: foiz va «Bekor qilish»** (tahlil F05, endi to‘liq) | «Bu sahifani eslab qolish» PDF’da bosilganda: «PDF yuklab olinmoqda…», keyin «PDF o‘qilmoqda: 120 / 480 bet (25%)» va «Bekor qilish» tugmasi. Bekor qilinsa hech narsa saqlanmaydi. 60 MB dan katta PDF uchun aniq xabar. Bitta PDF ikki marta parallel o‘qilmaydi. Oyna yopilsa orqa oqim to‘xtaydi |
| **Varaq guruhlari ko‘rinadi** | Guruhdagi varaqlar chap chetida rangli chiziq; ketma-ket turgan bir guruh varaqlari bitta uzluksiz chiziq. Rang guruh nomidan barqaror tanlanadi (6 rangdan biri). Varaq ustiga kelganda «Guruh: …», o‘ng tugma menyusida guruh nomi yonida shu rangdagi nuqta |
| **Xato tuzatildi: yangi varaq yopilishi** | AddressSanitizer + UBSan bilan butun GUI sinovlari ishga tushirildi. Topildi: yangi varaq sahifasi o‘chirilayotganda (fokus uning ichida bo‘lsa) fokus signali yarim o‘chirilgan obyektga kelardi — Windows’da kamdan-kam qulashga olib kelishi mumkin edi. Tuzatildi (`NewTabPage::~NewTabPage`). Qolgan sanitizer xabarlari faqat Qt WebEngine’ning o‘z ichida (Ubuntu Qt 6.4), Robin kodida emas |
| Tozalik | Kompilyator ogohlantirishi (ishlatilmagan funksiya) olib tashlandi: `-Wall -Wextra -Wpedantic` bilan 0 ta. cppcheck: jiddiy topilma yo‘q |

Sinovlar (Linux, Qt 6.4.2): oddiy yig‘ishda 49/49, ASan+UBSan yig‘ishda 49/49 o‘tdi. Windows’da va sizning kompyuteringizda hali tekshirilmagan.

---

## 1a. Windows paketi (2026-12-17, ruxsatingiz bilan: «Tayyor exe qil»)

| | |
|---|---|
| Qayerda yig‘iladi | GitHub Actions, `windows-2022` (private repo `sardor0125/robin-browser`), fayl: `.github/workflows/windows.yml` |
| Vositalar | MSVC 2022 x64, Qt 6.8.3 (WebEngine), Ninja, CMake |
| Yig‘ish turi | **Release** (Debug WebEngine DLL’lari juda katta va sekin; ishlab chiqish Debug’da davom etadi) |
| Paket | `windeployqt --release` + MSVC runtime DLL’lari. Zip ichida `Robin` papkasi: ustida faqat `Robin.exe` (kichik ishga tushiruvchi) va `dastur\` papkasi (asl dastur, Qt DLL’lari va boshqalar). Hech narsa o‘rnatilmaydi. Installer yo‘q |
| Tozalangan (2026-12-17) | Qt tarjimalari (`translations\*.qm`), en-US/ru/uz’dan boshqa `locales`, keraksiz plaginlar (generic, networkinformation, qmltooling, qsqlite’dan boshqa sqldrivers, qschannel’dan boshqa tls, kerakmas rasm formatlari), `*.pdb/*.ilk/*.lib/*.exp`, txt fayllar. Natija: 53 ta fayl, ochilgan holda 233.5 MB |
| Sinovlar Windows’da | core 25/25 o‘tdi, GUI 4/4 dastur o‘tdi (`test_browser` 15 holat bilan, haqiqiy Windows oynasida) — MSVC bilan birinchi urinishda xatosiz yig‘ildi |
| Toza papkada tekshiruv | Zip ochildi, PATH’dan Qt va MSVC olib tashlandi, `Robin.exe https://example.com` 30 soniya ishladi, oyna sarlavhasi «Example Domain — Robin», haqiqiy sayt ko‘rindi (skrinshot: ish loglarida) |
| Tekshirilmagan | Sizning kompyuteringiz (Windows 11). Exe imzolanmagan, shuning uchun SmartScreen ogohlantirishi mumkin |

## 1b. Tezlik (Windows runner, Release, 2026-12-17)

O‘lchov `tests/perf`: `robin_perf` (Robin oynasi) va `bare_perf` (bezaksiz oddiy Qt brauzer) bir xil saytlarni ochadi. «Sekin hodisa» — 16 ms dan uzoq davom etgan interfeys ishi.

| | Tuzatishdan oldin (2f47d95) | Keyin (e037268) | Oddiy Qt brauzer |
|---|---|---|---|
| Oynani qayta yig‘ish, 16 ms dan sekin (2 marta o‘lchov) | 173–207 marta, jami ~6 s | 30–45 marta, jami 1.5–1.8 s | 8–11 marta, 0.4–1.0 s |
| 50 ms dan uzun qotishlar | 26 / 23 | 6 / 12 | 6 / 10 |
| YouTube ochilishi | 2831 / 2344 ms | 1593 / 1619 ms | 1638 / 1894 ms |
| Exe: oyna paydo bo‘lishi (3 marta) | 282 / 517 / 331 ms | 350 / 367 / 290 ms | — |
| Exe: example.com ochilishi | 518 / 782 / 519 ms | 434 / 519 / 420 ms | — |

Sabab: sayt yuklanayotganda varaq ro‘yxatidagi aylanuvchi belgi va yuklanish chizig‘i har kadrda butun oynani qayta yig‘dirardi; har yuklanish signalida varaqlar ro‘yxati va xatcho‘p bazasi qayta so‘ralardi. Endi belgi 10 marta/sek, chiziq faqat eni o‘zgarganda, ro‘yxat faqat o‘zgarganda chiziladi. Runner’da video karta yo‘q, shuning uchun raqamlar sizning kompyuteringizdagidan sekinroq bo‘lishi mumkin; nisbat muhim.

---

## 1c. B bosqichi modullari (topshiriq 9-bo‘lim)

| Modul | Holat | Qanday tekshirish | Sinov |
|---|---|---|---|
| Tejamkorlik | Tayyor | Sozlamalar → «TEJAMKORLIK»: «Uzoq ishlatilmagan varaqlarni uxlatish» (o‘chiq turadi), vaqt 15 daq/30 daq/1 soat/2 soat; «Hozirgi holat» — Robin + sahifa jarayonlari xotirasi, uxlayotgan varaqlar soni, ishga tushish vaqti. Varaq ustida o‘ng tugma → «Varaqni uxlatish». Ochiq varaq, ovoz/kamera/mikrofon/ekran ulashish, fayl yuklayotgan va formasida yuborilmagan matn bor varaqlar uxlatilmaydi (forma qiymatlari o‘qilmaydi — faqat «bor/yo‘q»). Uxlagan varaq bosilganda o‘sha sahifa va Orqaga/Oldinga tarixi bilan ochiladi | `uxlatish_qoidasi` (core), `BrowserTest::varaqUxlaydiVaUygonadi` (gui) |
| Brauzer xotirasi | Tayyor | Yon panel → «Xotira» (Ctrl+Shift+M). Odatda o‘chiq: «Brauzer xotirasini yoqish». Keyin faqat siz «Bu saytni eslab qolish» bosgan saytlardagi sahifalar eslab qolinadi (yoki «Faqat shu sahifani»). Qidiruv sahifa matni, PDF betlari va video subtitrlari bo‘yicha ishlaydi, natijada topilgan parcha ko‘rinadi; bosilsa o‘sha joyga qaytadi (matn o‘zgargan bo‘lsa — taxminiy joy va ogohlantirish). «Davom etish» — oxirgi o‘qilgan joylar; varaq guruhi menyusidan «guruhini xotirada saqlash» va paneldan qayta ochish. Olinmaydi: maxfiy oyna, parol maydoni bor sahifa, kirish/to‘lov/hisob manzillari, forma qiymatlari, tahrirlanadigan bloklar, yashirin matn, navigatsiya va pastki qism. Sozlamalar → «BRAUZER XOTIRASI»: saqlash muddati (30/90/365 kun/cheksiz), hajm chegarasi (50/200/1000 MB), «Xotirani butunlay o‘chirish». Hammasi shu kompyuterda, alohida `memory.sqlite` faylida; tashqariga hech narsa yuborilmaydi | `test_memory` (matn, bo‘laklash, muddat/hajm, FTS5 va oddiy qidiruv), `BrowserTest::xotira*` (10 ta: ruxsatsiz sayt, maxfiy oyna, parol sahifasi, forma/yashirin matn, joyga qaytish, matn o‘zgargan holat, video subtitr, PDF beti, ish guruhi, saytni o‘chirish) |
| Jonli bosh sahifa | Tayyor | Sahifada o‘ng tugma → «Bosh sahifaga qo‘shish (qiymatni kuzatish)…» (yoki «…» menyusi, Ctrl+K). Kerakli son, matn yoki jadval ustiga bosiladi (Esc — bekor), oynada nom, tekshiruv oralig‘i (15 daq…1 kun), «o‘zgarsa xabar ber», son uchun chegara («dan past/yuqori bo‘lsa») tanlanadi. Yangi varaqda kartalar: qiymat, oldingisidan farqi, qachon yangilangani; tekshirib bo‘lmasa karta rangi o‘zgaradi va «Ko‘rsatilgan qiymat HH:MM holatiga» deb yoziladi — eski qiymat yangi deb ko‘rsatilmaydi. Tekshiruv orqa fonda ko‘rinmas sahifada, bir saytdagi qiymatlar bitta yuklashda; xato bo‘lsa oraliq uzayadi, sayt 429/503 desa kamida 1 soat kutiladi. Maxfiy oyna, kirish/to‘lov/hisob sahifalari, parol maydoni bor sahifa, forma maydonlari va sayt dialoglari kuzatilmaydi. Sozlamalar → «JONLI BOSH SAHIFA»: to‘xtatib turish, Windows bildirishnomasi, hammasini o‘chirish | `jonli_son_ajratish`, `jonli_chegara_va_oraliq` (core), `BrowserTest::jonli*` (4 ta: tanlash va qo‘shish, maxfiy/parol rad, o‘zgarish va chegara xabari, 429 va topilmagan element) |
| Saytni moslash | Tayyor | Sahifada o‘ng tugma → «Saytni moslash…» (yoki «…» menyusi, Ctrl+K). Manzil satri ostida panel ochiladi, sahifa yopilmaydi. Element ustiga bosiladi (Esc — tanlovni bekor qilish), keyin: «Yashirish», «Rang ▾» (matn/fon, tayyor ranglar yoki o‘zingiz tanlagan rang), «Ajratish» (sariq hoshiya), «Blok qo‘shish…» (eslatma, sarlavha yoki ajratgich chiziq; 280 belgigacha oddiy matn, shablon sifatida saqlash mumkin), «Kattaroq blok» (tanlovni ota elementga kengaytirish), «Ortga» (Ctrl+Z), «Qoidalar ▾» (har birini alohida olib tashlash), «Asliga qaytarish». O‘zgarish darhol ko‘rinadi, lekin «Saqlash» (Ctrl+S) bosilmaguncha faqat oldindan ko‘rish; saqlanmagan holda yopilsa so‘raladi. Saqlangan qoidalar shu saytga qayta kirganda, keyin paydo bo‘lgan elementlarga ham qo‘llanadi; boshqa saytlarga tegmaydi. Rad etiladi: kirish/parol maydoni, to‘lov, cookie roziligi, sayt dialog oynalari, butun sahifani yopuvchi pardalar, maxfiy oyna. Sozlamalar → «SAYTNI MOSLASH»: moslangan saytlar ro‘yxati, tanlangan saytni asliga qaytarish, «Eksport…»/«Import…» (JSON fayl; importdan oldin nima qo‘shilishi va nima rad etilishi ko‘rsatiladi; faqat yashirish/rang/ajratish/matnli blok qabul qilinadi, skript hech qachon ishga tushmaydi), hammasini o‘chirish | `tarix_sayt_qoidalari` (core: selektor, rang, domen, matn chegaralari), `BrowserTest::saytniMoslash*` (6 ta: amallar va saqlash, saqlamasdan yopish va qayta yuklash, xavfli joylar rad, keyin paydo bo‘lgan element, eksport/import tekshiruvi, sozlamalar bo‘limi) |
| Tildan mustaqil o'qish | Tayyor (tarjimasiz) | Sahifada so'z yoki iborani (6 so'zgacha) belgilang, o'ng tugma → «Lug'atga qo'shish» (yoki Ctrl+Shift+Y). Oynada: so'z, o'zingiz yozadigan izoh (500 belgigacha, qatorlar saqlanadi), daraja (Yangi / O'rganyapman / Bilaman), so'z uchragan gap va manba. Bor so'z belgilansa «Lug'atda bor — ko'rish» chiqadi va tahrirlanadi. Yon panel → «Lug'at» (Ctrl+Shift+U): ochiq sahifada uchragan lug'at so'zlari (soni bilan; bosilsa sahifada topib ko'rsatadi), qidiruv, daraja bo'yicha saralash, har kartada izoh, gap, manba, sana; o'ng tugma — tahrirlash, darajani o'zgartirish, manbani ochish, o'chirish («Qaytarish» bilan). Rad etiladi: maxfiy oyna, kirish/parol/to'lov sahifalari, kiritish maydonlari va tahrirlanadigan bloklar, yashirin matn, internetdan boshqa sahifalar. Sozlamalar → «TILDAN MUSTAQIL O'QISH»: so'zlar soni, CSV eksport (Excel formulalari ishga tushmaydi), CSV import (oldin nima qo'shilishi va qaysi qatorlar rad etilishi ko'rsatiladi), lug'atni butunlay o'chirish. **Tarjima va ikki tilli subtitr hozircha o'chiq** (sizning qaroringiz): panelda ochiq yozilgan, hech qanday xizmat yoki model ulanmagan, hech bir matn tashqariga yuborilmaydi | `tarix_lugat_qoidalari` (core: so'zni tozalash, izoh, apostroflar, cheklovlar, CSV va formula himoyasi), `BrowserTest::lugat*` (4 ta: qo'shish va tahrir, rad etish, paneldagi sahifa so'zlari, CSV va sozlamalar), `BrowserTest::panelVaFaolVaraqKorinadi` |
| Alt+C hududdan olish | Tayyor | Sahifada Alt+C (yoki o'ng tugma → «Hududdan olish…», Ctrl+K → «Hududdan matn, rang va jadval olish»). Sahifa muzlatiladi, sichqoncha bilan hudud belgilanadi (Enter — butun ko'rinadigan sahifa, Esc yoki yana Alt+C — bekor, bir marta bosish — shu nuqtaning rangi). Oynada bo'limlar: «Matn» (sahifa matnidan, kod qatorlari va bo'sh joylari saqlanadi; tahrirlash mumkin), «Formula (LaTeX)» (MathML/KaTeX/MathJax'dan), «Jadval» (kataklarni tahrirlash, «Nusxalash» Excel'ga to'g'ridan qo'yiladi, «CSV saqlash…», «Excel saqlash…» — .xlsx, formulalar ishga tushmaydi), «Ranglar» (asosiy ranglar ulushi bilan, HEX va RGB nusxalash). Sahifada matn bo'lmasa (rasm), Windows'ning o'z matn tanish xizmati ishlatiladi — kompyuterning o'zida, internetga hech narsa ketmaydi (kerakli til Windows'da o'rnatilgan bo'lishi kerak). Olinmaydi: kiritish maydonlari (rasmda ham oq bilan yopiladi), yashirin/xira/usti yopilgan matn (pullik parda), boshqa saytdan qo'yilgan ramkalar; oynada nechta joy o'tkazib yuborilgani yoziladi. Rad etiladi: yangi varaq, ichki sahifalar, kirish/parol/to'lov sahifalari va parol maydoni bor har qanday sahifa. Hech narsa saqlanmaydi va yuborilmaydi | `hudud_qoidalari` (core: matn tozalash, HEX/RGB, CSV va formula himoyasi, XLSX tuzilishi va CRC, asosiy ranglar), `BrowserTest::hudud*` (6 ta: matn va kod, jadval CSV/XLSX, formula va butun sahifa, rang nuqtasi va ranglar ro'yxati, rad etish va bekor qilish, Windows matn tanish), `BrowserTest::yuklashChizigiSonadi` |


| Guruh | Soni | Nima tekshiriladi |
|---|---|---|
| `core` | 25 | `HistoryCases.json` dagi 6 holat (har biri alohida) + 19 chegaraviy holat: bo‘sh tarix, bitta element, chap/o‘ng chegara, bitta va ikkita yozuvni kesish, takroriy URL, yangilash, redirect, xato/bekor qilish, SPA, tiklash, varaqlar mustaqilligi, iterator umri |
| `test_urlinput` | 1 dastur | Domen → https, localhost/127.0.0.1/192.168.x/10.x/.local/`nas:5000`/`[::1]:8000` → http; `C++ ro‘yxat & iterator` UTF-8 kodlash; kirill; ichki manzillar qidiruvga ketmaydi; `javascript:` va `data:` sxemalari |
| `test_storage_session` | 1 dastur | Vaqtinchalik profil, SQLite migratsiya versiyasi, tashriflar, SQL in’ektsiyaga chidamlilik, davr bo‘yicha tozalash, xatcho‘p papkalari, tezkor havolalar tartibi, sessiya JSON, buzilgan JSON, maxfiy oyna sessiya yozmaydi, mavzu saqlanadi |
| `test_palette` | 1 dastur | Ctrl+K tartibi (varaqlar → xatcho‘plar → amallar), manzil va bir nechta so‘z bo‘yicha qidiruv |
| `test_browser` | 1 dastur, 15 holat | Haqiqiy WebEngine sahifalari bilan, pastda batafsil |

`test_browser` holatlari: yangi varaq tarixga kirmaydi · **A→B→C, B ga qaytish, D: A↔B↔D, «Oldinga» o‘chiq, tashriflar jurnalida C qoladi, ikkinchi varaq o‘zgarmaydi** · ro‘yxatdan yozuv tanlash · **«Faqat keraklisi» ikki marta yoqib-o‘chirish** (bloklar yashirinadi va qaytadi, element soni o‘zgarmaydi, qayta yuklanmaydi) · qoidasiz saytda sahifaga tegilmaydi · varaq amallari (yopish, qaytarish, ko‘chirish, oxirgi varaq) · xato sahifasi · mavzu almashishi · **barcha ko‘rinadigan tugmalarni bosish** (har birida nom yoki yordam matni bor) · **qisqa tugmalar veb-sahifa fokusda turganda** (Alt+←/→, Ctrl+T/W/H/L/K, Esc) · **yuklamani bekor qilish** (tarix buzilmaydi, fayl qolmaydi) · **25 varaq** · maxfiy oyna tarix yozmaydi.

Barcha sinovlar vaqtinchalik profilda ishlaydi va internetga chiqmaydi: sinov ichidagi kichik HTTP server `tests/gui/pages/` sahifalarini beradi. Sinov sahifalari dasturga kirmaydi.

---

## 1d. Robin Kids (qo‘shimcha funksiya, 2026-12-17)

Oddiy brauzer o‘zgarmaydi: Robin Kids faqat «…» menyusidagi «Robin Kids» bandi (yoki Ctrl+K → «Robin Kids'ni ochish», Sozlamalar → «ROBIN KIDS» → «Robin Kids'ni ochish») orqali ochiladi. Kirish ham, chiqish ham bitta tugma, PIN yoki parol yo‘q (sizning so‘rovingiz).

Maqsad: Robin Kids’da faqat bolalar uchun narsalar chiqadi. Himoya bitta saytga emas, **Robin Kids’da ochiladigan har bir sahifa va undagi har bir so‘rovga** ishlaydi:

| Nima | Qanday ishlaydi |
|---|---|
| Alohida oyna | O‘z ko‘rinishi bor (yorug‘, katta plitkalar), oddiy oynalar yashirinadi. «Robin Kids'dan chiqish» bosilsa oddiy oynalar qaytadi. X bilan yopilsa, keyingi safar Robin yana Robin Kids’dan ochiladi |
| Faqat ro‘yxatdagi saytlar | Sahifaning o‘zi faqat ro‘yxatdagi sayt (va uning subdomeni) bo‘lsa ochiladi: YouTube Kids, Scratch, Khan Academy, Code.org, PBS Kids, NatGeo Kids, NASA Space Place, Starfall, Kiddle. Boshqa sayt — havola, skript, orqaga tugmasi yoki yangi oyna orqali ham — ochilmaydi, «Bu sahifa Robin Kids ro‘yxatida yo‘q» chiqadi |
| Umumiy saytlar ro‘yxatga qo‘shilmaydi | Oddiy YouTube (youtube.com, youtu.be) yozilsa, o‘rniga YouTube Kids qo‘shiladi. Ijtimoiy tarmoqlar (TikTok, Instagram, Facebook, X, Telegram, Reddit va boshq.), umumiy video saytlar (Vimeo, Twitch, Rutube…), umumiy qidiruv (Google, Bing, Yandex, DuckDuckGo) va Vikipediya rad etiladi, kattalarga sababi aytiladi. Eski versiyada qo‘shilgan bo‘lsa ham ishlamaydi |
| Sayt ichidagi ramkalar | Ruxsatli sahifa ichidagi begona ramka (iframe) yuklanmaydi. Istisno faqat: YouTube video pleyeri (`/embed/`), «men robot emasman» tekshiruvi (`/recaptcha/`), Kiddle ichidagi natijalar |
| YouTube pleyeri | Boshqa saytdagi YouTube pleyeri «qat’iy cheklangan rejim»da, boshqa kanallar tavsiyasisiz (`rel=0`), video ustidagi izohlarsiz ochiladi. Video tugaganda yoki to‘xtaganda chiqadigan «boshqa videolar», «YouTube’da ochish» tugmasi va sarlavha havolasi yashiriladi. Oddiy YouTube sahifasiga o‘tib bo‘lmaydi |
| Reklama | Reklama tarmoqlari (Google Ads, DoubleClick, Taboola, Criteo va 40 ga yaqin boshqasi) hamma sahifada yopiq. Istisno: YouTube Kids o‘z pleyeri (Google bolalar uchun tekshirgan reklama) |
| Kattalar saytlari | Nomidan kattalar uchun ekani aniq ko‘rinadigan manzillarga (porn, xxx, casino, bet va h.k.) hech qanday so‘rov — rasm, video, skript ham — yuborilmaydi, ular ro‘yxatga ham qo‘shilmaydi |
| Xavfsiz qidiruv | Bosh sahifadagi qidiruv Kiddle orqali. Google/Bing/DuckDuckGo so‘rovlariga xavfsiz qidiruv belgisi majburan qo‘shiladi (ramka ichida bo‘lsa ham) |
| Cheklovlar | Fayl yuklab olinmaydi, kamera/mikrofon/joylashuv/bildirishnoma ruxsatlari berilmaydi, qalqib chiquvchi oynalar yo‘q. Robin Kids cookie va keshi oddiy brauzerdan alohida |
| Kunlik vaqt | Cheklanmagan / 30 / 60 / 90 / 120 daqiqa. Yuqorida «Qoldi: …» ko‘rinadi, 5 daqiqa qolganda ogohlantiradi, tugaganda sahifa yopilib «Bugungi vaqt tugadi» chiqadi. Ertasi kuni noldan boshlanadi |
| Kattalar sozlamasi | Sozlamalar → «ROBIN KIDS»: saytlar qo‘shish/olib tashlash, boshlang‘ich ro‘yxat, kunlik vaqt, bugungini nollash, oxirgi ochilgan sahifalar (100 tagacha, shu kompyuterda) va ularni tozalash |

Kod: qoidalar `src/core/KidsRules.*` (sinov: `bolalar_*`, 7 ta), filtr va sozlamalar `src/browser/KidsMode.*`, oyna `src/ui/KidsWindow.*`, `KidsHome.*`, `KidsSettings.*`, ranglar va shakllar alohida `src/ui/KidsTheme.*`. GUI sinov: `test_kids` (10 holat). Skrinshotlar: `tests/gui/shots_kids.cpp`.

**Hech bir brauzer filtri kafolat bera olmaydigan narsalar:**

- Ruxsatli sayt ichida foydalanuvchilar o‘zi joylagan narsalar (masalan Scratch’dagi boshqa bolalarning loyihalari va izohlari) — ularni sayt o‘zi tekshiradi.
- YouTube Kids ichida nima chiqishi — Google’ning o‘z tekshiruvi. Kattalar YouTube Kids sozlamalarida yosh guruhini («Kichik» yoki «O‘rta») tanlab, qidiruvni o‘chirib qo‘yishi mumkin.
- Kattalar ro‘yxatga qo‘shgan boshqa sayt — Robin uning ichini tekshira olmaydi, faqat umumiy saytlarni va nomidan kattalar uchun ekani ko‘rinadiganlarni rad etadi.
- PIN yo‘q (sizning so‘rovingiz), shuning uchun bola «Robin Kids'dan chiqish» tugmasini o‘zi bosishi mumkin.
- Haqiqiy saytlar (internet yo‘q joyda sinalgan) va sizning kompyuteringiz hali tekshirilmagan.

---|---|
| Alohida oyna | O‘z ko‘rinishi bor (yorug‘, katta plitkalar), oddiy oynalar yashirinadi. «Bolalar bo‘limidan chiqish» bosilsa oddiy oynalar qaytadi. X bilan yopilsa, keyingi safar Robin yana bolalar bo‘limidan ochiladi |
| Ruxsatli saytlar | Faqat ro‘yxatdagi saytlar (va ularning subdomenlari) ochiladi: YouTube Kids, Scratch, Khan Academy, Code.org, PBS Kids, NatGeo Kids, NASA Space Place, Starfall, Kiddle. Boshqa sayt — havola, skript, orqaga tugmasi yoki ichki ramka orqali ham — ochilmaydi, «Bu sahifa bolalar ro‘yxatida yo‘q» chiqadi. Yangi oyna ochadigan havolalar shu oynaning o‘zida ochiladi |
| Xavfsiz qidiruv | Bosh sahifadagi qidiruv Kiddle orqali. Google/Bing/DuckDuckGo ro‘yxatga qo‘shilsa ham xavfsiz qidiruv majburan yoqiladi, YouTube cheklangan rejimda ochiladi |
| Cheklovlar | Fayl yuklab olinmaydi, kamera/mikrofon/joylashuv/bildirishnoma ruxsatlari berilmaydi, qalqib chiquvchi oynalar yo‘q. Bolalar bo‘limining cookie va keshi oddiy brauzerdan alohida |
| Kunlik vaqt | Cheklanmagan / 30 / 60 / 90 / 120 daqiqa. Yuqorida «Qoldi: …» ko‘rinadi, 5 daqiqa qolganda ogohlantiradi, tugaganda sahifa yopilib «Bugungi vaqt tugadi» chiqadi. Ertasi kuni noldan boshlanadi |
| Kattalar sozlamasi | Sozlamalar → «BOLALAR BO‘LIMI»: saytlar qo‘shish/olib tashlash, boshlang‘ich ro‘yxat, kunlik vaqt, bugungini nollash, oxirgi ochilgan sahifalar (100 tagacha, shu kompyuterda) va ularni tozalash |

Kod: qoidalar `src/core/KidsRules.*` (sinov: `bolalar_*`), filtr va sozlamalar `src/browser/KidsMode.*`, oyna `src/ui/KidsWindow.*`, `KidsHome.*`, `KidsSettings.*`, ranglar va shakllar alohida `src/ui/KidsTheme.*`. GUI sinov: `test_kids` (9 holat). Skrinshotlar: `tests/gui/shots_kids.cpp`.

Cheklov: PIN yo‘qligi sababli bola «Chiqish» tugmasini o‘zi bosishi mumkin. Haqiqiy saytlar (internet yo‘q joyda sinalgan) va sizning kompyuteringiz hali tekshirilmagan.

---

## 1e. Sozlamalar, Robin Focus, Lug‘at va 5 dizayn (2026-12-17)

**Sozlamalar oynasi** yangi ko‘rinishda: chapda bo‘limlar ro‘yxati, o‘ngda kartalar, har bir sozlama qisqa izoh bilan.

**Robin Focus** — avvalgi «Faqat keraklisi». Asboblar qatorida «RF» belgisi («Robin Focus» yordam matni bilan), menyu va Sozlamalarda to‘liq nomi. Qoidalar va oynacha qayta ishlandi. Quyidagi A bosqichi bo‘limlarida eski nom tarix sifatida qoldi.

**Lug‘at**: ochiq sahifada lug‘atdagi so‘zlar belgilanadi, «Takrorlash» oynasi qo‘shildi, panel yangilandi.

**5 dizayn**: Robin Original (standart, hozirgi ko‘rinish o‘zgarmagan), Aurora va Eclipse (qorong‘i), Pearl va Samarqand (yorug‘).

| Nima | Qanday |
|---|---|
| Tanlash | Sozlamalar → Ko‘rinish → «Dizayn»; yangi varaq pastki o‘ng tugmasi → «Dizaynni tanlash…»; «…» menyu va Ctrl+K → «Dizaynni tanlash» |
| Tanlash oynasi | 5 karta. Karta bosilsa dizayn darrov ko‘rinadi, saqlanmaydi. «Qo‘llash» saqlaydi; «Bekor qilish», Esc, yopish — avvalgisi qaytadi; «Original’ga qaytish». Saqlangan dizayn kartasida «hozirgi» yozuvi |
| Saqlash | `appearance/design` (original/aurora/pearl/eclipse/samarqand). Noma’lum qiymat → original. Mavzu va yangi varaq foni alohida saqlanadi va faqat Robin Original’ga ta’sir qiladi («Robin Original uchun» yozuvi bilan) |
| Fon rasmlari | `assets/themes/<id>.png` → `:/robin/themes/<id>.png`. Namuna rasmlar (references) dasturga kirmaydi |
| Kontrast | Asosiy matn: Aurora 15.9, Pearl 13.8, Eclipse 17.6, Samarqand 11.1; urg‘u tugmasidagi matn 5.2–7.7 (hammasi ≥ 4.5) |
| Sinovlar | `BrowserTest::dizaynStandartVaNomalum`, `dizaynTanlagichBekorVaQollash`, `dizaynAlmashtirishYangiVaraq` (saqlash, bekor qilish, qorong‘idan qorong‘iga o‘tishda ham `Theme::changed`, Eclipse chapda va yon panel ochilganda, Pearl/Samarqand havola shakllari, 12 ta uzun havola sig‘ishi, maxfiy oyna). Linux’da 44/44 o‘tdi |
| Rasmlar | `robin_shots_designs` — 25 ta haqiqiy skrinshot (5 dizayn, tanlash oynasi, Sozlamalar, sahifa, Robin Focus, yon panel, 1024×640, 1366×768, uzun havolalar, maxfiy oyna) |

Men tanlagan standartlar: Eclipse guruhi chapda faqat bo‘sh joy ≥ 1100 px va yon panel yopiq bo‘lsa, aks holda o‘rtada; maxfiy yangi varaq har doim o‘zining qorong‘i ko‘rinishida (oyna ramkasi tanlangan dizaynda); yangi dizaynlarda faol RF tugmasi urg‘u rangida to‘ldiriladi; Eclipse faol varaq matni to‘q (#1A0C02) — kontrast uchun; tanlash oynasidagi kichik rasmlar fon rasmlaridan dastur ichida yasaladi; Pearl qidiruv belgisi ko‘k.

Tekshirilmagan: haqiqiy saytlar, sizning kompyuteringiz, 125–150% ekran masshtabi, haqiqiy 1920×1080 ekran.

---

## 3. A bosqichi talablari

### 3.1. Texnologiya va tuzilish (topshiriq 3-bo‘lim)

| Talab | Holat | Dalil |
|---|---|---|
| C++20, Qt Widgets + WebEngine, CMake | O‘tdi | `CMakeLists.txt`, `src/CMakeLists.txt` |
| MSVC 2022 x64 bilan yig‘ish | Sinab bo‘lmadi | `/utf-8 /W4 /permissive-` sozlangan; Windows’da `ishga_tushir.cmd` bilan tekshiriladi |
| Modullar ajratilgan: HistoryModel, NavigationController, BrowserTab, BrowserWindow, ProfileManager, Storage, FocusController, Theme | O‘tdi | `src/core`, `src/browser`, `src/ui` |
| `-DROBIN_BUILD_GUI=OFF` da Qt qidirilmaydi, yadro alohida sinaladi | O‘tdi | 25/25, Qt’siz yig‘ish |
| AUTOMOC, resurslar, UTF-8, versiya, Windows `.rc` ikonasi | O‘tdi / ikona Sinab bo‘lmadi | `resources/robin.qrc`, `resources/robin.rc.in` |
| Pulli API, akkaunt, AI, tashqi server yo‘q; telemetriya yo‘q | O‘tdi | Kodda tarmoqqa faqat WebEngine sahifalari chiqadi |

### 3.2. Oyna va interfeys (4-bo‘lim)

| Talab | Holat | Dalil |
|---|---|---|
| 1440×900 standart oyna | O‘tdi | `01_yangi_varaq.png` |
| 1366×768 va 1024×640 da moslashish; torda ikkilamchi amallar menyuga o‘tadi | O‘tdi | `15_oyna_1366x768.png`, `16_oyna_1024x640.png` (filtr tugmasi faqat ikonka bo‘lib qoladi) |
| 100/125/150/200% ekran masshtabi | Sinab bo‘lmadi | Layout va mantiqiy o‘lchovlar ishlatilgan, ikonkalar vektor (SVG). Windows ro‘yxatida |
| Yon panel 240 px, yig‘ilganda 56 px, tooltiplar, holati saqlanadi | O‘tdi | `18_yigilgan_panel.png`, `Sidebar::kKeng/kTor`, `robin.ini` |
| Logo, «Robin», yig‘ish tugmasi, «+ Yangi varaq», varaqlar ro‘yxati, pastda Tarix/Xatcho‘plar/Yuklamalar/Sozlamalar | O‘tdi | `01`, `02` skrinshotlar |
| Faol varaq kobalt, favicon, nom, yopish; ovoz, yuklanish, mahkamlangan belgilari | O‘tdi | `02`, `17` skrinshotlar; ovoz belgisi audio bo‘lgan saytda chiqadi (Windows’da YouTube’da tekshiring) |
| 25 varaqda ham pastki menyu ko‘rinadi, uzun nom qisqartiriladi, tooltip | O‘tdi | `17_25_varaq.png`, `yigirmaBeshVaraq` sinovi |
| Birinchi ishga tushishda bitta yangi varaq | O‘tdi | `01_yangi_varaq.png` |
| Bitta 52–60 px asboblar qatori: orqaga, oldinga, yangilash/to‘xtatish, sayt ma’lumoti, manzil, yulduz, «Faqat keraklisi», menyu | O‘tdi | `02_sayt.png` (balandlik 56 px) |
| Windows oyna boshqaruvi, Snap, Alt+F4, chetidan tortish | Qisman / Sinab bo‘lmadi | **Qaror:** tizim ramkasi ishlatiladi (qorong‘i sarlavha DWM orqali). Shuning uchun boshqaruv tugmalari bitta to‘plam bo‘ladi va Snap, Alt+F4 o‘z-o‘zidan ishlaydi. Maketdagi kabi ixcham sarlavha `robin.ini` → `ui/compactTitleBar=true` bilan yoqiladi, lekin u ikkinchi darajali |
| Bitta yordamchi panel, Esc bilan yopiladi, kontent ezilmaydi | O‘tdi | Panel kontent ustida ochiladi (392 px). `07`, `08`, `09` skrinshotlar, `klaviaturaVebFokusda` sinovi |
| Ctrl+K: varaqlar → xatcho‘plar → amallar, Enter ochiq varaqqa o‘tadi, ↑↓, Esc fokusni qaytaradi | O‘tdi | `10_ctrl_k.png`, `test_palette` |
| «Ishga qaytish» satri: «Dizayn · 4 ta varaq» + «Davom etish»; ma’lumot bo‘lmasa ko‘rinmaydi; maxfiyda yo‘q; avval faol varaq yuklanadi | O‘tdi | `01_yangi_varaq.png`, `sessiyaJson` sinovi. Nom: faol varaq guruhining nomi, bo‘lmasa domeni |
| Yangi varaq: fon rasmi nisbat saqlanib to‘ldiradi (cover), yorug‘ mavzuda och fon | O‘tdi | `01`, `13_yorug_yangi_varaq.png` |
| Logo + «Robin», 560–720 × 52–60 px qidiruv satri, lupa, «Qidiruv yoki manzil kiriting», Ctrl+L ishorasi; ikki satr bitta mantiq | O‘tdi | `01_yangi_varaq.png`; ikkalasi `UrlInput` dan foydalanadi |
| Tezkor havolalar (Google, YouTube, GitHub, Wikipedia, Qo‘shish), harfli belgilar, qo‘shish/tahrirlash/tartiblash/o‘chirish | O‘tdi | `01`; `tezkorHavolalar` sinovi. Brend logotiplari ataylab ishlatilmadi (savdo belgilari) |
| O‘ng pastda «Sozlash», soat/statistika/reklama yo‘q | O‘tdi | `01_yangi_varaq.png` |
| Ranglar jadvali (qorong‘i va yorug‘) | O‘tdi | `src/ui/Theme.cpp` jadval bilan bir xil |
| Matn kontrasti ≥ 4.5:1 | O‘tdi | Hisoblandi: asosiy matn 18.0 / 15.0, yordamchi 8.2–9.4 / 5.8–6.2, urg‘u 7.3 / 6.5, faol varaq matni 6.3 / 6.5. Xira rang faqat o‘chirilgan tugmalarda (WCAG bundan istisno) |
| Segoe UI 14–16 px, 18–20 px vektor ikonkalar, kamida 32×32 bosish sohasi, emoji yo‘q | O‘tdi / shrift Sinab bo‘lmadi | Konteynerda Segoe UI yo‘q, o‘rniga boshqa shrift chizildi. Windows’da ko‘ring |
| accessibleName va yordam matni har bir ikonka tugmasida | O‘tdi | `barchaTugmalarniBosish` har tugmani tekshiradi |
| Hover/bosilgan/fokus/faol/o‘chirilgan/yuklanish/xato holatlari | O‘tdi | `Theme.cpp` QSS, `19_xato_sahifasi.png` |
| 120–180 ms o‘tishlar va «harakatni kamaytirish» | O‘tdi | Panel yig‘ilishi 160 ms; Sozlamalar → Ko‘rinish → «Harakatni kamaytirish» |
| Robin qanoti rangidagi ingichka yuklanish chizig‘i | O‘tdi | Asboblar qatori ostida |
| Tab / Shift+Tab fokus tartibi | Qisman | Qt standart tartibi; Windows’da klaviatura bilan bir aylanib chiqing |

### 3.3. Tarix modeli (5-bo‘lim)

| Talab | Holat | Dalil |
|---|---|---|
| `std::list<Entry> sahifalar` + `iterator joriy`, bo‘shda `joriy == end()` | O‘tdi | `src/core/HistoryModel.h` |
| `ochish`: `erase(next(joriy), end())`, `push_back`, `prev(end())` | O‘tdi | `HistoryModel.cpp`, izohlar bilan |
| `orqaga/oldinga` chegarada false; `hozir/tarix/canBack/canForward` | O‘tdi | `tarix_chap_chegara`, `tarix_ong_chegara` |
| Nusxalash taqiqlangan, ko‘chirish xavfsiz, indeks uchun ro‘yxat aylanmaydi | O‘tdi | `tarix_iterator_umri` |
| Yangi varaq tarixga kirmaydi | O‘tdi | `yangiVaraqYozuvQoshmaydi` |
| Barcha kirish yo‘llari bitta kontroller orqali; tasdiqlangan navigatsiya bir marta yoziladi; redirect = bitta yozuv | O‘tdi | `NavigationController`, `tarix_redirect_bitta_yozuv`, `abcOrqagaD` |
| Xato, bekor qilish, iframe, yuklama tarixni buzmaydi; SPA | O‘tdi | `tarix_xato_va_bekor`, `tarix_spa_tarixi`, `yuklamaBekorQilinadi` |
| POST o‘zboshimchalik bilan qayta yuborilmaydi | O‘tdi | Qayta yuborish so‘ralsa «Forma qayta yuborilmaydi» xabari chiqadi |
| Uch xil tarix: varaq Back/Forward, SQLite tashriflar jurnali, kontent xotirasi | Qisman | Birinchi ikkitasi tayyor va ajratilgan. Kontent xotirasi — B bosqichidagi «Brauzer xotirasi» moduli |
| Orqaga/Oldinga ustida o‘ng tugma — yaqin sahifalar ro‘yxati, ID bo‘yicha o‘tish | O‘tdi | `royxatdanTanlash` sinovi |
| HistoryCases.json oltita holat | O‘tdi | `tarix_json_1` … `tarix_json_6` |

### 3.4. Kundalik brauzer (6-bo‘lim)

| Talab | Holat | Dalil |
|---|---|---|
| Haqiqiy HTTP/HTTPS saytlar, havolalar, yangilash, to‘xtatish, scroll | Qisman | Lokal sahifalarda O‘tdi. Ochiq internet saytlari — Sinab bo‘lmadi (Windows ro‘yxati) |
| Sahifadan qidirish, zoom | O‘tdi | Ctrl+F, Ctrl+±/0 |
| Internet/DNS/sertifikat xatosida tushunarli sahifa va «Qayta urinish» | O‘tdi | `19_xato_sahifasi.png`, `xatoSahifasi` sinovi |
| «Sayt xavfsiz» degan kafolat berilmaydi | O‘tdi | Sayt ma’lumoti faqat «aloqa shifrlangan / shifrlanmagan» deydi |
| UTF-8 qidiruv, domen → https, localhost/port → http, ichki manzillar qidiruvga ketmaydi | O‘tdi | `test_urlinput` |
| Takliflar faqat mahalliy (varaqlar, tarix, xatcho‘plar), har harf tashqariga yuborilmaydi | O‘tdi | `src/ui/Suggestions.cpp` — tarmoqqa so‘rov yo‘q |
| Varaq: yaratish, tanlash, yopish, ko‘chirish, mahkamlash, dublikat, ovozsiz, boshqalarini yopish, qaytarish, oxirgi varaq → bo‘sh varaq | O‘tdi | Varaq menyusi; `varaqAmallari` sinovi |
| O‘rta tugma / Ctrl+Click — yangi varaq; popup boshqaruvi | O‘tdi | Foydalanuvchi bosmagan popup bloklanadi, «Baribir ochish» taklifi chiqadi |
| Xatcho‘p: qo‘shish, papka, tahrirlash, o‘chirish, qidirish | O‘tdi | `08_xatchoplar.png`, `xatchoplar` sinovi |
| Tarix: sana va matn bo‘yicha qidirish, bittasini yoki davrni tozalash | O‘tdi | `07_tarix_paneli.png`, `davrBoyichaTozalash` |
| Varaq guruhlari | Qisman | Nom berish va guruh varaqlarini yonma-yon qo‘yish bor. Guruhni yig‘ish va rangli chiziq — yo‘q |
| Oxirgi sessiyani tiklash, fon varaqlari talab bo‘yicha yuklanadi | O‘tdi | `sessiyaJson`; fon varaqlari bosilganda yuklanadi |
| Yuklamalar: joy, progress, bekor qilish, xato, tugash, papkani ochish; pauza faqat dvigatel ruxsat bersa; avtomatik ishga tushirilmaydi | O‘tdi | `yuklamaBekorQilinadi`; yuklamalar ro‘yxati faqat xotirada |
| PDF ichki ko‘ruvchi | Sinab bo‘lmadi | `PdfViewerEnabled` yoqilgan; Windows ro‘yxatida |
| Sozlamalar: qidiruv tizimi, boshlanish, mavzu, zoom, til, ruxsatlar, yuklash papkasi, ma’lumotlarni tozalash | O‘tdi | `09_sozlamalar.png`, `sozlamalarSaqlanadi` |
| O‘zbekcha asosiy til; ru/en «tarjima tayyor emas» deb ko‘rsatiladi | O‘tdi | `translations/` fayllari tayyor, lekin bo‘sh |
| Qisqa tugmalar (Ctrl+T/W/Shift+T, Ctrl+Tab, Ctrl+N/Shift+N, Ctrl+L, Alt+←/→, Ctrl+R, Esc, Ctrl+D/H/J/F, Ctrl+±/0, F11) veb fokusda ham | O‘tdi | `klaviaturaVebFokusda` sinovi |

### 3.5. «Faqat keraklisi» (7-bo‘lim)

| Talab | Holat | Dalil |
|---|---|---|
| Bir bosishda yashirish, yana bosishda qaytarish, sahifa siljimaydi va qayta yuklanmaydi | O‘tdi | `03` → `04` → `06` skrinshotlar, `faqatKeraklisiIkkiMarta` |
| YouTube: tavsiyalar, Shorts, izohlar alohida; video, tugmalar va subtitr saqlanadi | Qisman | Lokal YouTube nusxasida O‘tdi. Haqiqiy youtube.com — Sinab bo‘lmadi. **Avtomatik ijro** sozlamasi o‘chiq holda «keyingi bosqichda» deb ko‘rsatiladi |
| Qo‘llab-quvvatlanadigan saytlar | O‘tdi | YouTube, X (x.com, twitter.com), Reddit — `resources/focus/rules.json` |
| Domen bo‘yicha yoqish/o‘chirish, «Asliga qaytarish», umumiy standart sozlamalarda | O‘tdi | `05_faqat_keraklisi_sozlash.png` |
| Qoida yo‘q bo‘lsa «Bu sahifa uchun qoida yo‘q», sahifaga tegilmaydi | O‘tdi | `qoidasizSaytdaSahifaOzgarmaydi` |
| Soxta statistika yo‘q | O‘tdi | Hech qanday hisoblagich ko‘rsatilmaydi |
| Izolyatsiyalangan skript muhiti, faqat CSS bilan yashirish, element o‘chirilmaydi, o‘chganda hammasi tozalanadi | O‘tdi | `ApplicationWorld`, `display:none` qoidalari; element soni sinovda tekshiriladi |
| `:has()` tanlovchilari | Qisman | Qt 6.4 (Chromium 102) `:has()` ni tushunmaydi: YouTube chap menyusidagi «Shorts» bandi konteynerda yashirinmaydi. Qt 6.8 da (Chromium 122) ishlashi kerak. Har tanlovchi alohida qoida, shuning uchun qolganlari buzilmaydi |
| Maxfiy oynada filtr holati faqat xotirada | O‘tdi | Diskka yozilmaydi |

### 3.6. Maxfiylik va ishonchlilik (8-bo‘lim)

| Talab | Holat | Dalil |
|---|---|---|
| Doimiy nomli profil + alohida off-the-record maxfiy profil | O‘tdi | `ProfileManager` |
| Maxfiy oyna aniq ajralib turadi, tashrif/sessiya/yopilgan varaq yozilmaydi; fayllar diskda qolishi va IP yashirilmasligi tushuntiriladi | O‘tdi | `20_maxfiy_oyna.png`, `maxfiyOynaTarixYozmaydi`, `maxfiyOynaSessiyagaYozilmaydi` |
| Sertifikat xatolari avtomatik qabul qilinmaydi | O‘tdi | Xato hech qachon qabul qilinmaydi — xato sahifasi chiqadi |
| Sandbox va jarayon izolyatsiyasi o‘chirilmaydi | O‘tdi | Kodda sandbox flag yo‘q |
| Kamera, mikrofon, joylashuv, bildirishnoma, ekran ulashish — sayt nomi bilan so‘rov, noaniqda rad | O‘tdi / Sinab bo‘lmadi | Qt 6.8 `permissionRequested` bilan; Qt 6.4 da so‘rov avtomatik rad etiladi. Windows’da tekshiring |
| Xavfli sxemalar tekshiriladi, manzil satrida haqiqiy domen | O‘tdi | `sxemalar` sinovi |
| SQLite: foydalanuvchi papkasida, parametrli so‘rovlar, versiyali migratsiyalar | O‘tdi | `sqlInyeksiyaXavfsiz`, `profilVaqtinchalik` |
| Parol va tokenlar ochiq faylga yozilmaydi; telemetriya, sinxronlash yo‘q | O‘tdi | — |

### 3.7. Qabul mezonlari (11-bo‘lim)

| Talab | Holat |
|---|---|
| HistoryCases.json 6 holat + chegaraviy sinovlar | O‘tdi |
| Integratsiya: A→B→C, B, D; ikkinchi varaq; «Faqat keraklisi» ikki marta | O‘tdi |
| Vaqtinchalik profil: xatcho‘p va mavzu saqlanishi, maxfiy sessiya yozilmasligi, yuklamani bekor qilish, klaviatura, xato oynasi, 25 varaq | O‘tdi |
| Tarmoq talab qiladigan sinovlar oflayn CTest’dan ajratilgan | O‘tdi (barcha sinovlar oflayn) |
| Ochiq HTTPS saytlarida tekshirish | Sinab bo‘lmadi |
| Barcha ko‘rinadigan tugmalar bosildi, bo‘sh menyu yo‘q | O‘tdi |
| Haqiqiy skrinshotlar va maket bilan solishtirish | O‘tdi | 

---

## 4. Skrinshotlar va maket bilan solishtirish

Hammasi `docs/screenshots/` da, ishlayotgan dasturdan olingan (xvfb, 1440×900). Maket rasmi dasturda ishlatilmaydi.

| Fayl | Nima |
|---|---|
| `01_yangi_varaq.png` | Yangi varaq, qorong‘i mavzu |
| `02_sayt.png` | Oddiy sayt (lokal nusxa) |
| `03`/`04`/`06` | «Faqat keraklisi» oldin / keyin / qaytarilgandan keyin |
| `05_faqat_keraklisi_sozlash.png` | Sayt bo‘yicha sozlash oynasi |
| `07`, `08`, `09` | Tarix, xatcho‘plar, sozlamalar paneli |
| `10_ctrl_k.png`, `11_menyu.png` | Buyruqlar paneli, qo‘shimcha menyu |
| `12`, `13`, `14` | Yorug‘ mavzu: sayt, yangi varaq, tarix |
| `15`, `16` | 1366×768 va 1024×640 |
| `17_25_varaq.png`, `18_yigilgan_panel.png` | 25 varaq, yig‘ilgan yon panel |
| `19_xato_sahifasi.png`, `20_maxfiy_oyna.png` | Xato sahifasi, maxfiy oyna |

Maket (`materials/design/Robin_UI.png`) bilan solishtirib tuzatilganlar: yon panel tugmalari balandligi va uslubi, logo va «Robin» yozuvi o‘lchami (maketdagidek yonma-yon, katta), «Ishga qaytish» satri joyi, «Faqat keraklisi» tugmasining urg‘u chegarasi, yorug‘ mavzuga o‘tganda butun oynaning qayta chizilishi.

Maketdan ongli farqlar:

- **Oyna boshqaruvi** — tizim ramkasi (yuqoriga qarang). Maketdagi o‘z tugmalari ixcham sarlavha rejimida bor.
- **Yangi varaqda manzil satri** «Yangi varaq» va globus o‘rniga qidiruv ishorasini ko‘rsatadi: foydalanuvchi qayerga yozishni darhol ko‘radi.
- **Tezkor havolalar** — brend logotiplari o‘rniga harfli belgilar.
- **Maketdagi ochiq saytlar** (kun.uz, GitHub va h.k.) — faqat misol, dastur bitta yangi varaq bilan ochiladi.

---

## 5. Men tanlagan standartlar (siz uxlayotganingizda)

Siz «so‘ramasdan tayyorlab qo‘y» deganingiz uchun quyidagilarni o‘zim tanladim. Har birini keyin osongina o‘zgartirish mumkin.

| Mavzu | Tanlov |
|---|---|
| Oyna ramkasi | Tizim ramkasi + qorong‘i sarlavha (Snap va Alt+F4 kafolatli). Ixcham sarlavha — `ui/compactTitleBar` |
| Yon panellar | Kontent ustida, 392 px, bir vaqtda bittasi |
| Mavzu | «Tizim» (Windows sozlamasiga ergashadi) |
| Qidiruv tizimi | Google (sozlamalarda almashtiriladi) |
| Boshlanish | Yangi varaq; sessiyani tiklash satri yangi varaqda taklif qilinadi |
| «Faqat keraklisi» tugmasi | Qoidasi bor saytda — bir bosishda yoqadi/o‘chiradi. Qoidasiz saytda — sozlash oynasi. O‘ng tugma yoki xabardagi «Sozlash» — har doim sozlash oynasi |
| YouTube avtomatik ijro | O‘chiq va «keyingi bosqichda» deb belgilangan (ishonchli qoida hali yo‘q) |
| Xato sahifasi | Chromium’ning ichki xato sahifasi o‘rniga Robin’ning o‘z oynasi |
| Tashrif yozish | Har bir tarix yozuvi uchun bir marta; maxfiy oynada hech qachon |
| Popup | Foydalanuvchi bosmagan popup bloklanadi, «Baribir ochish» taklif qilinadi |
| Yuklamalar ro‘yxati | Faqat xotirada (fayllar o‘zi diskda qoladi) |
| Sessiya | Faqat oxirgi oddiy oyna yopilganda saqlanadi |
| Qo‘shimcha tugmalar | Ctrl+1…9, Ctrl+Shift+A, Ctrl+Shift+F, Ctrl+B, Ctrl+Shift+O, Alt+D, F6, F3, F5 |
| Esc tartibi | Buyruqlar paneli → qidiruv → yon panel → to‘liq ekran → yuklashni to‘xtatish |
| Yopishda | Faol yuklama bo‘lsa ogohlantiradi |

---

## 6. Windows’da tekshirish ro‘yxati

Bu bandlarni konteynerda tekshirib bo‘lmadi. Iltimos, `README_UZ.md` bo‘yicha yig‘ib, ko‘rib chiqing:

1. `ishga_tushir.cmd` xatosiz yig‘iladimi (MSVC 2022, Qt 6.8). Ogohlantirishlar bo‘lsa, ro‘yxatini yuboring.
2. `ishga_tushir.cmd /tests`, keyin `tools\test.cmd` — 29/29. GUI sinovlari offscreen’da o‘tmasa: `ishga_tushir.cmd /tests /guiwin`, keyin `tools\test.cmd /label gui`.
3. Haqiqiy saytlar: google.com, kun.uz, github.com, wikipedia.org — ochilishi, havolalar, orqaga/oldinga.
4. **YouTube**: «Faqat keraklisi» bosilganda tavsiyalar, Shorts javoni va chap menyudagi Shorts yashirinsinmi; video, tugmalar, subtitr qolsinmi; qayta bosganda hammasi qaytsinmi. Ovoz belgisi varaqda chiqsinmi.
5. Oyna: Win+← / Win+→ (Snap), Alt+F4, chetidan tortish, sarlavhani ikki marta bosish, sarlavha qorong‘i bo‘lishi.
6. Ekran masshtabi: Sozlamalar → Displey → 125%, 150%, 200% — matn kesilmasin, ikonkalar xira bo‘lmasin.
7. Segoe UI shrifti va o‘, g‘ harflari to‘g‘ri chizilishi.
8. PDF fayl ochilishi (ichki ko‘ruvchi) va yuklab olish.
9. Yuklama: biror fayl yuklab olish, bekor qilish, «Papkada ko‘rsatish».
10. Sertifikat xatosi: `https://expired.badssl.com` — xato sahifasi chiqib, sahifa ochilmasligi kerak.
11. Ruxsatlar: `https://permission.site` da kamera/joylashuv so‘rovi sayt nomi bilan chiqishi, «Rad etish» ishlashi.
12. Maxfiy oyna: tarixga hech narsa yozilmasligi, yopilgandan keyin sessiyada yo‘qligi.
13. Tab / Shift+Tab bilan butun oynani aylanib chiqish.

---

## 7. Qolgan ishlar va cheklovlar

**A bosqichida qilinmaganlar:**

- ~~HTTP autentifikatsiya oynasi~~ — tahlil J04 bo‘yicha qo‘shildi (pastdagi 7a-bo‘lim).
- Varaq guruhlari asosiy darajada: guruhni yig‘ish va rangli belgi yo‘q.
- YouTube avtomatik ijroni o‘chirish — ishonchli usul haqiqiy saytda sinovdan keyin qo‘shiladi.
- Ruscha va inglizcha tarjimalar — fayllar tayyor, matnlar tarjima qilinmagan.
- Uch xil tarixning uchinchisi (kontent xotirasi) — B bosqichida.

**Ruxsatingizni kutayotganlar:** installer va C bosqichi. (B bosqichi topshirilgan; Windows paketi 1a-bo‘limda.)

### 7a. Qo‘llanadigan sahifa turlari (tahlil J04)

| Tur | Holati |
|---|---|
| `https://`, `http://` saytlar | Ochiladi. `http` sahifada manzil qatori «xavfsiz emas» deydi. |
| Login/parol so‘raydigan saytlar va proksilar (HTTP Basic/Digest/NTLM) | «Saytga kirish» oynasi chiqadi: sayt nomi, sayt izohi, `http` bo‘lsa ochiq yuborilishi haqida ogohlantirish. Robin login va parolni saqlamaydi. Noto‘g‘ri parolda qayta so‘raydi, 3 marta mos kelmasa to‘xtaydi. Bekor qilinsa, sayt o‘z javobini ko‘rsatadi va «Kirish bekor qilindi» xabari chiqadi. |
| Mahalliy fayl (`file://`), PDF | Ichki ko‘ruvchida ochiladi. Fayl yo‘q bo‘lsa — xato sahifasi, «Orqaga» ishlaydi. |
| Forma natijasi (POST) | Yangilash va xato sahifasidagi «Qayta urinish» formani ikkinchi marta yubormaydi (avtomatik sinov `j04_formaIkkiMartaYuborilmaydi`). |
| `chrome://gpu`, `chrome://version` va boshqa tashxis sahifalari | Ochiladi. |
| `about:`, `data:`, `blob:`, `view-source:` | Ochiladi (saytdan asosiy oynaga `data:` o‘tishni Chromium o‘zi to‘sadi). |
| `javascript:`, `ftp:`, `mailto:` va boshqa sxemalar | Ochilmaydi, «“…:” turidagi manzillarni Robin ochmaydi» xabari chiqadi. |
| Mijoz sertifikati so‘raydigan saytlar (smart-karta, korporativ) | Qo‘llanmaydi: sayt sertifikatsiz davom etadi yoki rad etadi. |

Haqiqiy kompyuterda tekshirilishi kerak: ulanish uzilganda xato sahifasi va «Qayta urinish», PDF, sichqonchaning o‘ng tugmasi menyusi (Windows paketida).

---

## 8. Git tarixi

| Commit | Mazmuni |
|---|---|
| `dd5d1e6` | Tarix yadrosi: HistoryModel, HistorySync va 25 ta CTest sinovi |
| `0febc04` | Test makrosidagi xato (ASan topdi) tuzatildi |
| `80634be` | Qt interfeysi, WebEngine varaqlari, «Faqat keraklisi», panellar, GUI sinovlari |
| `d606c7b` | Klaviatura, yuklama, 25 varaq sinovlari; Windows ikona yo‘li |
| `c73d93b` | README_UZ.md, STATUS.md, build.ps1, test.ps1 |
