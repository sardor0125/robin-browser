// Diqqat: bu faylda Qt sarlavhalari yo'q — C++/WinRT sarlavhalari bilan to'qnashmasin.
#include "OcrWindows.h"

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <vector>

namespace robin::ocrwin {

namespace {

namespace wf = winrt::Windows::Foundation;
namespace wg = winrt::Windows::Globalization;
namespace wi = winrt::Windows::Graphics::Imaging;
namespace wo = winrt::Windows::Media::Ocr;
namespace ws = winrt::Windows::Storage::Streams;

struct Apartment {
    bool ok = false;
    Apartment()
    {
        try {
            winrt::init_apartment(winrt::apartment_type::multi_threaded);
            ok = true;
        } catch (const winrt::hresult_error&) {
            ok = false;   // oqim allaqachon boshqa rejimda — mavjud holatda davom etamiz
        }
    }
    ~Apartment()
    {
        if (ok) {
            winrt::uninit_apartment();
        }
    }
};

} // namespace

std::string recognizeBgra(const unsigned char* bgra, int width, int height, int stride, std::string& error)
{
    error.clear();
    if (!bgra || width <= 0 || height <= 0) {
        error = "empty";
        return {};
    }
    Apartment apt;
    try {
        wo::OcrEngine engine = wo::OcrEngine::TryCreateFromUserProfileLanguages();
        if (!engine) {
            const wg::Language en(L"en-US");
            if (wo::OcrEngine::IsLanguageSupported(en)) {
                engine = wo::OcrEngine::TryCreateFromLanguage(en);
            }
        }
        if (!engine) {
            error = "nolang";
            return {};
        }
        const int maxDim = int(wo::OcrEngine::MaxImageDimension());
        if (width > maxDim || height > maxDim) {
            error = "rasm juda katta";
            return {};
        }
        std::vector<std::uint8_t> packed(std::size_t(width) * std::size_t(height) * 4);
        for (int y = 0; y < height; ++y) {
            std::copy_n(bgra + std::size_t(y) * std::size_t(stride), std::size_t(width) * 4, packed.data() + std::size_t(y) * std::size_t(width) * 4);
        }
        ws::DataWriter writer;
        writer.WriteBytes(winrt::array_view<const std::uint8_t>(packed));
        const ws::IBuffer buffer = writer.DetachBuffer();
        const wi::SoftwareBitmap bitmap =
            wi::SoftwareBitmap::CreateCopyFromBuffer(buffer, wi::BitmapPixelFormat::Bgra8, width, height, wi::BitmapAlphaMode::Premultiplied);
        const wo::OcrResult result = engine.RecognizeAsync(bitmap).get();
        std::wstring out;
        for (const wo::OcrLine& line : result.Lines()) {
            if (!out.empty()) {
                out += L'\n';
            }
            out += std::wstring(line.Text());
        }
        return winrt::to_string(out);
    } catch (const winrt::hresult_error& e) {
        error = winrt::to_string(e.message());
        if (error.empty()) {
            error = "xato";
        }
        return {};
    } catch (...) {
        error = "xato";
        return {};
    }
}

std::string languages(std::string& error)
{
    error.clear();
    Apartment apt;
    try {
        std::wstring used;
        wo::OcrEngine engine = wo::OcrEngine::TryCreateFromUserProfileLanguages();
        if (engine) {
            used = std::wstring(engine.RecognizerLanguage().DisplayName());
        }
        std::wstring all;
        for (const wg::Language& l : wo::OcrEngine::AvailableRecognizerLanguages()) {
            const std::wstring name(l.DisplayName());
            if (name.empty() || name == used) {
                continue;
            }
            if (!all.empty()) {
                all += L", ";
            }
            all += name;
        }
        if (used.empty() && all.empty()) {
            error = "nolang";
            return {};
        }
        return winrt::to_string(used + L"\n" + all);
    } catch (const winrt::hresult_error& e) {
        error = winrt::to_string(e.message());
        if (error.empty()) {
            error = "xato";
        }
        return {};
    } catch (...) {
        error = "xato";
        return {};
    }
}

} // namespace robin::ocrwin
