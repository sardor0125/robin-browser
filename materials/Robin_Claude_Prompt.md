# Robin Browser • Claude uchun asosiy topshiriq

Sen ushbu loyihaning C++ va Qt WebEngine bo‘yicha yetakchi dasturchisi, desktop interfeys dizayneri hamda sinov muhandisisan. Menga Windows 11 x64 da ishlaydigan **Robin Browser** yarat. Maqsadim — kundalik foydalanishga qulay, keyinchalik mustaqil mahsulot sifatida rivojlantira oladigan brauzer yaratish. Kodini o‘zim ham tushunib, o‘zgartira olishim kerak. Foydalanuvchi interfeysi, yo‘riqnoma va menga javoblaring sodda o‘zbek lotin yozuvida bo‘lsin.

**Brend Robin, dastur Robin Browser, bajariluvchi fayl Robin.exe.** Bosh g‘oya — internetni foydalanuvchi o‘zi boshqaradi. Bir bosishda chalg‘ituvchi tavsiyalarni yashirish, odatiy holatga qaytish va yopilgan varaqni tezda qaytarish mumkin bo‘lsin. Xarita, ovqat yetkazish yoki market kelajakda alohida Robin xizmatlari bo‘lishi mumkin. Hozir ular uchun bo‘sh tugmalar yaratma.

## 1. Ishni hozir boshla

1. Avval joriy papkani, mavjud kodni, dizaynni va o‘rnatilgan vositalarni tekshir. 5–8 satrda qaror va ish tartibini ayt. Shu javobning o‘zida fayllarni yozishga o‘t. Rejani tasdiqlatish uchun to‘xtama.
2. Papkaga yoza olsang, ishlaydigan loyihani o‘sha yerda yarat. Mavjud Robin loyihasi bo‘lsa, uning tuzilishini saqlab rivojlantir. Bo‘sh joyda yangi loyiha uchun `RobinBrowser/` papkasini ishlat. Berilgan asl materiallarni saqla. Mavjud o‘zgarishlarni saqla.
3. Faqat chatda ishlayotgan bo‘lsang, yuklab olinadigan kod arxivi yarat. Bunday imkon ham bo‘lmasa, fayl daraxti, har bir faylning yo‘li va to‘liq mazmunini ketma-ket ber. Har bir bosqich yakunida loyiha mustaqil yig‘ilsin. Kodni uch nuqta, psevdokod yoki «qolganini o‘zing yoz» bilan tashlab ketma.
4. Windows, Qt yoki grafik muhit mavjud bo‘lmasa ham yozish, portativ C++ yadrosini sinash va paketlash skriptlarini tayyorlash ishlarini bajar. Yig‘ish, ishga tushirish va ko‘z bilan tekshirish natijalarini alohida qayd et. Bajarilmagan ishni tayyor deb ko‘rsatma.
5. Bu to‘liq mahsulot topshirig‘i. Avval A bosqichini ishlaydigan holatga yetkaz, keyin B va C ga o‘t. Imkon bo‘lsa barchasini ketma-ket davom ettir. Haqiqiy limitga yetsang, ishlaydigan holatni saqla, qolganini `STATUS.md`ga yoz va keyingi aniq qadamni ko‘rsat. Uni keyingi ish boshlanishida o‘qi.

## 2. Biriktirilgan materiallar

| Fayl | Vazifasi |
|---|---|
| `design/Robin_UI.png` | Asosiy vizual namuna. Panel, fon, joylashuv va uslubni shundan ol. |
| `assets/Robin.png` | Shaffof qush belgisi. Nisbatini, rangini va qanot orasidagi kursorni saqla. |
| `assets/Robin.ico` | Windows oynasi, vazifalar paneli va EXE resursi. |
| `assets/Robin_Wallpaper.png` | Yangi varaqdagi yozuvsiz fon. |
| `reference/main.cpp` | C++ da yozilgan boshlang‘ich tarix algoritmi. Undagi ro‘yxat va iterator mantiqini real navigatsiyaga moslashtir. |
| `reference/Brauzer_goyalari.md` | Loyiha maqsadi va keyingi funksiyalar. |
| `tests/HistoryCases.json` | Tarix modelining oltita avtomatik sinovi uchun buyruqlar va kutilgan natijalar. |

ZIP ichida umumiy papka bo‘lishi mumkin. Fayllarni nomidan ham top. Talablar farq qilsa, shu asosiy topshiriqni ustun qo‘y. Ilovalar kelmagan bo‘lsa, quyidagi batafsil talablar bilan davom et. Rasmlar yo‘q bo‘lsa, mahalliy zaxira ko‘rinishini yarat va keyin ularni qayerga qo‘yishni aniq yoz. Mavjud bo‘lmagan rasmga qattiq bog‘lanib buildni buzma. Maketni oynaga fon qilib, ustiga ko‘rinmas tugmalar qo‘yish qat’iyan mumkin emas. Matn, ikonka, menyu va kontent haqiqiy boshqaruv elementlari bo‘lsin.

