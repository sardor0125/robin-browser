#include "CaptureDialog.h"

#include <algorithm>

#include "OcrEngine.h"
#include "Settings.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace robin {

namespace {

std::string s8(const QString& s)
{
    const QByteArray b = s.toUtf8();
    return std::string(b.constData(), std::size_t(b.size()));
}

QString q8(const std::string& s)
{
    return QString::fromUtf8(s.data(), qsizetype(s.size()));
}

QString hexOf(const QColor& c)
{
    return q8(capture::hexColor(c.red(), c.green(), c.blue()));
}

QString rgbOf(const QColor& c)
{
    return q8(capture::rgbColor(c.red(), c.green(), c.blue()));
}

} // namespace

QString CaptureDialog::skippedNote(const CaptureResult& r)
{
    QStringList parts;
    if (r.skippedFields > 0) {
        parts << tr("%n ta kiritish maydoni", nullptr, r.skippedFields);
    }
    if (r.skippedHidden > 0) {
        parts << tr("%n ta yashirin yoki xira joy", nullptr, r.skippedHidden);
    }
    if (r.skippedCovered > 0) {
        parts << tr("%n ta ustidan yopilgan joy", nullptr, r.skippedCovered);
    }
    if (r.skippedFrames > 0) {
        parts << tr("%n ta ichki oyna (boshqa sayt)", nullptr, r.skippedFrames);
    }
    if (parts.isEmpty()) {
        return {};
    }
    return tr("Olinmadi: %1. Bu joylardagi ma'lumot maxfiy yoki sizga ko'rinmaydi.").arg(parts.join(QStringLiteral(", ")));
}

CaptureDialog::CaptureDialog(const CaptureResult& result, QWidget* parent) : QDialog(parent), r_(result), tables_(result.tables)
{
    setObjectName(QStringLiteral("CaptureDialog"));
    setWindowTitle(r_.colorOnly ? tr("Rang") : tr("Hududdan olingan"));
    setMinimumWidth(r_.colorOnly ? 380 : 560);
    auto* v = new QVBoxLayout(this);
    v->setSpacing(10);

    QStringList meta;
    if (!r_.url.host().isEmpty()) {
        meta << r_.url.host();
    }
    meta << tr("hammasi shu kompyuterda, hech qayerga yuborilmaydi");
    auto* metaL = new QLabel(meta.join(QStringLiteral(" · ")), this);
    metaL->setObjectName(QStringLiteral("Muted"));
    metaL->setWordWrap(true);
    v->addWidget(metaL);

    if (r_.colorOnly) {
        colorsPage_ = buildColorsPage(true);
        v->addWidget(colorsPage_);
    } else {
        const QString note = skippedNote(r_);
        if (!note.isEmpty()) {
            auto* n = new QLabel(note, this);
            n->setObjectName(QStringLiteral("CaptureSkipped"));
            n->setWordWrap(true);
            v->addWidget(n);
        }
        tabs_ = new QTabWidget(this);
        tabs_->setObjectName(QStringLiteral("CaptureTabs"));
        tabs_->setDocumentMode(false);
        textPage_ = buildTextPage();
        tabs_->addTab(textPage_, tr("Matn"));
        if (!r_.latex.isEmpty()) {
            latexPage_ = buildLatexPage();
            tabs_->addTab(latexPage_, tr("Formula (LaTeX)"));
        }
        if (!tables_.empty()) {
            tablePage_ = buildTablePage();
            tabs_->addTab(tablePage_, tr("Jadval"));
        }
        if (!r_.colors.isEmpty()) {
            colorsPage_ = buildColorsPage(false);
            tabs_->addTab(colorsPage_, tr("Ranglar"));
        }
        v->addWidget(tabs_, 1);
        // Eng foydali bo'lim ochiladi.
        if (r_.text.trimmed().isEmpty() && tablePage_) {
            tabs_->setCurrentWidget(tablePage_);
        } else if (r_.text.trimmed().isEmpty() && latexPage_) {
            tabs_->setCurrentWidget(latexPage_);
        }
        connect(tabs_, &QTabWidget::currentChanged, this, [this] { setStatus({}); });
    }

    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("EditStatus"));
    status_->setWordWrap(true);
    status_->hide();
    v->addWidget(status_);

    auto* row = new QHBoxLayout();
    row->addStretch(1);
    cancel_ = new QPushButton(tr("Bekor qilish"), this);
    cancel_->setObjectName(QStringLiteral("CaptureCancel"));
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    row->addWidget(cancel_);
    auto* copy = new QPushButton(r_.colorOnly ? tr("HEX'ni nusxalash") : tr("Nusxalash"), this);
    copy->setObjectName(QStringLiteral("Primary"));
    copy->setAccessibleName(tr("Nusxalash"));
    copy->setDefault(true);
    copy->setProperty("captureCopy", true);
    connect(copy, &QPushButton::clicked, this, &CaptureDialog::copyCurrent);
    row->addWidget(copy);
    v->addLayout(row);

    // Balandlik mazmunga qarab: kichik natijada bo'sh joy qolmasin, kattasida aylantiriladi.
    if (r_.colorOnly) {
        resize(400, 10);
    } else {
        // Ochilgan bo'lim mazmuniga qarab; qolganlari kerak bo'lsa aylantiriladi.
        const int line = fontMetrics().lineSpacing();
        QWidget* cur = tabs_ ? tabs_->currentWidget() : nullptr;
        int need = 200;
        if (cur == textPage_) {
            need = int(r_.text.count(QLatin1Char('\n')) + 1) * line + 70;
        } else if (cur == latexPage_) {
            need = int(r_.latex.size()) * line + 60;
        } else if (cur == tablePage_ && !tables_.empty()) {
            need = int(tables_.front().size() + 1) * 30 + 80;
        }
        need = std::clamp(need, 200, 440);
        const int chrome = sizeHint().height() - (tabs_ ? tabs_->sizeHint().height() : 0);
        resize(680, std::max(minimumSizeHint().height(), chrome + need + 50));
    }

    // Sahifa matni yo'q, lekin rasm bor — darhol rasmdan tanishga urinamiz.
    if (!r_.colorOnly && r_.text.trimmed().isEmpty() && tables_.empty() && r_.latex.isEmpty() && !r_.image.isNull()) {
        if (ocr::available()) {
            startOcr();
        }
    }
}

