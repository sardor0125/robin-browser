# Tahlil bo'yicha tuzatishlar (Robin 0.2.0)

«Robin_Tahlil.md» dagi 72 bandning har biri hozirgi kodda tekshirildi va tuzatildi. Har band uchun avtomatik sinov bor; ular GitHub Actions (Windows) da paket yig'ilishidan oldin ishlaydi.

**Holat belgilari**

- **Tuzatildi** — kod tuzatildi va avtomatik sinov o'tdi.
- **Tuzatildi · PC** — sinov sahifalarida o'tdi, lekin haqiqiy saytlar, video karta yoki 125–150% masshtabda sizning kompyuteringizda ko'rish kerak.
- **Qisman** — asosiy muammo tuzatildi, tavsiyaning bir qismi qolgan (izohda yozilgan).

**Jami:** 59 — Tuzatildi, 13 — Tuzatildi · PC.

| Band | Nomi | Tahlildagi turi | Holat | Sinov | Commit | Izoh |
|---|---|---|---|---|---|---|
| A01 | Maxfiy oynani yopish | Birinchi navbat | Tuzatildi | test_tahlil: a01_maxfiyProfilTozalanadi | 05d3862 |  |
| A02 | «Varaqlarni eslab qolish» o‘chirilganda | Birinchi navbat | Tuzatildi | test_tahlil: a02_saqlashOchiqBolsaTaklifYoq | 05d3862 |  |
| A03 | Bir nechta oyna va kutilmagan yopilish | Birinchi navbat | Tuzatildi | test_tahlil: a03_barchaOynalarBirgaSaqlanadi, a03_davomEtishHammaOynalar | 05d3862 | Ctrl+Shift+Q — hamma oynalardan chiqish |
| A04 | Fayl yoki havola bilan ishga tushirish | Keyingi tuzatish | Tuzatildi | test_tahlil: a04_buyruqQatoriTiklashdaHam | 05d3862 |  |
| A05 | Sessiyani o‘qish va faol varaq | Keyingi tuzatish | Tuzatildi | test_storage_session: sessiyaFaolVaraqSurilmaydi | 05d3862 |  |
| A06 | Yozilgan matn bilan varaqni yopish | Birinchi navbat | Tuzatildi | test_tahlil: a06_yozilganMatnSoraladi | 05d3862 |  |
| A07 | Maxfiy oynada ma’lumot tozalash | Keyingi tuzatish | Tuzatildi | test_tahlil: a07_tozalashProfiliAniq | 27b889d |  |
| A08 | Sayt ruxsatlari va savol oynalari | Keyingi tuzatish | Tuzatildi | test_tahlil: a08_ruxsatlarNavbatda | 27b889d | Navbatda ko'pi bilan 4 ta so'rov |
| B01 | C++ tarix modeli | Yadro sinovi o‘tdi | Tuzatildi | yadro: tasodifiy_etalon (100 000 amal) | 7db0c86 | Kod o'zgarmadi, sinov qo'shildi |
| B02 | Tarix to‘lganda eski manzilni almashtirish | Keyingi tuzatish | Tuzatildi | yadro: tarix_tolganda | 27b889d |  |
| B03 | «Oldinga» va qayta yo‘naltirish | Keyingi tuzatish | Tuzatildi | yadro: oldinga_redirect | 27b889d |  |
| B04 | Manzil yoki qidiruvni tanlash | Keyingi tuzatish | Tuzatildi | test_urlinput: noaniq_manzil | 7eea99a | «Manzilni ochish» taklifi |
| B05 | Manzil taklifida sarlavha adashishi | Keyingi tuzatish | Tuzatildi | test_tahlil: b05_tavsiyaSonggiSarlavha | 9bc2e2a |  |
| B06 | O‘zbekcha va kirillcha qidiruv | Keyingi tuzatish | Tuzatildi | test_tahlil: b06_tutuqVaKirillQidiruv | 7eea99a |  |
| B07 | Ochiq varaqni manzildan topish | Qulaylik va sifat | Tuzatildi | test_tahlil: b07_ochiqVaraqqaOtish | ca9912d |  |
| B08 | Tarix paneli va vaqt oralig‘i | Keyingi tuzatish | Tuzatildi | test_tahlil: b08_tarixYanaKorsatish | 7eea99a | Bir sahifada 500 tadan |
| B09 | Xatcho‘plar va papkalar | Keyingi tuzatish | Tuzatildi | test_tahlil: j03_yoqYozuvMuvaffaqiyatEmas | 9bc2e2a, 27b889d |  |
| C01 | Dizayn tanlash va oldindan ko‘rish | Keyingi tuzatish | Tuzatildi | test_tahlil: c01_dizaynKartalariQatorlarda | dc45459 |  |
| C02 | Robin Original | Qulaylik va sifat | Tuzatildi · PC | test_tahlil: c02_qisqaOynadaHammaDizayn | fee4b56 | PC: 125–150% masshtab |
| C03 | Aurora | Qulaylik va sifat | Tuzatildi · PC | test_tahlil: c03_yozuvKontrasti, c02_… | fee4b56 | PC: haqiqiy fon rasmlari bilan |
| C04 | Pearl | Qulaylik va sifat | Tuzatildi · PC | test_tahlil: c02_qisqaOynadaHammaDizayn | fee4b56 | PC: 125–150% masshtab |
| C05 | Eclipse | Qulaylik va sifat | Tuzatildi | test_tahlil: c05_eclipseChegarasi | fee4b56 |  |
| C06 | Samarqand | Qulaylik va sifat | Tuzatildi · PC | test_tahlil: c02_…, c03_yozuvKontrasti | fee4b56 | PC: 125–150% masshtab |
| C07 | Yangi varaqlarda havolalarni ko‘rsatish | Keyingi tuzatish | Tuzatildi | test_tahlil: c07_havolalarHammaVaraqda | 24d0481 |  |
| C08 | Tezkor havolalar ro‘yxatini saqlash | Birinchi navbat | Tuzatildi | test_tahlil: c08_tezkorHavolalarTranzaksiyada | 9bc2e2a |  |
| C09 | Fon keshi va masshtablash | Qulaylik va sifat | Tuzatildi | test_tahlil: c09_fonKeshi | fee4b56 |  |
| C10 | Mahkamlangan varaqlar va guruhlar | Keyingi tuzatish | Tuzatildi | test_tahlil: c10_mahkamlanganlarBirga | 531d13c |  |
| C11 | Sahifa ichida qidirish | Keyingi tuzatish | Tuzatildi | test_tahlil: c11_qidiruvEskiJavob | eba1d97 |  |
| C12 | Buyruqlar palitrasi va tezkor tugmalar | Qulaylik va sifat | Tuzatildi | test_palette: tutuqTurlari, koPVaraqdaAmalYuqorida, klaviaturadanIshgaTushirish | 8ab78f5 |  |
| C13 | Sozlamalar va interfeys tili | Qulaylik va sifat | Tuzatildi | test_tahlil: c13_sozlamalarIkkiOynada | 0d7f72d | Rus/ingliz tili «tez orada» deb o'chiq turadi |
| C14 | Yon panelda klaviatura bilan yurish | Keyingi tuzatish | Tuzatildi | test_tahlil: c14_yonPanelFokusKorinadi | 95b7b67 |  |
| C15 | F11, video, ovoz va masshtab | Keyingi tuzatish | Tuzatildi | test_tahlil: c15_f11AvvalgiHolat | fcce923, 78e8fd8 |  |
| C16 | Tor oynada uzun tugma va yozuvlar | Qulaylik va sifat | Tuzatildi | test_tahlil: c16_torPaneldaUzunTugmalar | 212c946 |  |
| D01 | Yuklama nomi va saqlash papkasi | Keyingi tuzatish | Tuzatildi | test_tahlil: d01_yuklamaNomiBand | 1c9b646 |  |
| D02 | Yuklamalar paneli tezligi | Keyingi tuzatish | Tuzatildi | test_tahlil: d01_yuklamaNomiBand (panel qismi) | 1c9b646 |  |
| D03 | Yuklama vaqtida oyna yopilishi | Keyingi tuzatish | Tuzatildi | test_tahlil: d03_yuklamaOynaYopilishi | 05d3862, 515cc38 |  |
| D04 | Varaqlarni uxlatish va uyg‘otish | Yadro sinovi o‘tdi | Tuzatildi | test_tahlil: d04_uxlatishHaqiqiyHolat; test_browser: varaqUxlaydiVaUygonadi | 7db0c86 | Kod o'zgarmadi, sinov qo'shildi |
| D05 | Grafika va avtomatik tezlashtirish | Keyingi tuzatish | Tuzatildi · PC | test_browser: videoKartaRejasi | 02a9aa0 | PC: haqiqiy video karta bilan |
| D06 | Tezlik va RAM ko‘rsatkichlari | Qulaylik va sifat | Tuzatildi | test_tahlil: d06_olchovNomlari | 282e2a2 | CI 1/10/30 varaq o'lchovi; haqiqiy kompyuter raqamlari boshqacha bo'ladi |
| E01 | Jonli kartadagi kasr sonlar | Birinchi navbat | Tuzatildi | test_tahlil: e01_jonliSonKasr | 9bc2e2a |  |
| E02 | Jonli tekshiruvni pauza qilish | Keyingi tuzatish | Tuzatildi | test_tahlil: e02_pauzadaNavbatToxtaydi | 9bc2e2a, 515cc38 |  |
| E03 | Karta tahriri va bildirishnoma | Keyingi tuzatish | Tuzatildi | test_tahlil: e03_jonliTahrirSaqlanmasa | 9bc2e2a |  |
| E04 | Sahifadan jonli qiymat tanlash | Keyingi tuzatish | Tuzatildi · PC | test_tahlil: e04_jonliYozuvVaBirlik | 1914ced | PC: haqiqiy saytlar bilan |
| F01 | Xotiraga kech kelgan matn va subtitr | Birinchi navbat | Tuzatildi | test_tahlil: f01_f03_xotira | 9bc2e2a |  |
| F02 | «Xotira tozalandi» xabarining aniqligi | Birinchi navbat | Tuzatildi | test_tahlil: f01_f03_xotira | 9bc2e2a |  |
| F03 | Sahifalarni saqlash muddati | Keyingi tuzatish | Tuzatildi | test_tahlil: f01_f03_xotira | 9bc2e2a |  |
| F04 | O‘qilgan joyga qaytish | Keyingi tuzatish | Tuzatildi | test_tahlil: f04_tiklashFaqatOshaYuklash | 8508fba |  |
| F05 | PDFni matnga aylantirish | Keyingi tuzatish | Tuzatildi | test_tahlil: f05_pdfFondaVaChegara | 9bc2e2a, 515cc38, 2026-12-18 | Jarayon foizi («PDF o'qilmoqda: 120 / 480 bet») va «Bekor qilish» qo'shildi |
| F06 | Xotirada qidirish va natijalar | Keyingi tuzatish | Tuzatildi | test_tahlil: f06_xotiraQidiruviFonda | e0c7ad2 |  |
| F07 | Ish guruhlari va ruxsatli saytlar | Keyingi tuzatish | Tuzatildi | test_tahlil: f07_ishGuruhiSonlari | db9af47 |  |
| G01 | «Faqat keraklisi» va sayt qoidalari | Keyingi tuzatish | Tuzatildi · PC | test_tahlil: g01_focusQoidalariNusxalarda, g01_mosBlokYoqHolati | d3a1d1c | Mahalliy sinov sahifalarida; haqiqiy saytlar PC'da |
| G02 | Focus uslubini qayta qo‘llash | Keyingi tuzatish | Tuzatildi | test_tahlil: g02_headAlmashsaUslubQaytadi | d3a1d1c |  |
| G03 | Sayt dizaynini saqlash | Birinchi navbat | Tuzatildi | test_tahlil: g03_saytQoidasiSaqlanmasa | 9bc2e2a |  |
| G04 | Sayt moslamalarini JSON orqali ko‘chirish | Keyingi tuzatish | Tuzatildi | test_tahlil: g04_importNatijasi | 9bc2e2a |  |
| G05 | Sayt muharriri va sahifa o‘zgarganda moslik | Keyingi tuzatish | Tuzatildi · PC | test_tahlil: g05_saytMuharririOxshashBloklar | c592915 | PC: haqiqiy saytlar bilan |
| H01 | Lug‘atga qo‘shish va sahifada belgilash | Keyingi tuzatish | Tuzatildi | test_tahlil: h01_lugatKattaVaUzunSahifa | c6f5d26 |  |
| H02 | So‘zlarni takrorlash natijasi | Keyingi tuzatish | Tuzatildi | test_tahlil: h02_takrorlashSaqlanmasa | 84bffa5 |  |
| H03 | Lug‘at CSV va asl apostrof | Keyingi tuzatish | Tuzatildi | test_tahlil: h03_lugatCsvAslApostrof | 84bffa5 |  |
| H04 | Lug‘at importi va zaxira eksporti | Keyingi tuzatish | Tuzatildi | test_tahlil: h04_zaxiraXavfsizYoziladi | 84bffa5 |  |
| H05 | Hududdan matn va formula olish | Keyingi tuzatish | Tuzatildi · PC | test_browser: hududdanFormula | 1d30e0c | PC: haqiqiy formulali saytlar |
| H06 | Jadvalni CSV va XLSX ga saqlash | Keyingi tuzatish | Tuzatildi | yadro: CSV/XLSX qoidalari | 84bffa5 |  |
| H07 | Rasmdagi matnni tanish | Keyingi tuzatish | Tuzatildi · PC | test_tahlil: h07_tanishTiliOldindan | 1d30e0c | PC: Windows matn tanish (OCR) tekshirilmagan |
| H08 | Rang tanlash va yuqori masshtab | Qulaylik va sifat | Tuzatildi · PC | test_tahlil: h08_rangKasrliMasshtab | a5ae553 | PC: 125–150% masshtab |
| I01 | Robin Kids qoidalari va vaqt hisobi | Yadro sinovi o‘tdi | Tuzatildi | test_kids: kunlikVaqt, tarixAlohida | 7db0c86 | Kod o'zgarmadi, sinov qo'shildi |
| I02 | Kids tarixining ko‘rinishi va hajmi | Keyingi tuzatish | Tuzatildi | test_tahlil: i02_kidsTarixiSoni | 1d30e0c |  |
| I03 | Kids bosh sahifasi va tushuntirishlar | Qulaylik va sifat | Tuzatildi · PC | test_kids: kichikOynaVaKattaShrift | 7174b94 | PC: Windows matn o'lchami bilan |
| J01 | Windows paketini sinovdan o‘tkazish | Birinchi navbat | Tuzatildi | CI: oyna sinovlari majburiy | 9bc2e2a |  |
| J02 | Baza ochilishi va versiyasini yangilash | Birinchi navbat | Tuzatildi | test_tahlil: j02_bazaOchilmasaOgohlantirish | 9bc2e2a | Baza sxemasi v5 |
| J03 | Tarix, kesh va cookie tozalash | Keyingi tuzatish | Tuzatildi | test_tahlil: j03_yoqYozuvMuvaffaqiyatEmas | 27b889d |  |
| J04 | Xato sahifasi, fayllar va qayta yuklash | Keyingi tuzatish | Tuzatildi · PC | test_tahlil: j04_httpKirishOynasi, j04_formaIkkiMartaYuborilmaydi | 19cf501 | PC: haqiqiy saytlar bilan |
| J05 | Texnik hujjat va amaldagi versiya | Qulaylik va sifat | Tuzatildi | test_tahlil: j05_yigishBelgisi | 0485adc, 3334c17 | Versiya 0.2.0, VERSIYA.txt paketda |
| J06 | Kod tuzilishi va xizmat ko‘rsatish | Qulaylik va sifat | Tuzatildi | test_tahlil: j06_ajratilganQismlar | 92cc8cf | Xatti-harakat o'zgarmadi |

## Sinovlarni ishga tushirish

- Windows: `tools\test.cmd`
- Faqat tahlil sinovlari: `ctest -R test_tahlil`

## Kompyuterda ko'rish kerak bo'lganlar

- Haqiqiy saytlar (Focus, sayt muharriri, jonli qiymat, kirish oynasi, formulalar).
- Video karta (D05): sahifa sekin aylansa, Sozlamalar → Ko'rinish → Video karta.
- 125% va 150% Windows masshtabi (dizaynlar, rang tanlash, Robin Kids).
- Windows matn tanish (H07).