## 3. Texnologiya va tuzilish

- Asosiy til **C++20**. Windows 11 x64, Qt 6.8 yoki undan yangi, xavfsizlik tuzatishlari bor barqaror Qt 6 to‘plami, unga mos **MSVC 2022 x64**, CMake va Qt Creator. Aynan o‘rnatilgan versiyaga mos APIlardan foydalan. Qt WebEngine uchun Windows’da MSVC kitini tanla. Foydalanuvchidan Chromium’ni manbadan yig‘ishni talab qilma.
- Desktop qobig‘i Qt Widgets, sahifalar Qt WebEngine Widgets va Chromium orqali ishlasin. QWebEngineView ochiq internet saytlarini yuklasin. Ichki yangi varaqni Qt widgetlari bilan qurish ma’qul. HTML/CSS/JS faqat zarur sahifa funksiyalari, ichki kontent va sinovlar uchun. Electron, React maketi, Python GUI yoki iframe bilan desktop brauzerni almashtirma.
- Qt Core, Gui, Widgets, WebEngineCore, WebEngineWidgets, Sql, kerak bo‘lsa Svg, Network, LinguistTools. Test uchun Qt Test va CTest. SQLite uchun QSQLITE. Qaysi modul ishlatilsa, CMake unga tegishli targetni ulasin. AUTOMOC, resurslar, UTF-8, versiya va Windows .rc ikonkasini sozla.
- Mas’uliyatlarni ajrat. `HistoryModel` sof standart C++, `NavigationController` navigatsiya voqealari, `BrowserTab` sahifa holati, `BrowserWindow` oyna, `ProfileManager` profillar, `Storage` saqlash, `FocusController` filtrlar, `Theme` uslub. Bitta ulkan main.cpp yaratma. Qt egalik qoidalari, RAII va asinxron ishlar uchun xavfsiz obyekt umrini ta’minla.
- WebEngine o‘rnatilmagan kompyuterda ham tarix yadrosi mustaqil sinalsin. Masalan, `-DROBIN_BUILD_GUI=OFF` bo‘lganda CMake Qt qidirmasin. Asl konsol kodining main funksiyasini GUI targetiga qo‘shma.
- Navigatsiya, profil, ruxsat va yuklamalar boshqaruvini Qt’ning mavjud mexanizmlari bilan bog‘la. Pulli API, akkaunt, AI yoki tashqi server A va B bosqichlari uchun shart bo‘lmasin.

## 4. A bosqichi • Interfeys va birinchi taassurot

Maqsad — kundalik ishda tez tushuniladigan, o‘z vizual xarakteriga ega Robin. Ochiq sahifaga katta joy ajrat. Yangi foydalanuvchi manzil yozishni, varaq ochishni va «Faqat keraklisi»ni bir qarashda topsin. Raqobatchi mahsulotlarning tayyor ko‘rinishini ko‘chirma. Odam tez-tez bajaradigan ishlar uchun bosishlar sonini kamaytir. Ochiq saytni topish, ishga qaytish va keraksiz tavsiyalarni yashirishni sinovdan o‘tkaz.

### Oyna

- Asosiy kompozitsiya 1440 × 900 mantiqiy pikselda. 1366 × 768, 1024 × 640 va undan tor oynalarda ham moslashsin. 100%, 125%, 150% va 200% ekran masshtabida tekshir. Qattiq x,y koordinatalari o‘rniga layout, stretch, size policy va mantiqiy o‘lchovlar ishlat.
- Chapda taxminan 224–248 px kenglikdagi yig‘iladigan tik panel. Yuqorida kichik Robin belgisi, yozuv va panelni yig‘ish tugmasi. So‘ng «+ Yangi varaq», uning ostida aylantiriladigan varaqlar ro‘yxati. Pastki qismda Tarix, Xatcho‘plar, Yuklamalar va Sozlamalar. Panel 52–60 px gacha yig‘ilganda ikonkalarda tushuntiruvchi matn bo‘lsin. Tanlov qayta ochilganda saqlansin.
- Faol varaqda kobalt rangli sirt, ingichka belgi, favicon, nom va yopish tugmasi. Ovoz, yuklanish va mahkamlangan holatlar uchun tushunarli belgilar. 25 ta varaq bo‘lsa ham pastki menyu ko‘rinib tursin. Torayganda uzun sarlavha oxirini qisqartir, ustiga borganda to‘liq nomini chiqar. Maketdagi ochiq saytlar faqat misol. Birinchi ishga tushishda bitta yangi varaq ochilsin.
- Kontent tepasida **bitta** ixcham 52–60 px asboblar qatori. Tartib — orqaga, oldinga, yangilash yoki to‘xtatish, sayt ma’lumoti, keng manzil satri, xatcho‘p yulduzi, «Faqat keraklisi», qo‘shimcha menyu, Windows oyna boshqaruvi. Tor oynada ikkilamchi amallar menyuga o‘tsin. Filtr ikonkasiga bir bosishda yetib borilsin. Manzil satri doim o‘qilsin.
- Windows Snap, Alt+F4, oynani chetidan tortish, ikki marta bosib kattalashtirish, ko‘chirish va klaviatura boshqaruvi saqlansin. Maxsus sarlavha paneli buni buzsa, tizim ramkasiga qayt. Ikkita minimize/maximize/close to‘plami chiqmasin.
- Sahifa qidiruvi, tarix, xatcho‘p, yuklama va sozlamalar uchun bir xil dizayndagi yon panel yoki ichki sahifalar. Bir vaqtning o‘zida bitta yordamchi panel ochilsin. Esc bilan yopilsin. Tor oynada kontent ezilib ketmasin.