QWidget* CaptureDialog::buildTextPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    text_ = new QPlainTextEdit(page);
    text_->setObjectName(QStringLiteral("CaptureText"));
    text_->setAccessibleName(tr("Olingan matn"));
    text_->setTabChangesFocus(false);
    if (r_.code) {
        QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        f.setPixelSize(14);
        text_->setFont(f);
        text_->setLineWrapMode(QPlainTextEdit::NoWrap);
        text_->setTabStopDistance(QFontMetricsF(f).horizontalAdvance(QLatin1Char(' ')) * 4);
    }
    text_->setPlainText(r_.text);
    if (r_.text.trimmed().isEmpty()) {
        text_->setPlaceholderText(ocr::available() || r_.image.isNull()
                                      ? tr("Bu hududda sahifa matni yo'q.")
                                      : tr("Bu hududda sahifa matni yo'q. Rasmdagi matnni tanish Windows'da ishlaydi "
                                           "(Windows'ning o'z xizmati, internetsiz)."));
    }
    v->addWidget(text_, 1);

    auto* bar = new QFrame(page);
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(10, 6, 6, 6);
    source_ = new QLabel(bar);
    source_->setObjectName(QStringLiteral("CaptureSource"));
    source_->setWordWrap(true);
    if (!r_.text.trimmed().isEmpty()) {
        source_->setText(r_.code ? tr("Sahifa matnidan · kod qatorlari va chekinishlar saqlangan")
                                 : tr("Sahifa matnidan · xohlasangiz tahrirlab, keyin nusxalang"));
    }
    h->addWidget(source_, 1);
    ocrButton_ = new QPushButton(tr("Rasmdan tanish"), bar);
    ocrButton_->setObjectName(QStringLiteral("CaptureOcr"));
    ocrButton_->setToolTip(tr("Hududdagi rasm, skrinshot yoki tugmalardagi matnni kompyuterning o'zida taniydi"));
    ocrButton_->setVisible(ocr::available() && !r_.image.isNull());
    connect(ocrButton_, &QPushButton::clicked, this, &CaptureDialog::startOcr);
    // H07: qaysi til bilan taniladi — ish boshlanmasdan oldin tugma izohida va holat qatorida aytiladi.
    if (ocr::available() && !r_.image.isNull()) {
        ocr::languages(this, [this](const QString& used, const QString& others, const QString& error) {
            if (!error.isEmpty()) {
                ocrButton_->setToolTip(error);
                if (source_ && source_->text().isEmpty() && !ocrRunning_) {
                    source_->setText(error);
                }
                return;
            }
            ocrLanguage_ = used.isEmpty() ? QStringLiteral("English") : used;
            QString tip = tr("Hududdagi rasm, skrinshot yoki tugmalardagi matnni kompyuterning o'zida taniydi.\n"
                             "Tanish tili: %1").arg(ocrLanguage_);
            if (!others.isEmpty()) {
                tip += tr(" (o'rnatilgan boshqa tillar: %1)").arg(others);
            }
            tip += tr(".\nO'zbekcha tutuq belgisi (ʻ) va kirill harflari ba'zan noto'g'ri tanilishi mumkin — natijani "
                      "tuzatib, keyin nusxalang.");
            ocrButton_->setToolTip(tip);
            if (ocrRunning_ && source_) {
                source_->setText(tr("Rasmdagi matn tanilmoqda (til: %1)…").arg(ocrLanguage_));
            }
        });
    }
    h->addWidget(ocrButton_);
    v->addWidget(bar);
    return page;
}

