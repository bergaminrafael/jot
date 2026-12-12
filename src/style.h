#pragma once
#include <QIcon>
class QApplication;
class QToolButton;

namespace Style {
void apply(QApplication &app);
QIcon icon(const QString &name, const QString &color = "#a1aaba");
QIcon fileIcon(const QString &language);
QToolButton *button(const QString &name, const QString &tooltip);
}