### Robin’ga xos uchta tezkor amal

- **Varaqni topish.** Ctrl+K ochilganda joriy ishni to‘xtatmaydigan ixcham qidiruv oynasi chiqsin. Avval mos ochiq varaqlar, so‘ng xatcho‘plar va amallar. Sayt allaqachon ochiq bo‘lsa, nomini yozib Enter bosish bilan o‘sha varaqqa o‘t. Yuqoriga va pastga tugmalari natijani tanlaydi. Esc oldingi fokusni qaytaradi.
- **Bir bosishda diqqatni jamlash.** «Faqat keraklisi» tugmasi sayt yonida turadi. Yoqilganda kontent qayta yuklanmasin. Faol ko‘rinishdagi yozuv va ikonka tugmaning holatini aniq bildirsin. Asliga qaytish ham bir bosishda bajarilsin.
- **Ishga qaytish.** Sessiyani saqlash yoqilgan bo‘lsa, yangi varaqda oxirgi ish guruhini tiklash uchun bitta ixcham satr chiqar. Masalan, «Dizayn · 4 ta varaq» va «Davom etish». Haqiqiy ma’lumot bo‘lmasa joy band qilma. Maxfiy sessiyadan hech narsa chiqmasin. Tiklashda avval faol varaq yuklansin.

### Yangi varaq

- Qoramtir ko‘k fonda pastdan o‘tgan kobalt qanot va ingichka marjonrang nur. Faqat `Robin_Wallpaper.png` fon sifatida tomonlar nisbati saqlanib, maydonni to‘ldirsin. Kerak bo‘lsa chekkalarini markazdan kes. Cho‘zma va rasmni takrorlama. Yorug‘ mavzu uchun yumshoq och gradient yoki alohida och fon yarat.
- Ko‘zga birinchi ko‘rinadigan guruhni kontent maydonining o‘rtasidan sal yuqoriga joylashtir. Qush belgisi va «Robin» so‘z belgisi, tagida eni 560–720 px gacha moslashuvchi 52–60 px baland qidiruv satri. Ichida lupa, «Qidiruv yoki manzil kiriting» va Ctrl+L ishorasi. Ikkala qidiruv maydoni bitta URL/qidiruv mantiqidan foydalansin. Fokusni o‘g‘irlab, kiritilgan matnni yo‘qotma.
- Tezkor havolalar bir ixcham qatorda — Google, YouTube, GitHub, Wikipedia, «Qo‘shish». Mahalliy ikonka yoki harfli zaxira belgisi. Foydalanuvchi qo‘shishi, tahrirlashi, tartiblashi va olib tashlashi mumkin. Past o‘ngda fon va yorliqlarni sozlash. Keraksiz soat, statistika, reklama, buyruq matni yoki ulkan banner qo‘shma.

### Rang, harakat va foydalanish qulayligi

| Element | Qorong‘i mavzu | Yorug‘ mavzu |
|---|---|---|
| Asosiy sirt | #0B0E16 | #F6F8FC |
| Ikkinchi sirt | #171D2C | #FFFFFF |
| Asosiy matn | #F4F7FF | #14223A |
| Yordamchi matn | #AAB5CB | #52627A |
| Urg‘u | #669EFF | #1754D1 |
| Chegara | #30394C | #D8E0ED |