QWidget* CaptureDialog::buildLatexPage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    latex_ = new QPlainTextEdit(page);
    latex_->setObjectName(QStringLiteral("CaptureLatex"));
    latex_->setAccessibleName(tr("Formulalar LaTeX ko'rinishida"));
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPixelSize(14);
    latex_->setFont(f);
    latex_->setPlainText(r_.latex.join(QLatin1Char('\n')));
    v->addWidget(latex_, 1);
    QString hintText = tr("Har bir formula alohida qatorda · Word, Overleaf yoki Markdown'ga qo'yish mumkin");
    // H05: formula manbasi — asl LaTeX aniq, MathML yoki matndan o'girilgani taxminiy.
    if (r_.latexApprox > 0 && r_.latexExact > 0) {
        hintText = tr("%1 tasi sahifadagi asl LaTeX, %2 tasi sahifa belgilaridan o'girildi (taxminiy — tekshirib, "
                      "kerak bo'lsa tuzating) · ").arg(r_.latexExact).arg(r_.latexApprox) + hintText;
    } else if (r_.latexApprox > 0) {
        hintText = tr("Sahifa belgilaridan o'girildi (taxminiy — tekshirib, kerak bo'lsa tuzating) · ") + hintText;
    } else if (r_.latexExact > 0) {
        hintText = tr("Sahifadagi asl LaTeX · ") + hintText;
    }
    auto* hint = new QLabel(hintText, page);
    hint->setObjectName(QStringLiteral("Muted"));
    hint->setProperty("role", QStringLiteral("CaptureLatexSource"));
    hint->setContentsMargins(10, 6, 10, 8);
    hint->setWordWrap(true);
    v->addWidget(hint);
    return page;
}

