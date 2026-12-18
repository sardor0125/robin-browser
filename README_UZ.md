# Robin Browser — o‘rnatish va ishga tushirish (Windows 11)

Robin — C++20 va Qt 6 WebEngine asosidagi brauzer. Hozir A va B bosqichlari, Robin Kids va 5 ta dizayn tayyor: haqiqiy saytlarni ochish, varaqlar, tarix, Robin Focus, Lug'at, panellar va sinovlar.

Bu fayl Robin’ni manba koddan o‘zingiz yig‘ish uchun. Tayyor dasturni yuklab olish uchun asosiy [README.md](README.md) dagi «Yuklab olish» bo‘limiga qarang. Installer yo‘q.

Har bir talab bo‘yicha holat va dalillar: [STATUS.md](STATUS.md).

---

## 0. Eng qisqa yo‘l

Kompyuter allaqachon sozlangan bo‘lsa (1-bo‘lim): papkadagi **`ishga_tushir.cmd`** ni ikki marta bosing.

U Qt va Visual Studio’ni o‘zi topadi, loyihani yig‘adi va brauzerni ochadi. Birinchi marta bir necha daqiqa oladi, keyingi safar tez ochiladi. Qt topilmasa, papkasini so‘raydi (masalan `C:\Qt\6.8.3\msvc2022_64`) va eslab qoladi.

---

## 1. Kompyuterni noldan sozlash

Jami taxminan 15–25 GB joy va 1–2 soat vaqt kerak bo‘ladi (asosan yuklab olish).

### 1.1. Visual Studio 2022 C++ kompilyatori

Robin Microsoft kompilyatori (MSVC) bilan yig‘iladi. Ikki yo‘ldan birini tanlang:

- **Visual Studio 2022 Community** (bepul, to‘liq muhit), yoki
- **Build Tools for Visual Studio 2022** (faqat kompilyator, kichikroq).

Ikkalasi ham Microsoftning rasmiy sahifasida: visualstudio.microsoft.com/downloads

O‘rnatish oynasida (Visual Studio Installer):

1. **Workloads** yorlig‘ida **Desktop development with C++** ni belgilang.
2. O‘ng tomondagi **Installation details** ro‘yxatida quyidagilar belgilanganini tekshiring:
   - **MSVC v143 – VS 2022 C++ x64/x86 build tools (Latest)**
   - **Windows 11 SDK** (10.0.22621 yoki yangiroq)
   - **C++ CMake tools for Windows** (CMake va Ninja ham shu bilan keladi)
3. **Install** ni bosing va tugashini kuting.

### 1.2. Git

git-scm.com/download/win dan **Git for Windows** ni o‘rnating. Barcha savollarda standart javobni qoldirish mumkin.

Loyiha tarixini ko‘rish uchun kerak bo‘ladi (`git log`).

### 1.3. Qt 6.8 va Qt WebEngine

1. qt.io sahifasidan **Qt Online Installer** ni yuklab oling (Download → Qt for open source use).
2. O‘rnatuvchi Qt akkaunti bilan kirishni so‘raydi. Akkaunt bepul.
3. O‘rnatish papkasi: **`C:\Qt`** (standart, o‘zgartirmang).
4. **Custom installation** ni tanlang va komponentlar ro‘yxatida:
   - **Qt → Qt 6.8.x** (6.8 — uzoq muddatli LTS versiya; yangiroq 6.x ham bo‘ladi):
     - **MSVC 2022 64-bit** ✔
     - **Additional Libraries → Qt WebEngine** ✔ (Qt WebChannel va Qt Positioning o‘zi belgilanadi)
   - **Developer and Designer Tools**:
     - **Qt Creator** ✔ (standart)
     - **CMake** ✔
     - **Ninja** ✔
5. **MinGW** to‘plamini tanlash shart emas. Robin aynan **MSVC 2022 64-bit** bilan ishlaydi.

O‘rnatilgandan keyin shunday papka paydo bo‘ladi:

```
C:\Qt\6.8.3\msvc2022_64\bin\Qt6WebEngineCore.dll
C:\Qt\6.8.3\msvc2022_64\bin\QtWebEngineProcess.exe
```

Keyinroq komponent qo‘shish kerak bo‘lsa: `C:\Qt\MaintenanceTool.exe` → **Add or remove components**.

### 1.4. Tekshirish

Start menyusidan **x64 Native Tools Command Prompt for VS 2022** ni oching va yozing:

```bat
cl
C:\Qt\6.8.3\msvc2022_64\bin\qmake.exe -query QT_VERSION
```

Birinchi buyruq `Microsoft (R) C/C++ Optimizing Compiler ... for x64` deb chiqarsa, ikkinchisi `6.8.3` kabi versiya yozsa — hammasi joyida.

---

## 2. Manba kodni joylashtirish

`Robin-Source.zip` ni **qisqa va oddiy** papkaga oching, masalan:

```
C:\Dev\RobinBrowser\
```

Tavsiya: papka yo‘lida kirill harflar va juda uzun nomlar bo‘lmasin. Bo‘sh joyli yo‘l ishlaydi, lekin qisqa yo‘l Windows yo‘l uzunligi cheklovidan saqlaydi.

Arxiv ichida `.git` papkasi bor, ya’ni har bir ishlaydigan versiya saqlangan:

```bat
cd /d C:\Dev\RobinBrowser
git log --oneline
```

---

## 3. Yig‘ish va ishga tushirish

### 3-A. Bitta fayl bilan (eng oson)

Explorer’da `C:\Dev\RobinBrowser\ishga_tushir.cmd` ni ikki marta bosing. Yoki cmd oynasida:

```bat
cd /d C:\Dev\RobinBrowser
ishga_tushir.cmd
```

`ishga_tushir.cmd` nima qiladi:

1. Qt papkasini topadi: oldingi safar eslab qolingan yo‘l → `ROBIN_QT_DIR` → `Qt6_DIR` → `C:\Qt\6.*\msvc2022_64` ichidan eng yangisi. Topilmasa, sizdan so‘raydi.
2. Qt WebEngine, Sql, Svg, Network modullari borligini tekshiradi.
3. Visual Studio 2022 C++ muhitini o‘zi yoqadi (`vswhere` va `vcvars64.bat` orqali).
4. CMake va Ninja bilan `build-debug\` papkasiga yig‘adi va `build-debug\src\Robin.exe` ni ochadi.

Xato bo‘lsa, oyna yopilmay turadi va `XATO:` qatorida sababi yoziladi.

Qo‘shimcha (shart emas):

| Buyruq | Ma’nosi |
|---|---|
| `ishga_tushir.cmd /clean` | `build-debug` ni o‘chirib, noldan yig‘ish |
| `ishga_tushir.cmd /tests` | Sinovlar bilan yig‘ish |
| `tools\test.cmd` | Sinovlarni ishga tushirish (avval `/tests` bilan yig‘ing; 29 ta) |
| `tools\test.cmd /label core` yoki `/label gui` | Faqat tarix yadrosi (25 ta) yoki brauzer sinovlari (4 ta) |

**Robin.exe ni qo‘lda ishga tushirish.** Debug versiya Qt DLL’larini Qt papkasidan oladi. Shuning uchun `build-debug\src\Robin.exe` ni to‘g‘ridan-to‘g‘ri bossangiz, «Qt6Cored.dll topilmadi» xatosi chiqadi. Bu normal: har doim `ishga_tushir.cmd` orqali oching. DLL’larni yoniga ko‘chirish — paketlash ishi, u Release bosqichida, ruxsatingiz bilan qilinadi.

### 3-B. Qt Creator orqali

1. **Qt Creator** ni oching (Start menyusida).
2. **File → Open File or Project…** → `C:\Dev\RobinBrowser\CMakeLists.txt` ni tanlang.
3. **Configure Project** oynasida:
   - faqat **Desktop Qt 6.8.3 MSVC2022 64bit** kitini belgilang (MinGW kitlarini belgilamang);
   - kit ichida faqat **Debug** ni qoldiring;
   - **Configure Project** ni bosing.
4. Chap pastdagi kompyuter belgisi orqali kit **MSVC2022 64bit**, rejim **Debug** ekanini tekshiring.
5. **Ctrl+B** — yig‘ish. **Ctrl+R** — ishga tushirish (Qt Creator `PATH` ni o‘zi sozlaydi).
6. Sinovlar: **Tools → Tests → Run All Tests** yoki pastdagi **Test Results** paneli.

Kit oldida sariq yoki qizil belgi bo‘lsa: **Edit → Preferences → Kits** → **Compilers** yorlig‘ida **Re-detect** ni bosing. Bu Visual Studio’ni keyinroq o‘rnatganda kerak bo‘ladi.

Qadam-baqadam tuzatish (debugger) uchun Windows SDK’dagi **Debugging Tools for Windows** kerak. U ixtiyoriy: Apps → Installed apps → Windows Software Development Kit → Modify → **Debugging Tools for Windows**.

### 3-C. Release va paket

Tayyor paket (`Robin-Windows-x64.zip`) GitHub Actions’da yig‘iladi (`.github/workflows/windows.yml`): MSVC 2022 + Qt 6.8.3, `windeployqt` va MSVC runtime bilan. `v` bilan boshlanadigan teg (masalan `v0.2.0`) yuborilsa, paket avtomatik ravishda GitHub Release’ga qo‘shiladi. Installer yo‘q.

---

## 4. Birinchi ishga tushirishda nimani kutish kerak

- Debug versiya Release’dan sekinroq: oyna va birinchi sayt biroz kechikib ochilishi mumkin. Bu normal holat.
- Antivirus yangi `Robin.exe` va `QtWebEngineProcessd.exe` ni birinchi marta tekshirib, ishga tushishni sekinlatishi mumkin.
- Ma’lumotlar (tarix, xatcho‘plar, sozlamalar, cookie) shu yerda saqlanadi:

  ```
  %LOCALAPPDATA%\Robin\Robin\
      robin.ini        sozlamalar
      robin.sqlite     tashriflar tarixi, xatcho'plar, tezkor havolalar
      session.json     oxirgi sessiya (yoqilgan bo'lsa)
      web\             cookie, kesh va sayt ma'lumotlari
  ```

- Tekshirish paytida haqiqiy ma’lumotlaringiz aralashmasligi uchun alohida profil bilan ishga tushirish mumkin:

  ```bat
  set ROBIN_PROFILE_DIR=C:\Temp\robin-sinov
  ishga_tushir.cmd
  ```

  Profilni tozalash uchun shu papkani o‘chirish kifoya.

- Maxfiy oyna (**Ctrl+Shift+N**) diskka hech narsa yozmaydi. Lekin yuklab olingan fayllar diskda qoladi va maxfiy oyna IP manzilni yashirmaydi.

### Dizayn tanlash

Robin'da 5 ta dizayn bor: **Robin Original** (hozirgi ko‘rinish, standart), **Aurora** va **Eclipse** (qorong‘i), **Pearl** va **Samarqand** (yorug‘). Tanlash oynasini uch joydan ochish mumkin:

- Sozlamalar → «KO‘RINISH» → «Dizayn» → «Dizaynni tanlash»;
- yangi varaqning pastki o‘ng burchagidagi tugma → «Dizaynni tanlash…»;
- «…» menyusi yoki Ctrl+K → «Dizaynni tanlash».

Kartani bosish dizaynni darrov ko‘rsatadi, lekin saqlamaydi. «Qo‘llash» saqlaydi, «Bekor qilish», Esc yoki oynani yopish avvalgi dizaynni qaytaradi. «Original’ga qaytish» Robin Original’ni tanlaydi. Yorug‘/qorong‘i mavzu va yangi varaq foni faqat Robin Original’ga tegishli. Maxfiy oynaning yangi varag‘i har doim o‘zining qorong‘i ko‘rinishida qoladi.

### Robin Kids

«…» menyusi → «Robin Kids». Alohida oyna ochiladi: faqat ruxsat etilgan bolalar saytlari; ularning ichida ham begona ramkalar, reklama va kattalar saytlari yopiq, YouTube pleyeri tavsiyalarsiz, qidiruv xavfsiz rejimda; kunlik vaqt. Chiqish — yuqoridagi «Robin Kids'dan chiqish» tugmasi. Saytlar ro‘yxati va vaqt: Sozlamalar → «ROBIN KIDS». Batafsil: `STATUS.md`, 1d.

---

## 5. Tezkor tugmalar

Barchasi veb-sahifa fokusda turganda ham ishlaydi.

| Tugma | Amal |
|---|---|
| Ctrl+T / Ctrl+W / Ctrl+Shift+T | Yangi varaq / yopish / yopilganini qaytarish |
| Ctrl+Tab / Ctrl+Shift+Tab, Ctrl+1…9 | Varaqlar orasida o‘tish |
| Ctrl+N / Ctrl+Shift+N | Yangi oyna / maxfiy oyna |
| Ctrl+L, Alt+D, F6 | Manzil satri |
| Alt+← / Alt+→ | Orqaga / oldinga |
| Ctrl+R, F5 | Yangilash |
| Esc | Buyruqlar paneli → qidiruv → panel → to‘liq ekran → yuklashni to‘xtatish (shu tartibda) |
| Ctrl+K, Ctrl+Shift+A | Buyruqlar paneli (varaqlar, xatcho‘plar, amallar) |
| Ctrl+D | Xatcho‘pga qo‘shish |
| Ctrl+H / Ctrl+Shift+O / Ctrl+J | Tarix / xatcho‘plar / yuklamalar paneli |
| Ctrl+F, F3 | Sahifadan qidirish |
| Ctrl++ / Ctrl+− / Ctrl+0 | Kattalashtirish / kichraytirish / 100% |
| Ctrl+Shift+F | Robin Focus |
| Ctrl+B | Yon panelni yig‘ish / yoyish |
| F11 | To‘liq ekran |

«Orqaga» va «Oldinga» tugmalarida **o‘ng tugma** bosilsa, yaqin sahifalar ro‘yxati ochiladi.

---

## 6. Loyiha tuzilishi

```
RobinBrowser/
  CMakeLists.txt          asosiy CMake (ROBIN_BUILD_GUI=OFF bo'lsa faqat tarix yadrosi)
  ishga_tushir.cmd        yig'ish va ochish (ikki marta bosing)
  tools/test.cmd          sinovlar
  src/core/               tarix yadrosi — sof C++20, Qt'siz (HistoryModel, HistorySync)
  src/browser/            brauzer mantiqi: varaq, navigatsiya, profil, SQLite, sozlamalar,
                          yuklamalar, Robin Focus, manzil satri tahlili
  src/ui/                 interfeys: oyna, yon panel, asboblar paneli, yangi varaq,
                          panellar, buyruqlar paneli, mavzu va ikonkalar
  src/app/                main.cpp va dasturni tayyorlash
  resources/              logo, fon, dizayn rasmlari (themes/), Robin Focus qoidalari (focus/rules.json, focus/focus.js)
  translations/           ruscha va inglizcha tarjima fayllari (hali bo'sh)
  tests/core/             tarix yadrosi sinovlari (HistoryCases.json + chegaraviy holatlar)
  tests/gui/              brauzer sinovlari (vaqtinchalik profil, lokal sinov sahifalari)
  tools/make_screenshots.sh   Linux'da skrinshot olish (ishlab chiqish uchun)
  docs/screenshots/       haqiqiy ishlayotgan oyna skrinshotlari
  materials/              asl topshiriq, dizayn rasmi va namunalar (o'zgartirilmagan)
```

Har bir qism alohida modul: masalan, ranglar faqat `src/ui/Theme.cpp` da, sayt qoidalari faqat `resources/focus/rules.json` da.

### Tarix modeli: topshiriqdagi nomlar va koddagi nomlar

Model `src/core/HistoryModel.h` da. Har varaqda `std::list<Entry> sahifalar` va `std::list<Entry>::iterator joriy` bor. Bo‘sh ro‘yxatda `joriy == sahifalar.end()`.

| Topshiriqda | Kodda | Izoh |
|---|---|---|
| `ochish(url)` | `ochish(url, title)` | Keyingi yozuvlarni `erase(std::next(joriy), end())` bilan kesadi, `push_back`, `joriy = std::prev(end())` |
| `orqaga()` / `oldinga()` | xuddi shunday | Chegarada `false`, `--joriy` / `++joriy` |
| `hozir()` | xuddi shunday | Bo‘sh bo‘lsa `nullptr` |
| `tarix()` | xuddi shunday | Barcha yozuvlar, O(n) |
| `canBack()` / `canForward()` | xuddi shunday | O(1) |
| — | `otish(id)`, `siljish(n)` | Ro‘yxatdan tanlangan yozuvga ID bo‘yicha o‘tish |
| — | `oldingilar(n)`, `keyingilar(n)` | O‘ng tugma menyusi uchun |

Nusxalash taqiqlangan, ko‘chirish xavfsiz: iterator hech qachon boshqa ro‘yxatni ko‘rsatib qolmaydi.

### Robin Focus uchun yangi sayt qo‘shish

`resources/focus/rules.json` ga yangi blok qo‘shing va qayta yig‘ing:

```json
{
  "id": "misol",
  "name": "Misol.uz",
  "domains": ["misol.uz"],
  "options": [
    {
      "key": "reklama",
      "label": "Reklama bloklari",
      "hint": "Yon tomondagi reklama",
      "default": true,
      "selectors": [".sidebar-ad", "#banner-top"]
    }
  ]
}
```

Tanlovchilar faqat yashiriladi (`display: none`). Sahifadan hech narsa o‘chirilmaydi va «Asliga qaytarish» hammasini qaytaradi.

---

## 7. Muammolar va yechimlar

| Belgi | Sabab va yechim |
|---|---|
| `XATO: Qt topilmadi` | `ishga_tushir.cmd` so‘raganda Qt papkasini kiriting. Papka nomida `msvc2022_64` bo‘lishi shart. |
| `Qt modullari topilmadi: Qt6WebEngineWidgets` | Maintenance Tool → Add or remove components → Qt 6.8.x → **Qt WebEngine** ni belgilang. |
| `Visual Studio 2022 ... topilmadi` / `cl.exe topilmadi` | Visual Studio Installer → **Desktop development with C++** va **MSVC v143** ni o‘rnating. |
| `Windows SDK topilmadi` | Visual Studio Installer → Modify → **Windows 11 SDK**. |
| `boshqa generator bilan yaratilgan` | `ishga_tushir.cmd /clean` |
| `Qt6Cored.dll topilmadi` | `ishga_tushir.cmd` orqali oching (3-A). |
| Oyna ochiladi, lekin sayt joyi oq yoki qora | Video karta drayverini yangilang. Sinab ko‘rish uchun: `set QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu` va shu cmd oynasida qayta `ishga_tushir.cmd`. |
| GUI sinovlari offscreen rejimda o‘tmaydi | `ishga_tushir.cmd /tests /guiwin` va `tools\test.cmd /label gui`. Bunda sinov oynalari ekranda bir zum ko‘rinadi. |
| Saytlar ochilmaydi, hamma joyda «Sahifa ochilmadi» | Internet aloqasini, VPN va proksi sozlamalarini tekshiring. Xato sahifasidagi qisqa kod (masalan `ERR_NAME_NOT_RESOLVED`) sababni ko‘rsatadi. |

Xato chiqsa, cmd oynasidagi `XATO:` qatorini yoki birinchi `error` qatorini nusxalab yuboring — tez topib tuzataman.
