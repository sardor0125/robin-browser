#include "Notice.h"

#include <QCoreApplication>
#include <QAbstractButton>
#include <QMessageBox>

namespace robin::notice {

namespace {
std::function<void(const QString&, const QString&)>& hookRef()
{
    static std::function<void(const QString&, const QString&)> h;
    return h;
}
} // namespace

void setHook(std::function<void(const QString&, const QString&)> hook)
{
    hookRef() = std::move(hook);
}

void failed(QWidget* parent, const QString& what, const QString& reason)
{
    if (hookRef()) {
        hookRef()(what, reason);
        return;
    }
    QMessageBox box(QMessageBox::Warning, QCoreApplication::translate("Notice", "Bajarilmadi"), what,
                    QMessageBox::Ok, parent);
    if (!reason.trimmed().isEmpty()) {
        box.setInformativeText(QCoreApplication::translate("Notice", "Sabab: %1").arg(reason.trimmed()));
    }
    box.button(QMessageBox::Ok)->setText(QCoreApplication::translate("Notice", "Yopish"));
    box.exec();
}

} // namespace robin::notice