- Robin logotipidagi iliq qizil-to‘q sariqni kichik urg‘u sifatida ishlat. Tugma matni fon bilan kontrastli bo‘lsin. Oddiy matn uchun kontrast nisbati kamida 4.5:1 bo‘lsin. Har bir ikonka tugmasiga tushunarli accessibleName va qisqa yordam matni ber. Tab va Shift+Tab orqali mantiqiy fokus tartibini ta’minla. Tizim, yorug‘ va qorong‘i mavzularni qo‘llab-quvvatla. Saytning ranglarini ruxsatsiz almashtirma.
- Segoe UI Variable yoki Segoe UI, asosiy matn 14–16 px. 4/8 px oraliq tizimi, 10–14 px yumaloqlik, 18–20 px bir xil uslubdagi vektor ikonkalari, bosish sohasi kamida 32 × 32 px. Emojilarni ishchi ikonka sifatida ishlatma. Matnlarda o‘ va g‘ belgilarini tekshir.
- Hover, bosilgan, klaviatura fokusi, faol, o‘chirilgan, yuklanayotgan, bo‘sh va xato holatlarini alohida chiz. 120–180 ms yengil o‘tishlar, harakatni kamaytirish rejimi. Xiralashtirish effektlari ishlamasa silliq shaffof bo‘lmagan sirtga qayt. QSS qo‘llamaydigan CSS effektlarini yozma. Kerak joyda QPainter va Qt animatsiyalaridan foydalan.
- O‘ziga xos detal — vaqtinchalik ingichka yuklanish chizig‘i Robin qanoti rangida harakatlanadi. «Faqat keraklisi» yoqilganda filtr tugmasi rang va belgi bilan o‘zgaradi. «Asliga qaytarish» amali darhol ko‘rinadi. Qisqa tasdiq xabarlari foydalanuvchining ishiga xalal bermasin.
- Haqiqiy qurilgan oynani ko‘rish mumkin bo‘lsa, birinchi renderdan so‘ng maket bilan taqqosla, kamida bitta tuzatish va qayta tekshirish bosqichidan o‘tkaz. Matn kesilishi, kontrast, notekis ikonka, fokus yo‘qolishi va ortiqcha bo‘shliqni tekshir.

## 5. A bosqichi • C++ da har bir varaqning navigatsiya tarixi

Tarix modelini interfeysdan ajrat. Ikki tomonlama bog‘langan ro‘yxat va iterator real navigatsiyani boshqarsin. `HistoryModel.h` va `HistoryModel.cpp` ichida iterator qachon siljishini, chegaralar qanday tekshirilishini va oldinga yo‘l qachon o‘chishini qisqa o‘zbekcha izohlar bilan tushuntir. Kodga qarab har bir qadamni kuzatish oson bo‘lsin.

- Har bir varaq o‘zining `std::list<Entry> sahifalar` ro‘yxati va `std::list<Entry>::iterator joriy` iteratoriga ega. Entry uchun URL, sarlavha va takroriy manzillarni ham farqlovchi ID yetarli. Bo‘sh ro‘yxatda `joriy == sahifalar.end()`. Ichki yangi varaq tarixga sun’iy tashrif qo‘shmasin.
- `ochish(url)` muvaffaqiyatli yangi navigatsiya uchun ishlaydi. Avval bo‘shlikni tekshir. Joriy sahifadan keyingi yozuvlarni `erase(std::next(joriy), sahifalar.end())` bilan kes. Yangi yozuvni `push_back` bilan qo‘shib, iteratorni `std::prev(sahifalar.end())`ga o‘tkaz.
- `orqaga()` va `oldinga()` chegarada false qaytarsin. Mumkin bo‘lsa mos ravishda `--joriy` yoki `++joriy` ishlasin. `end()`ga qiymat kabi murojaat qilma. `hozir()`, `tarix()`, `canBack()`, `canForward()` ham bo‘lsin. Mazkur nomlarni tarjima qilsang, READMEda asl metod bilan mosligini ko‘rsat.
- Saqlanayotgan iterator egasi bilan birga yashasin. Nusxalash va ko‘chirishda boshqa ro‘yxatni ko‘rsatuvchi iterator qolmasin. Keraksiz copy/move’ni taqiqlash mumkin. Har bosishda indeks topish uchun butun listni aylanma.
- Qt tarixini real sahifa holatini tiklash uchun yordamchi sifatida ishlatish mumkin. Qaysi yozuvga o‘tish va tugmalar faolligini mening modelim belgilaydi. Qt tarixi bilan bog‘lanish zarur bo‘lsa, mos yozuvni identifikator yoki tarix pozitsiyasi bilan aniqlab, xavfsiz ravishda o‘t. URL bir xil bo‘lishi ikki yozuv bir xil degani emas. Oddiy Back/Forward amali uchun modelga yangi yozuv qo‘shma.
- Barcha kirish yo‘llari bitta kontrollerdan o‘tsin. Manzil satri, havola, tezkor yorliq, sichqonchaning yon tugmalari, menyu va klaviatura bir xil natija bersin. Yangi navigatsiya, orqaga, oldinga, yangilash va tiklashni farqla. Asosiy freymdagi tasdiqlangan navigatsiyani atigi bir marta qayd et. Redirect zanjiri yakuniy manzil bilan bir yozuv bo‘lsin. URL signali har kelganda ro‘yxatga qo‘shma.
- Yuklash xatosi, bekor qilish, iframe, yangi yuklama yoki eskirgan asinxron javob tarix va oldinga yo‘lni buzmasin. Kutilayotgan o‘tish uchun holat saqla, kerak bo‘lsa qaytar. Bir xil hujjat ichidagi navigatsiya va SPA tarixini qanday boshqarishingni sinov bilan tushuntir. POST so‘rovini o‘zboshimchalik bilan qayta yuborma.
- **Uch xil tarixni ajrat**. Har varaqning Back/Forward ro‘yxati, barcha odatiy tashriflarning SQLite jurnali va foydalanuvchi alohida yoqadigan kontent xotirasi. Orqaga qaytib yangi sahifa ochilganda faqat faol varaqning oldinga yo‘li kesiladi.
- «Orqaga» va «Oldinga» tugmalarida uzoq bosish yoki o‘ng tugma orqali yaqin sahifalar ro‘yxatini och. Sarlavha va domenni ko‘rsat. Tanlangan yozuvga o‘tishda manzili takrorlangan sahifalarni ID orqali farqla. Texnik atamalarni faqat kod izohlarida ishlat.
- Iterator bilan bir qadam O(1), ro‘yxat oxiriga qo‘shish O(1), k ta keyingi yozuvni o‘chirish O(k), n ta elementni ko‘rsatish O(n) bo‘lsin. Bu xarajatlar ro‘yxat amallariga tegishli. URL matnidan nusxa olish, tarmoq, SQL va chizish xarajatlari alohida.

