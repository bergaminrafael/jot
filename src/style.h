#pragma once
#include "theme.h"
#include <QIcon>
#include <QMessageBox>
class QApplication;
class QToolButton;

namespace Style {
void apply(QApplication &app);
void notice(QWidget *parent, const QString &title, const QString &detail);
bool confirm(QWidget *parent, const QString &title, const QString &detail, const QString &verb);
QMessageBox::StandardButton confirmClose(QWidget *parent, const QString &name, bool draft);
QIcon icon(const QString &name, const QColor &color = Theme::subtle);
QIcon fileIcon(const QString &language);
QToolButton *button(const QString &name, const QString &tooltip);
}
