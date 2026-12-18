# Robin Browser

Robin — Windows uchun o‘zbek tilidagi veb-brauzer. C++20 va Qt 6 WebEngine (Chromium) asosida yozilgan.

![Robin — yangi varaq](docs/robin.png)

## Yuklab olish

**[Robin’ning so‘nggi versiyasini yuklab olish](../../releases/latest)** — sahifadagi `Robin-Windows-x64.zip` faylini bosing.

1. Zip faylni istalgan papkaga oching (masalan, Ish stoliga).
2. `Robin` papkasidagi **`Robin.exe`** ni ikki marta bosing.

Hech narsa o‘rnatilmaydi. Windows 10 yoki 11, 64-bit kerak.

Dastur raqamli imzolanmagan, shuning uchun Windows birinchi marta «Windows protected your PC» deb ogohlantirishi mumkin. Unda **More info** → **Run anyway** ni bosing.

## Imkoniyatlar

- **Varaqlar va yon panel:** varaqlar chapda, tarix, xatcho‘plar va yuklamalar bir joyda.
- **Robin Focus (RF):** sahifadagi reklama va ortiqcha bloklarni yashirib, faqat keraklisini qoldiradi.
- **Lug‘at:** sahifadagi yangi so‘zlarni saqlash va keyin takrorlash.
- **Brauzer xotirasi:** siz ruxsat bergan sahifalardagi matnni kompyuterning o‘zida qidirish.
- **Jonli bosh sahifa:** tanlangan saytlardagi o‘zgarishlarni yangi varaqda ko‘rsatadi.
- **Hududdan olish (Alt+C):** ekrandagi jadval, matn yoki kodni belgilab nusxalash.
- **Robin Kids:** bolalar uchun alohida oyna, faqat ruxsat etilgan saytlar va kunlik vaqt chegarasi. Asboblar qatoridagi «Kids» tugmasi bilan bir bosishda ochiladi.
- **5 ta dizayn:** Original, Aurora, Pearl, Eclipse, Samarqand.
- **Tejamkorlik:** uzoq ishlatilmagan varaqlar xotirani bo‘shatish uchun «uxlaydi».

Robin ma’lumot yig‘maydi va hech qayerga yubormaydi: tarix, xotira va sozlamalar faqat sizning kompyuteringizda saqlanadi.

## Manba koddan yig‘ish

To‘liq yo‘riqnoma: [README_UZ.md](README_UZ.md). Qisqasi: Visual Studio 2022 (C++), Qt 6.8 (MSVC 2022 64-bit + Qt WebEngine) o‘rnatiladi, keyin `ishga_tushir.cmd` ikki marta bosiladi.

Talablar bo‘yicha holat va sinovlar: [STATUS.md](STATUS.md).

## Uchinchi tomon dasturlari

Robin [Qt](https://www.qt.io/) kutubxonalaridan foydalanadi. Qt va Qt WebEngine GNU LGPL 3.0 litsenziyasi asosida, o‘zgartirilmagan holda va alohida DLL fayllar sifatida tarqatiladi. Batafsil: [UCHINCHI_TOMON.md](UCHINCHI_TOMON.md).