QWidget* CaptureDialog::buildTablePage()
{
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    if (tables_.size() > 1) {
        tablePick_ = new QComboBox(page);
        tablePick_->setObjectName(QStringLiteral("CaptureTablePick"));
        tablePick_->setAccessibleName(tr("Jadvalni tanlash"));
        for (std::size_t i = 0; i < tables_.size(); ++i) {
            const std::size_t cols = tables_[i].empty() ? 0 : tables_[i][0].size();
            tablePick_->addItem(tr("%1-jadval · %2 qator, %3 ustun").arg(i + 1).arg(tables_[i].size()).arg(cols));
        }
        auto* w = new QWidget(page);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(8, 8, 8, 4);
        h->addWidget(tablePick_);
        h->addStretch(1);
        v->addWidget(w);
        connect(tablePick_, &QComboBox::currentIndexChanged, this, [this](int i) {
            storeTable();
            showTable(i);
        });
    }
    table_ = new QTableWidget(page);
    table_->setObjectName(QStringLiteral("CaptureTable"));
    table_->setAccessibleName(tr("Olingan jadval — kataklarni tahrirlash mumkin"));
    table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->horizontalHeader()->setStretchLastSection(false);
    table_->setWordWrap(false);
    v->addWidget(table_, 1);

    auto* bar = new QFrame(page);
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(10, 6, 6, 6);
    auto* hint = new QLabel(tr("Katakni ikki marta bosib tuzating · «Nusxalash» Excel'ga to'g'ridan qo'yiladi"), bar);
    hint->setObjectName(QStringLiteral("Muted"));
    hint->setWordWrap(true);
    h->addWidget(hint, 1);
    auto* csv = new QPushButton(tr("CSV saqlash…"), bar);
    csv->setObjectName(QStringLiteral("CaptureSaveCsv"));
    auto* xlsx = new QPushButton(tr("Excel saqlash…"), bar);
    xlsx->setObjectName(QStringLiteral("CaptureSaveXlsx"));
    // H06: hisob-kitob uchun Excel fayli aniqroq — CSV'da matn kataklari himoya uchun «'» bilan boshlanishi mumkin.
    csv->setToolTip(tr("Oddiy matnli jadval. «=», «+», «@» bilan boshlangan kataklar oldiga himoya uchun «'» qo'yiladi. "
                       "Sonlar ustida hisob-kitob qilmoqchi bo'lsangiz, «Excel saqlash» qulayroq."));
    xlsx->setToolTip(tr("Excel fayli: sonlar son, 007 va uzun raqamlar matn bo'lib aynan saqlanadi — hisob-kitob uchun tavsiya."));
    h->addWidget(csv);
    h->addWidget(xlsx);
    v->addWidget(bar);
    connect(csv, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, tr("Jadvalni CSV qilib saqlash"), suggestedPath(QStringLiteral("csv")),
                                                          tr("CSV jadval (*.csv)"));
        if (path.isEmpty()) {
            return;
        }
        QString err;
        if (saveCsv(path, &err)) {
            setStatus(tr("Saqlandi: %1").arg(QDir::toNativeSeparators(path)));
            markDone();
        } else {
            setStatus(err, true);
        }
    });
    connect(xlsx, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, tr("Jadvalni Excel fayli qilib saqlash"),
                                                          suggestedPath(QStringLiteral("xlsx")), tr("Excel jadval (*.xlsx)"));
        if (path.isEmpty()) {
            return;
        }
        QString err;
        if (saveXlsx(path, &err)) {
            setStatus(tr("Saqlandi: %1").arg(QDir::toNativeSeparators(path)));
            markDone();
        } else {
            setStatus(err, true);
        }
    });
    showTable(0);
    return page;
}

QWidget* CaptureDialog::buildColorsPage(bool big)
{
    auto* page = new QWidget();
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(big ? 0 : 10, big ? 0 : 10, big ? 0 : 10, big ? 0 : 10);
    v->setSpacing(8);
    if (!big) {
        auto* hint = new QLabel(tr("Hududdagi asosiy ranglar (kiritish maydonlari hisobga olinmagan)"), page);
        hint->setObjectName(QStringLiteral("Muted"));
        hint->setWordWrap(true);
        v->addWidget(hint);
    }
    int i = 0;
    for (const CaptureColor& c : r_.colors) {
        auto* row = new QFrame(page);
        row->setObjectName(QStringLiteral("CaptureColorRow"));
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(10, 8, 10, 8);
        h->setSpacing(10);
        auto* sw = new QLabel(row);
        sw->setFixedSize(big ? 56 : 32, big ? 56 : 32);
        sw->setStyleSheet(QStringLiteral("background:%1; border:1px solid rgba(127,127,127,0.6); border-radius:6px;").arg(c.color.name()));
        sw->setAccessibleName(tr("Rang namunasi %1").arg(hexOf(c.color)));
        h->addWidget(sw);
        auto* col = new QVBoxLayout();
        col->setSpacing(2);
        auto* hex = new QLabel(hexOf(c.color), row);
        hex->setObjectName(QStringLiteral("CaptureHex"));
        hex->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto* rgb = new QLabel(rgbOf(c.color) + (c.percent > 0 ? tr(" · %1%").arg(c.percent) : QString()), row);
        rgb->setObjectName(QStringLiteral("Muted"));
        rgb->setProperty("captureRgb", true);
        rgb->setTextInteractionFlags(Qt::TextSelectableByMouse);
        col->addWidget(hex);
        col->addWidget(rgb);
        h->addLayout(col, 1);
        auto* bh = new QPushButton(QStringLiteral("HEX"), row);
        bh->setObjectName(QStringLiteral("CaptureCopyHex%1").arg(i));
        bh->setToolTip(tr("%1 ni nusxalash").arg(hexOf(c.color)));
        bh->setAccessibleName(tr("%1 ni nusxalash").arg(hexOf(c.color)));
        auto* br = new QPushButton(QStringLiteral("RGB"), row);
        br->setObjectName(QStringLiteral("CaptureCopyRgb%1").arg(i));
        br->setToolTip(tr("%1 ni nusxalash").arg(rgbOf(c.color)));
        br->setAccessibleName(tr("%1 ni nusxalash").arg(rgbOf(c.color)));
        h->addWidget(bh);
        h->addWidget(br);
        const QColor color = c.color;
        connect(bh, &QPushButton::clicked, this, [this, color] {
            QApplication::clipboard()->setText(hexOf(color));
            setStatus(tr("Nusxalandi: %1").arg(hexOf(color)));
            markDone();
        });
        connect(br, &QPushButton::clicked, this, [this, color] {
            QApplication::clipboard()->setText(rgbOf(color));
            setStatus(tr("Nusxalandi: %1").arg(rgbOf(color)));
            markDone();
        });
        v->addWidget(row);
        ++i;
    }
    if (r_.colors.isEmpty()) {
        auto* none = new QLabel(tr("Rang aniqlanmadi."), page);
        none->setObjectName(QStringLiteral("Muted"));
        v->addWidget(none);
    }
    v->addStretch(1);
    if (big) {
        page->setParent(this);
        return page;
    }
    // Ko'p rang bo'lsa oyna cho'zilmaydi — ro'yxat aylantiriladi.
    auto* sa = new QScrollArea(this);
    sa->setObjectName(QStringLiteral("CaptureColorsScroll"));
    sa->setFrameShape(QFrame::NoFrame);
    sa->setWidgetResizable(true);
    sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sa->setWidget(page);
    return sa;
}

