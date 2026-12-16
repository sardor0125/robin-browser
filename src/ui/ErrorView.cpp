#include "ErrorView.h"

#include "Icons.h"
#include "Theme.h"

#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

namespace robin {

ErrorView::ErrorView(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("ErrorView"));
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(32, 32, 32, 32);
    outer->addStretch(4);

    auto* col = new QWidget(this);
    col->setMaximumWidth(560);
    auto* v = new QVBoxLayout(col);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(12);

    icon_ = new QLabel(col);
    icon_->setFixedSize(48, 48);
    title_ = new QLabel(col);
    title_->setObjectName(QStringLiteral("ErrorTitle"));
    title_->setWordWrap(true);
    text_ = new QLabel(col);
    text_->setObjectName(QStringLiteral("ErrorText"));
    text_->setWordWrap(true);
    text_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    address_ = new QLabel(col);
    address_->setObjectName(QStringLiteral("Muted"));
    address_->setWordWrap(true);
    address_->setTextInteractionFlags(Qt::TextSelectableByMouse);

    retry_ = new QPushButton(tr("Qayta urinish"), col);
    retry_->setObjectName(QStringLiteral("Primary"));
    retry_->setCursor(Qt::PointingHandCursor);
    retry_->setAccessibleName(tr("Sahifani qayta yuklash"));
    connect(retry_, &QPushButton::clicked, this, &ErrorView::retryRequested);

    v->addWidget(icon_);
    v->addSpacing(4);
    v->addWidget(title_);
    v->addWidget(text_);
    v->addWidget(address_);
    v->addSpacing(8);
    auto* row = new QHBoxLayout();
    row->addWidget(retry_);
    row->addStretch(1);
    v->addLayout(row);

    auto* h = new QHBoxLayout();
    h->addStretch(1);
    h->addWidget(col, 3);
    h->addStretch(1);
    outer->addLayout(h);
    outer->addStretch(6);

    connect(&Theme::instance(), &Theme::changed, this, &ErrorView::restyle);
    restyle();
}

void ErrorView::restyle()
{
    const qreal dpr = devicePixelRatioF();
    icon_->setPixmap(Icons::get(Ic::Warning, Theme::instance().palette().iliq).pixmap(QSize(40, 40), dpr));
    update();
}

void ErrorView::setError(const QString& title, const QString& text, const QUrl& url)
{
    url_ = url;
    title_->setText(title);
    text_->setText(text);
    address_->setText(url.toDisplayString());
    address_->setVisible(!url.isEmpty());
    restyle();
}

void ErrorView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Theme::instance().palette().asosiySirt);
}

} // namespace robin