## 6. A bosqichi • Kundalik brauzer

- Haqiqiy HTTP/HTTPS sahifa, havola, qayta yuklash, yuklashni to‘xtatish, scroll, brauzer ichida topish va zoom. Internet, DNS yoki sertifikat xatosida tushunarli holat va «Qayta urinish». Yaroqli HTTPS aloqani noto‘g‘ri talqin qilib «sayt xavfsiz» degan kafolat berma.
- Matnli so‘rovni tanlangan qidiruv tizimiga UTF-8 bo‘yicha to‘g‘ri kodla. Masalan, `C++ ro‘yxat & iterator` so‘rovida belgilar yo‘qolmasin. Aniq domen uchun HTTPS, localhost va portga mos holat, to‘liq URL va oddiy matnni ajrat. Qidiruvni Enter bilan yubor. Tashrif uchun manzilni taxmin qilishda maxfiy ichki manzillarni qidiruv tizimiga yuborma. Odatiy takliflar ochiq varaqlar, tarix va xatcho‘plardan mahalliy olinsin. Tashqi serverga har bir bosilgan harfni yuborma.
- Varaq yaratish, tanlash, yopish, ko‘chirish, mahkamlash, dublikat, ovozni o‘chirish, boshqa varaqlarni yopish, yopilgan oddiy varaqni qaytarish. Oxirgi varaq yopilsa yangi bo‘sh varaq qolsin. O‘rta tugma va Ctrl+Click havolani alohida varaqda ochsin. O‘z-o‘zidan ochiladigan oynalarni boshqar.
- Xatcho‘pga qo‘shish, papka, tahrirlash, o‘chirish, qidirish. Tarixni sana va matn bo‘yicha topish, bittasini yoki davrni tozalash. Varaqlarni nomlangan guruhga birlashtirish, guruhni yig‘ish, qayta ochish va nomini o‘zgartirish. Ixtiyoriy oxirgi sessiyani tiklash, fon varaqlarini talabga ko‘ra yuklash. Ctrl+K orqali amallar, ochiq varaqlar va xatcho‘plarni klaviaturada tez topish.
- Yuklab olish joyi, progress, bekor qilish, xato, tugallanish va papkani ochish. Faqat dvigatel ruxsat berganida pauza va davom ettirishni yoq. Yuklangan faylni avtomatik ishga tushirma. PDF uchun ichki ko‘ruvchi va yuklab olish varianti.
- Sozlamalar — qidiruv tizimi, boshlanish holati, mavzu, kattalashtirish, til, ruxsatlar, yuklash papkasi va ma’lumotlarni tozalash. O‘zbekcha asosiy til. Qt tarjima mexanizmi orqali ruscha va inglizcha matnlar uchun ham tayyorla. Tarjimasi tayyor bo‘lmagan tilni ishlayotgandek ko‘rsatma.
- Klaviatura. Ctrl+T/W/Shift+T varaq amallari, Ctrl+Tab va Ctrl+Shift+Tab almashish, Ctrl+N va Ctrl+Shift+N yangi va maxfiy oyna, Ctrl+L manzil, Alt+Left/Right tarix, Ctrl+R yangilash, Esc to‘xtatish yoki panelni yopish, Ctrl+D/H/J/F xatcho‘p, tarix, yuklama va qidiruv, Ctrl++/−/0 masshtab, F11 to‘liq ekran. Bular veb-kontent fokusda turganda ham sinalsin.

## 7. A bosqichi • «Faqat keraklisi»

Bu birinchi versiyaning ko‘rsatiladigan farqi bo‘lsin. Bir marta bosilganda joriy sahifa joyidan siljimasdan keraksiz bloklar yashirilsin, yana bosilganda avvalgi ko‘rinish qaytsin. Asosiy kontent, qidiruv, subtitr, foydalanish tugmalari, sayt ogohlantirishlari va kirish formalarini saqla.