void CaptureDialog::showTable(int index)
{
    if (!table_ || index < 0 || std::size_t(index) >= tables_.size()) {
        return;
    }
    shownTable_ = index;
    const capture::Table& t = tables_[std::size_t(index)];
    const int rows = int(t.size());
    const int cols = rows ? int(t[0].size()) : 0;
    table_->clear();
    table_->setRowCount(rows);
    table_->setColumnCount(cols);
    QStringList heads;
    for (int c = 0; c < cols; ++c) {
        heads << q8(capture::columnName(std::size_t(c)));
    }
    table_->setHorizontalHeaderLabels(heads);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            table_->setItem(r, c, new QTableWidgetItem(q8(t[std::size_t(r)][std::size_t(c)])));
        }
    }
    table_->resizeColumnsToContents();
    // Kichik jadval to'liq ko'rinsin (boshqa bo'lim ochiq bo'lsa ham), kattasi aylantiriladi.
    const int rowH = table_->verticalHeader()->defaultSectionSize();
    const int hdrH = table_->horizontalHeader()->sizeHint().height();
    table_->setMinimumHeight(std::min(int(table_->rowCount()) * rowH + hdrH + 2 * table_->frameWidth() + 4, 8 * rowH + hdrH));
    for (int c = 0; c < cols; ++c) {
        table_->setColumnWidth(c, std::min(table_->columnWidth(c) + 12, 320));
    }
}

void CaptureDialog::storeTable()
{
    if (table_ && shownTable_ >= 0 && std::size_t(shownTable_) < tables_.size()) {
        tables_[std::size_t(shownTable_)] = table();
    }
}

QString CaptureDialog::text() const
{
    return text_ ? text_->toPlainText() : QString();
}

QString CaptureDialog::latex() const
{
    return latex_ ? latex_->toPlainText() : QString();
}

int CaptureDialog::tableCount() const
{
    return int(tables_.size());
}

capture::Table CaptureDialog::table() const
{
    capture::Table t;
    if (!table_) {
        return t;
    }
    for (int r = 0; r < table_->rowCount(); ++r) {
        std::vector<std::string> row;
        for (int c = 0; c < table_->columnCount(); ++c) {
            const QTableWidgetItem* it = table_->item(r, c);
            row.push_back(s8(it ? it->text() : QString()));
        }
        t.push_back(std::move(row));
    }
    return capture::normalizeTable(t);
}

bool CaptureDialog::writeFile(const QString& path, const std::string& bytes, QString* error)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes.data(), qint64(bytes.size())) != qint64(bytes.size()) || !f.commit()) {
        if (error) {
            *error = tr("Faylni saqlab bo'lmadi: %1").arg(f.errorString());
        }
        return false;
    }
    return true;
}

