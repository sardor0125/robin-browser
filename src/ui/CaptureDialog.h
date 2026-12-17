// CaptureDialog — Alt+C natijasi. Hamma narsa tahrirlanadi va faqat foydalanuvchi bosganda
// nusxalanadi yoki saqlanadi; hech narsa avtomatik yuborilmaydi va saqlanmaydi.
//   Matn — sahifa matnidan (kod qatorlari saqlanadi) yoki rasmdan tanilgan (Windows OCR).
//   Formula — LaTeX. Jadval — tahrirlanadigan katak, CSV va Excel (.xlsx) saqlash, Excel'ga nusxa.
//   Ranglar — HEX va RGB, har birini alohida nusxalash.
#pragma once

#include "CaptureRules.h"

#include <QColor>
#include <QDialog>
#include <QImage>
#include <QList>
#include <QUrl>

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QTableWidget;

namespace robin {

struct CaptureColor {
    QColor color;
    int percent = 0;   // hududdagi ulushi (0 — bitta nuqta)
};

struct CaptureResult {
    QUrl url;
    QString title;
    QString text;
    bool code = false;
    QStringList latex;
    int latexExact = 0;         // sahifadagi asl LaTeX (annotation/alttext)
    int latexApprox = 0;        // MathML yoki matndan o'girilgan — taxminiy (H05)
    std::vector<capture::Table> tables;
    QImage image;               // tanlangan hudud rasmi (maydonlar yopilgan) — OCR uchun
    QList<CaptureColor> colors;
    bool colorOnly = false;     // bitta nuqta bosildi — faqat rang
    int skippedFields = 0;
    int skippedHidden = 0;
    int skippedCovered = 0;
    int skippedFrames = 0;
    int media = 0;
};

class CaptureDialog : public QDialog {
    Q_OBJECT
public:
    explicit CaptureDialog(const CaptureResult& result, QWidget* parent = nullptr);

    // Sinov va tashqi foydalanish uchun.
    QString text() const;
    QString latex() const;
    int tableCount() const;
    capture::Table table() const;   // ko'rsatilayotgan jadval (tahrirlar bilan)
    bool saveCsv(const QString& path, QString* error = nullptr);
    bool saveXlsx(const QString& path, QString* error = nullptr);
    void copyCurrent();
    bool ocrRunning() const { return ocrRunning_; }
    void startOcr();
    static QString skippedNote(const CaptureResult& r);

signals:
    void ocrFinished();

private:
    QWidget* buildTextPage();
    QWidget* buildLatexPage();
    QWidget* buildTablePage();
    QWidget* buildColorsPage(bool big);
    void showTable(int index);
    void storeTable();
    void setStatus(const QString& text, bool error = false);
    void markDone();
    bool writeFile(const QString& path, const std::string& bytes, QString* error);
    QString suggestedPath(const QString& ext) const;

    CaptureResult r_;
    std::vector<capture::Table> tables_;
    int shownTable_ = -1;
    QTabWidget* tabs_ = nullptr;
    QPlainTextEdit* text_ = nullptr;
    QLabel* source_ = nullptr;
    QPushButton* ocrButton_ = nullptr;
    QPlainTextEdit* latex_ = nullptr;
    QComboBox* tablePick_ = nullptr;
    QTableWidget* table_ = nullptr;
    QWidget* textPage_ = nullptr;
    QWidget* latexPage_ = nullptr;
    QWidget* tablePage_ = nullptr;
    QWidget* colorsPage_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* cancel_ = nullptr;
    bool ocrRunning_ = false;
    QString ocrLanguage_;   // H07: tanishda ishlatiladigan til (ish boshlanmasdan aniqlanadi)
};

} // namespace robin