1. Qo‘llab-quvvatlanadigan saytlar uchun alohida qoidalar yarat. YouTube’da tavsiyalar, Shorts va avtomatik ijro bo‘yicha alohida sozlamalar qo‘sh. Foydalanuvchi ochgan videoni, boshqaruv tugmalarini va subtitrni saqla. Sayt tuzilishi o‘zgarganda asosiy kontent yo‘qolib qolmasin. Haqiqiy sahifada sinovdan o‘tgan imkoniyatlar va cheklovlarni aniq yoz.
2. Domen bo‘yicha yoqish, o‘chirish va «Asliga qaytarish»ni yarat. Umumiy standartni sozlamalardan tanlash mumkin. Qoida topilmasa, «Bu sahifa uchun qoida yo‘q» deb ko‘rsat. Soxta bloklash statistikasi bo‘lmasin.
3. Qt WebEngine ichida izolyatsiyalangan skript muhiti va qaytariladigan uslub qoidalaridan foydalan. Sahifa elementlarini o‘chirib yuborma. Dinamik tarkibda keraksiz qayta skanerlashni chekla. Filtr o‘chganda qo‘shilgan uslub, kuzatuvchi va hodisa tinglovchilarini tozala. Holatni qo‘llashda forma va ijro vaqtini saqla.
4. B bosqichida vizual tahrirlashni qo‘sh. Oddiy elementni tanlash, oldindan ko‘rish, yashirish, rangini o‘zgartirish, tanlangan blokni ajratish, bekor qilish va sayt bo‘yicha tiklash. Qoidalar faqat shu foydalanuvchining lokal ko‘rinishiga tegishli. Login, maxfiy maydon, rozilik, to‘lov, ruxsat yoki xavfsizlik oynasiga tatbiq qilma. Pulli kirish cheklovlarini chetlab o‘tma.

## 8. Maxfiylik va ishonchlilik • A bosqichidan boshlab

- Oddiy profil nomlangan va saqlanadigan bo‘lsin. Maxfiy oyna uchun alohida off-the-record QWebEngineProfile yarat. Profil umrini unga tegishli sahifalardan uzoqroq saqla. Maxfiy oyna aniq ajralib tursin. Uning tashriflari, qidiruvlari, yopilgan varaqlari, kontent xotirasi va sessiyasini doimiy bazaga yozma. Yuklangan fayllar diskda qolishini va bu rejim IP manzilni yashirmasligini tushuntir.
- Sertifikat xatolarini avtomatik qabul qilma. Chromium sandbox, veb xavfsizligi va jarayon izolyatsiyasini o‘chirma. Kamera, mikrofon, geolokatsiya, bildirishnoma, ekran ulashish va tashqi ilova ochishga sayt manzili ko‘rsatilgan aniq ruxsat so‘rovi kerak. Noaniq holatda ruxsat bermaslikni tanla.
- Manzil satrida haqiqiy domen ko‘rinsin. Xavfli sxema va noto‘g‘ri URLni tekshir. Internetdan kelgan kodga fayl tizimi, SQL va mahalliy boshqaruv huquqini berma. Ilovaning ichki resurslarini oddiy internet sahifalaridan ajrat. Tashqi sahifa matnini ishonchsiz ma’lumot deb qabul qil.
- SQLite bazasi QStandardPaths orqali foydalanuvchiga tegishli katalogda, parametrli so‘rovlar va versiyalangan migratsiyalar bilan ishlasin. Og‘ir qidiruv, disk va tarmoq ishlari interfeysni qotirmasin. Parol yoki tokenni ochiq faylga yozma. Telemetriya, tashqi AI, sinxronlash va ma’lumot almashishni o‘zboshimchalik bilan yoqma. Haqiqiy akkauntlarim va boshqa brauzer profillarimda test o‘tkazma.

## 9. B bosqichi • Shaxsiy Robin

Quyidagilarni A bosqichi barqaror ishlagach modulma-modul kirit. Har bir modulda haqiqiy foydalanuvchi amali, natija, xato holati va test bo‘lsin.