bool CaptureDialog::saveCsv(const QString& path, QString* error)
{
    const capture::Table t = table();
    if (t.empty()) {
        if (error) {
            *error = tr("Jadval bo'sh — saqlanadigan narsa yo'q.");
        }
        return false;
    }
    return writeFile(path, capture::tableCsv(t), error);
}

bool CaptureDialog::saveXlsx(const QString& path, QString* error)
{
    const capture::Table t = table();
    if (t.empty()) {
        if (error) {
            *error = tr("Jadval bo'sh — saqlanadigan narsa yo'q.");
        }
        return false;
    }
    return writeFile(path, capture::tableXlsx(t), error);
}

QString CaptureDialog::suggestedPath(const QString& ext) const
{
    QString base = r_.title.isEmpty() ? r_.url.host() : r_.title;
    base.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]+")), QStringLiteral(" "));
    base = base.simplified().left(60);
    if (base.isEmpty()) {
        base = tr("jadval");
    }
    return QDir(Settings::instance().downloadDir()).filePath(base + QLatin1Char('.') + ext);
}

void CaptureDialog::copyCurrent()
{
    QString out;
    QString what;
    QWidget* cur = tabs_ ? tabs_->currentWidget() : colorsPage_;
    if (cur == textPage_) {
        out = text();
        what = tr("matn");
    } else if (cur == latexPage_) {
        out = latex();
        what = tr("formula");
    } else if (cur == tablePage_) {
        out = q8(capture::tableTsv(table()));
        what = tr("jadval — Excel'ga qo'yish mumkin");
    } else if (cur == colorsPage_) {
        QStringList lines;
        for (const CaptureColor& c : r_.colors) {
            lines << (r_.colorOnly ? hexOf(c.color) : hexOf(c.color) + QLatin1Char('\t') + rgbOf(c.color));
        }
        out = lines.join(QLatin1Char('\n'));
        what = r_.colorOnly ? out : tr("ranglar");
    }
    if (out.trimmed().isEmpty()) {
        setStatus(tr("Nusxalanadigan narsa yo'q."), true);
        return;
    }
    QApplication::clipboard()->setText(out);
    setStatus(tr("Nusxalandi: %1").arg(what));
    markDone();
}

void CaptureDialog::startOcr()
{
    if (ocrRunning_ || r_.image.isNull()) {
        return;
    }
    ocrRunning_ = true;
    if (ocrButton_) {
        ocrButton_->setEnabled(false);
    }
    if (source_) {
        source_->setText(ocrLanguage_.isEmpty() ? tr("Rasmdagi matn tanilmoqda…")
                                                : tr("Rasmdagi matn tanilmoqda (til: %1)…").arg(ocrLanguage_));
    }
    if (tabs_ && textPage_) {
        tabs_->setCurrentWidget(textPage_);
    }
    ocr::recognize(r_.image, this, [this](const QString& text, const QString& error) {
        ocrRunning_ = false;
        if (ocrButton_) {
            ocrButton_->setEnabled(true);
        }
        const QString clean = q8(capture::cleanTextBlock(s8(text)));
        if (!error.isEmpty()) {
            if (source_) {
                source_->setText(QString());
            }
            setStatus(error, true);
        } else if (clean.trimmed().isEmpty()) {
            if (source_) {
                source_->setText(tr("Rasmda matn topilmadi."));
            }
        } else {
            const bool had = !text_->toPlainText().trimmed().isEmpty();
            if (had) {
                text_->appendPlainText(QStringLiteral("\n") + clean);
            } else {
                text_->setPlainText(clean);
            }
            if (source_) {
                source_->setText(ocrLanguage_.isEmpty()
                                     ? tr("Rasmdan tanildi (kompyuterning o'zida) · xatolarini tuzatib, keyin nusxalang")
                                     : tr("Rasmdan tanildi (til: %1, kompyuterning o'zida) · xatolarini tuzatib, keyin "
                                          "nusxalang").arg(ocrLanguage_));
            }
        }
        emit ocrFinished();
    });
}

void CaptureDialog::setStatus(const QString& text, bool error)
{
    status_->setProperty("error", error);
    status_->style()->unpolish(status_);
    status_->style()->polish(status_);
    status_->setText(text);
    status_->setVisible(!text.isEmpty());
}

void CaptureDialog::markDone()
{
    cancel_->setText(tr("Yopish"));
}

} // namespace robin
