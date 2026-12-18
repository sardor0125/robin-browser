# Uchinchi tomon dasturlari / Third-party software

Robin paketida (`Robin-Windows-x64.zip`) quyidagi uchinchi tomon kutubxonalari bor. Ular o‘zgartirilmagan va alohida DLL fayllar sifatida (dinamik bog‘langan) tarqatiladi, shuning uchun ularni boshqa mos versiyaga almashtirish mumkin.

The Robin package ships the following third-party libraries, unmodified and dynamically linked as separate DLLs, so they can be replaced with other compatible builds.

## Qt 6.8.3

- Modullar / modules: Qt Core, Gui, Widgets, Network, Sql, Svg, WebEngine (Core, Widgets), WebChannel, Positioning, Pdf.
- Litsenziya / license: GNU Lesser General Public License v3.0 (LGPL-3.0). Matni paketdagi `litsenziyalar` papkasida va <https://www.gnu.org/licenses/lgpl-3.0.html>.
- Manba kodi / source code: <https://download.qt.io/official_releases/qt/6.8/6.8.3/src/> va <https://code.qt.io/>.
- Qt’da ishlatilgan litsenziyalar ro‘yxati / licenses used in Qt: <https://doc.qt.io/qt-6/licenses-used-in-qt.html>.

## Qt WebEngine ichidagi Chromium

Qt WebEngine Chromium loyihasini o‘z ichiga oladi. Chromium va uning tarkibiy qismlari BSD va boshqa ochiq litsenziyalar asosida: <https://doc.qt.io/qt-6/qtwebengine-licensing.html>.

Qt WebEngine includes Chromium; its components are under BSD-style and other open-source licenses listed at the link above.

## Microsoft Visual C++ Runtime

Paketda Microsoft Visual C++ 2022 runtime DLL fayllari bor. Ular Visual Studio litsenziyasi bo‘yicha qayta tarqatilishi mumkin bo‘lgan fayllar ro‘yxatiga kiradi.

The package includes the redistributable Microsoft Visual C++ 2022 runtime DLLs.