- **Brauzer xotirasi.** Foydalanuvchi yoqqandagina o‘zi ruxsat bergan matnli sahifalardan kerakli parchalarni qurilmada indeksla. Sayt nomini eslamasa ham «interfeys ranglari» deb qidirib, mos xatboshiga o‘ta olsin. PDF beti, mavjud va ruxsat etilgan subtitr bo‘yicha video daqiqasi, oxirgi o‘qilgan joy va ish guruhini tiklashni ketma-ket qo‘sh. Matn o‘zgargan bo‘lsa eski joy topilmaganini bildir. Maxfiy saytlar, forma qiymatlari, parol va tokenlar indekslanmasin. Saqlash muddati, hajm chegarasi va to‘liq o‘chirish boshqaruvi bo‘lsin.
- **Jonli bosh sahifa.** «Bosh sahifaga qo‘shish» orqali ruxsatli sahifadagi jadval, matn yoki narxni tanlash, manbasini ko‘rish, yangilanish vaqti, oldingi qiymat bilan farq va ixtiyoriy lokal bildirishnomalar. Masalan, poyezdning jo‘nash vaqti o‘zgarsa yoki narx foydalanuvchi belgilagan chegaradan tushsa, unga xabar ber. Foydalanuvchi roziligi, server cheklovlari va oqilona tekshiruv intervaliga rioya qil. Ma’lumot olinmasa, eski qiymatni yangi deb ko‘rsatma.
- **Saytni moslash.** Edit rejimida xavfsiz kontent bloklarini joylashtirish va shablonlarni lokal saqlash. Eksport/import uchun faqat cheklangan deklarativ sozlamalar, versiya, tekshiruv va oldindan ko‘rish bo‘lsin. Begona skriptni ishga tushirma.
- **Tildan mustaqil o‘qish.** Belgilangan matn tarjimasi, ikki tildagi subtitrlar, foydalanuvchi darajasiga mos so‘z izohi va shaxsiy lug‘at. Xizmat yoki model talab qiladigan amallarni alohida va rozilik bilan yoq.
- **Alt+C.** Ruxsat etilgan sahifa hududini foydalanuvchi o‘zi belgilaganda lokal matn tanish, kodning qatorlarini saqlash, rangni HEX/RGB ko‘rinishida olish. Keyin formula uchun LaTeX va jadval uchun CSV/Excel eksportini qo‘sh. Xatoni tahrirlash, nusxalash va bekor qilish bo‘lsin. Kirish cheklovlarini saqla va maxfiy maydonlardan ma’lumot olma.
- **Tejamkorlik.** Foydalanuvchi roziligi bilan uzoq vaqt ishlatilmagan varaqlarni uyquga o‘tkaz. Ovoz, faol qo‘ng‘iroq, yuklama yoki saqlanmagan tahrir bor varaqlarni asra. Qayta ochishda holat buzilmasligini tekshir. Ishga tushish va xotira sarfini butun jarayonlar guruhi bo‘yicha o‘lcha. Dalilsiz «eng tez brauzer» kabi da’volardan foydalanma.

## 10. C bosqichi • «Birga» va ommaviy versiya

- Dastlab faqat mahalliy sinov serveri orqali ikkita alohida mijozni ulaydigan «bitta sahifa, ikkita kursor» rejimini yarat. Taklif muddati cheklangan bo‘lsin. Kirish va ulashish har ikki tomonning roziligi bilan boshlansin. Mehmon kursor bilan ko‘rsatadi, tugmani sahifa egasi bosadi. «Ulashishni to‘xtatish» doim ko‘rinsin. Ikki brauzer o‘lchami farq qilganda nishonni barqaror element identifikatori va nisbiy koordinata bilan top.
- Faqat tanlangan sahifa doirasidagi ruxsatli belgilarni uzat. Kompyuterni masofadan boshqarish, forma matni, cookie, token, butun tarix yoki ekran tasvirini uzatish bo‘lmasin. Qadamlarni rozilik bilan yozib, muallif ko‘rib chiqqach «Sozlamalar → Ko‘rinish → Mavzu» kabi yo‘riqnomani mustaqil takrorlash mumkin bo‘lsin. Keyingi imkoniyatlar — izoh, ruxsatli video vaqtini moslash, ovozli aloqa va mehmonning oddiy brauzerdan qo‘shilishi. Haqiqiy ulanmagan ishtirokchini jonli deb ko‘rsatma.
- Ommaviy tarqatish uchun Qt va Chromium xavfsizlik yangilanishlari, litsenziya va uchinchi tomon bildirishnomalari, imzolangan yangilanish, sozlamalar sinxronizatsiyasi va ixtiyoriy Robin ID bo‘yicha alohida ish ro‘yxati tuz. Ruxsatsiz serverga joylama, akkaunt ochma, kalit yoki haqiqiy xabar yuborma.

## 11. Sinov va qabul mezonlari

1. `tests/HistoryCases.json` dagi oltita holatning har biri uchun bo‘sh modeldan boshla. Buyruqlardagi xom manzillarni o‘zgartirma. `currentIndex` noldan boshlanadi. Bo‘sh holatda indeks va URL qiymati null. `moves` faqat orqaga va oldinga buyruqlarining natijalarini tartib bilan saqlaydi. Barcha kutilgan qiymatlarni tekshir. JSON o‘qish uchun yangi bog‘liqlik shart emas. Oltita holatni C++ test jadvaliga ko‘chirish mumkin. Fayl topilmasa, bo‘sh tarix, bitta element, chap chegara, o‘ng chegara, bitta va ikkita kelgusi yozuvni kesishni tekshir. Takroriy URL, yangilash, bekor qilingan va xatoli yuklash, redirect, varaqlar mustaqilligi va iterator umri bo‘yicha qo‘shimcha testlar yoz.
2. Navigatsiya va filtr uchun avtomatik integratsiya testlarini asosiy ilovadan ajrat. Vaqtinchalik lokal test sahifalarini testning o‘zida yarat. A → B → C ochib, B ga qayt va D ni och. Faol varaq tarixi A ↔ B ↔ D, «Oldinga» nofaol bo‘lsin. Umumiy tashriflar jurnalida C qolsin. Ikkinchi varaq o‘zgarmasin. «Faqat keraklisi»ni ikki marta yoqib-o‘chir. Asl holatga qaytarishda barcha yashirilgan bloklar tiklansin. Asosiy matn, havola, tanlov va o‘qish joyi saqlansin. Sinov sahifalari va test boshqaruvlari foydalanuvchi interfeysiga yoki Release paketiga kirmasin.
3. Sinov uchun vaqtinchalik profilda qayta ishga tushirish, xatcho‘p va mavzu saqlanishi, maxfiy sessiya yozilmasligi, yuklashni bekor qilish, klaviatura, xatolik oynasi va 25 varaq holatini tekshir. Tarmoq talab qiladigan sinovlarni oflayn CTest’dan ajrat. Internet bo‘lsa ochiq HTTPS saytlarida ham tekshir.
4. Barcha ko‘rinadigan tugmalarni bosib tekshir. Har birida ishlaydigan amal yoki sababini tushuntiruvchi o‘chirilgan holat bo‘lsin. Rejadagi modullar uchun bosilganda hech narsa qilmaydigan menyu yaratma.
5. Oyna ochilsa, yangi varaq, oddiy sayt, «Faqat keraklisi» oldin va keyin, tarix paneli hamda yorug‘ mavzuning haqiqiy skrinshotlarini saqla. Dizayn rasmini ishlayotgan dastur skrinshoti sifatida ishlatma. Har sinovga «O‘tdi», «Xato» yoki «Sinab bo‘lmadi» holatini va qisqa dalilni yoz.

## 12. Menga topshiriladigan natija

- To‘liq CMake loyihasi, resurslar, testlar va `README_UZ.md`. Men Windows’da kompyuterimni noldan sozlayotgandek tushuntir. Visual Studio Build Tools’dagi Desktop development with C++, Windows SDK, Qt Maintenance Tool’dagi mos MSVC x64 to‘plami, WebEngine, CMake, Qt Creator’da kit tanlash, Debug va Release ishga tushirishni yoz. Qaysi papkada qaysi buyruq bajarilishi aniq bo‘lsin.
- `build.ps1`, `test.ps1`, `package.ps1`. Qt yo‘lini parametr yoki muhitdan ol. Bo‘sh joyli yo‘llar, topilmagan modul va build xatosini tushunarli ko‘rsat. Windows’da to‘g‘ri kitning `windeployqt` vositasi bilan Release paketini tayyorla. `Robin.exe`, `QtWebEngineProcess.exe`, platforma va SQLite plaginlari, zarur DLL, WebEngine resurslari, tarjimalar va runtime bog‘liqliklarini tekshir. Qt o‘rnatilmagan toza Windows muhitida tekshirish yo‘lini yoz.
- `Robin-Source.zip` ichida kompilyatsiya uchun barcha kerakli fayllar bo‘lsin. Windows yig‘ilishi muvaffaqiyatli bo‘lsagina `Robin-Windows-x64.zip` tayyorla. Parollar, foydalanuvchi profili, build keshi va sirli kalitlarni qo‘shma.
- `STATUS.md`da ishlayotgan, qisman ishlayotgan va qolgan qismlarni, aniq muhitni, bajarilgan buyruqlarni va natijalarni ko‘rsat. Xatoni ko‘rsang, avval o‘zing tuzatib qayta tekshir. Yakunda menga eng qisqa ishga tushirish yo‘li, fayllar, sinovlar va mavjud cheklovlarni o‘zbekcha yetkaz.

### Ish paytida tekshiriladigan rasmiy hujjatlar

O‘rnatilgan Qt versiyasiga mos rasmiy hujjatlarni tanla. Quyidagi sahifalar boshlash uchun.

- [Qt WebEngine bilan oddiy brauzer namunasi](https://doc.qt.io/qt-6/qtwebengine-webenginewidgets-simplebrowser-example.html)
- [Platforma talablari](https://doc.qt.io/qt-6/qtwebengine-platform-notes.html)
- [QWebEnginePage](https://doc.qt.io/qt-6/qwebenginepage.html) va [QWebEngineHistory](https://doc.qt.io/qt-6/qwebenginehistory.html)
- [QWebEngineProfile](https://doc.qt.io/qt-6/qwebengineprofile.html) va [QWebEngineScript](https://doc.qt.io/qt-6/qwebenginescript.html)
- [Windows uchun tarqatish](https://doc.qt.io/qt-6/windows-deployment.html) va [WebEngine paketlash](https://doc.qt.io/qt-6/qtwebengine-deploying.html)

**Hozir muhitni tekshir va A bosqichidan boshla.** Dastlab Robin dizaynidagi ishlaydigan oynada haqiqiy sayt ochishni, tarix modelini va «Faqat keraklisi» tugmasini birlashtir. Keyin qolgan talablarni izchil yakunla.
