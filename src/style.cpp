#include "style.h"

#include <QApplication>
#include <QHash>
#include <QPushButton>
#include <QStyle>
#include <QLabel>
#include <QToolButton>

QIcon Style::icon(const QString &name, const QString &color) {
    static const QHash<QString, QString> strokes{
        {"compare", "M4 4h16v16H4ZM12 4v16M7 9h2M15 14h2M16 13v2"},
        {"view", "M2 12q10-16 20 0-10 16-20 0ZM15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0"},
        {"prompt", "M4 5l7 7-7 7M12 19h8"},
        {"replace", "M4 7h15l-4-4m4 14H4l4 4"},
        {"select", "M4 9V4h5M15 4h5v5M4 15v5h5M13 12l8 4-4 1-1 4Z"},
        {"goto", "M3 12h14l-5-5m5 5-5 5M21 5v14"},
        {"lines", "M4 6h16M4 10h11M4 14h16M4 18h9"},
        {"side", "M5 4h14q2 0 2 2v12q0 2-2 2H5q-2 0-2-2V6q0-2 2-2ZM9 4v16"},
        {"plus", "M5 12h14M12 5v14"},
        {"close", "M6 6l12 12M6 18 18 6"},
        {"minus", "M5 12h14"},
        {"max", "M6 6h12v12H6Z"},
        {"find", "M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0ZM15 15l6 6"},
        {"menu", "M4 6h16M4 12h16M4 18h16"},
        {"check", "M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0ZM8 12l3 3 5-6"},
        {"down", "M6 9l6 6 6-6"},
        {"up", "M6 15l6-6 6 6"},
        {"wrap", "M3 5h18M3 11h14a4 4 0 0 1 0 8h-4m3-3-3 3 3 3M3 17h5"},
        {"text", "M4 7V4h16v3M12 4v16M8 20h8"},
        {"json", "M9 3Q6 3 6 6v3q0 3-3 3 3 0 3 3v3q0 3 3 3M15 3q3 0 3 3v3q0 3 3 3-3 0-3 3v3q0 3-3 3"},
        {"code", "M7 7l-5 5 5 5m10-10 5 5-5 5M14 4l-4 16"},
        {"sql", "M20 6a8 3 0 1 1-16 0 8 3 0 0 1 16 0ZM4 6v12a8 3 0 0 0 16 0V6M4 12a8 3 0 0 0 16 0"},
        {"doc", "M5 3h10l4 4v14H5ZM14 3v5h5M9 12h6M9 16h4"},
        {"folder", "M2 6q0-2 2-2h5l3 3h8q2 0 2 2v2H6l-3 9H2ZM3 20h16l3-9"},
        {"save", "M4 3h13l4 4v14H3V3ZM8 3v6h8V3M7 21v-8h10v8"},
    };
    static QHash<QString, QIcon> cache;
    if (cache.contains(name + color)) return cache.value(name + color);
    const auto svg = QString(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="48" height="48">
        <path d="%1" stroke="%2" fill="none" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"/></svg>)")
                         .arg(strokes.value(name), color);
    QPixmap pix;
    pix.loadFromData(svg.toUtf8(), "SVG");
    return cache[name + color] = QIcon(pix);
}

QIcon Style::fileIcon(const QString &language) {
    if (language == "JSON") return icon("json", "#f7c077");
    if (language == "SQL") return icon("sql", "#87c6ff");
    if (language == "Texto simples") return icon("text", "#a9b6cd");
    if (language == "Markdown") return icon("doc", "#82d3c0");
    return icon("code", "#c7a6ff");
}

QToolButton *Style::button(const QString &name, const QString &tooltip) {
    auto *b = new QToolButton;
    b->setIcon(icon(name));
    b->setToolTip(tooltip);
    b->setAccessibleName(tooltip);
    b->setFixedSize(30, 30);
    b->setIconSize({17, 17});
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}

namespace {
QMessageBox::StandardButton message(QWidget *parent, const QString &title, const QString &detail,
                                    QMessageBox::StandardButtons buttons, const QString &verb = {}) {
    using Box = QMessageBox;
    Box box(Box::NoIcon, title, title, buttons, parent, Qt::Dialog | Qt::FramelessWindowHint);
    box.setTextFormat(Qt::PlainText);
    box.setInformativeText(detail);
    for (auto *label : box.findChildren<QLabel *>()) label->setTextFormat(Qt::PlainText);
    auto labelButton = [&box](Box::StandardButton id, const QString &label, const QString &role) {
        if (auto *button = box.button(id)) {
            button->setText(label);
            button->setObjectName(role);
            button->style()->unpolish(button);
            button->style()->polish(button);
            button->setCursor(Qt::PointingHandCursor);
        }
    };
    labelButton(Box::Ok, "OK", "primary");
    labelButton(Box::Cancel, "Cancelar", "cancel");
    labelButton(Box::Save, "Salvar", "primary");
    labelButton(Box::Discard, "Descartar", "discard");
    labelButton(Box::Yes, verb, "primary");
    const auto safe = buttons.testFlag(Box::Cancel) ? Box::Cancel : Box::Ok;
    box.setEscapeButton(safe);
    box.setDefaultButton(safe);
    box.exec();
    return box.standardButton(box.clickedButton());
}
}

void Style::notice(QWidget *parent, const QString &title, const QString &detail) {
    message(parent, title, detail, QMessageBox::Ok);
}

bool Style::confirm(QWidget *parent, const QString &title, const QString &detail, const QString &verb) {
    return message(parent, title, detail, QMessageBox::Yes | QMessageBox::Cancel, verb) == QMessageBox::Yes;
}

QMessageBox::StandardButton Style::confirmClose(QWidget *parent, const QString &name, bool draft) {
    const QString detail = draft
        ? "Se descartar, o rascunho será removido da sessão."
        : "Se descartar, você perderá as alterações desta aba. O arquivo em disco permanecerá intacto.";
    return message(parent, "Salvar “" + name + "” antes de fechar?", detail,
                   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
}

void Style::apply(QApplication &app) {
    app.setStyle("Fusion");
    QFont font;
    font.setFamilies({"Inter", "Noto Sans", "Sans Serif"});
    font.setPixelSize(13);
    app.setFont(font);
    app.setWindowIcon(QIcon(":/jot.svg"));
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#191c22"));
    palette.setColor(QPalette::WindowText, QColor("#dce2ed"));
    palette.setColor(QPalette::Base, QColor("#191c22"));
    palette.setColor(QPalette::Button, QColor("#282d36"));
    palette.setColor(QPalette::ButtonText, QColor("#dce2ed"));
    palette.setColor(QPalette::Text, QColor("#dce2ed"));
    palette.setColor(QPalette::PlaceholderText, QColor("#8995a9"));
    palette.setColor(QPalette::Highlight, QColor("#394d68"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(palette);
    app.setStyleSheet(R"(
        #compareBar {background:#14171c; border-bottom:1px solid #292d35}
        #header, #footer {background:#14171c}
        #header {border-bottom:1px solid #292d35}
        #footer {border-top:1px solid #292d35}
        #brand {font-weight:650; font-size:16px; color:#f2efe9}
        #divider {background:#30353e}
        QToolButton {border:0; border-radius:5px; color:#a8b2c1; padding:0; background:transparent}
        QToolButton:hover, QToolButton:checked {background:#292f39;color:#e4e9f1}
        QToolButton:pressed {background:#343b48}
        #quit:hover {background:#85393e}
        QToolButton::menu-indicator {image:none}
        #tabs::tab {height:43px; min-width:128px; max-width:180px; padding:0 12px;
            border:0; border-right:1px solid #292e37; color:#96a0af; background:#14171c}
        #tabs::tab:hover {background:#1c2027;color:#dfe4ec}
        #tabs::tab:selected {height:41px; background:#20242c; border-top:2px solid #ffb270; color:#f1f4fa}
        #tabs::scroller {width:24px}
        #draftHints QToolButton {text-align:left; padding-left:9px; color:#9daabe}
        #draftHints QToolButton:hover {color:#edf1f8; background:#242932}
        #draftHints QLabel {font-size:11px; color:#acb7c9; background:#20242c;
            border:1px solid #363d49; padding:2px 6px; border-radius:4px}
        #footer QLabel, #footer QToolButton {font-size:12px;color:#98a4b7}
        #footer QToolButton {padding:4px 6px}
        #footer QToolButton:hover {color:#eef3ff}
        #sidebar {background:#16191f}
        QSplitter::handle {background:#292e37}
        QSplitter::handle:hover, QSplitter::handle:pressed {background:#cb935e}
        #directory {font-weight:600;color:#dce2ed;text-align:left;padding-left:5px}
        #folderHint {font-size:12px; color:#96a3b8}
        #sidebar QListView {background:transparent; border:0;outline:0; color:#aeb8ca}
        #sidebar QListView::item {height:33px; border-radius:5px; padding:0 8px 0 19px}
        #sidebar QListView::item:selected {background:#282e39;color:#e2e8f1}
        #sidebar QListView::item:hover:!selected {background:#20252d}
        #diskBar {background:#302720; border-bottom:1px solid #574534}
        #diskNotice {color:#ffd09d}
        #keepLocal {color:#e4c7af}
        #reloadDisk {background:#ffb270;color:#211a17;font-weight:600}
        #reloadDisk:hover {background:#ffc796}
        #lineRange {color:#99a6ba}
        #jump {background:#ffb270;color:#211a17;font-weight:600}
        #jump:hover {background:#ffc796}
        #jump:disabled {background:#303640;color:#98a4b7}
        #goBar, #findBar {background:#1c2027; border-bottom:1px solid #303640}
        #findBar QToolButton:checked {background:#3d3530;color:#ffbc7c;border:1px solid #896848}
        QLineEdit {border:1px solid #434a59; background:#14181e; padding:5px 8px; border-radius:5px}
        QLineEdit:focus {border-color:#b98b65}
        #commandPanel {background:#21252d; border:1px solid #454d5a; border-radius:10px}
        #commandQuery {border:0; background:transparent; padding:0; font-size:15px; color:#f3f5fa}
        #commandEscape {border:1px solid #434b59; font-size:11px; border-radius:4px}
        #commandResults {background:transparent; border:0; padding:6px; outline:0}
        #commandRule {background:#363d49}
        #commandFooter {border-top:1px solid #353c47}
        #commandFooter QLabel {font-size:11px; color:#a2adbf}
        QMessageBox {background:#21252d; border:1px solid #464e5b}
        QMessageBox QLabel {color:#b9c3d3; padding:2px 8px 10px 4px; min-width:300px}
        QMessageBox #qt_msgbox_label {font-size:15px;font-weight:600;color:#f3f5fa;padding:8px 8px 4px 4px}
        QMessageBox QPushButton {color:#dce2ed; background:#2c323d; border:1px solid #434b59;
            font-weight:500; min-width:64px; padding:7px 12px; border-radius:5px}
        QMessageBox QPushButton:hover {background:#394150}
        QMessageBox #primary {color:#211a17;background:#ffb270;border-color:#ffb270;font-weight:600}
        QMessageBox #primary:hover {background:#ffc796}
        QMessageBox #discard {color:#ffa4a4;background:transparent;border-color:transparent}
        QMessageBox #discard:hover {background:#482d35}
        QMessageBox QPushButton:focus {border-color:#ffb270}
        QMenu {border:1px solid #3b414c; border-radius:7px; background:#21252d; padding:5px}
        QMenu::item {padding:7px 21px 7px 7px; border-radius:4px}
        QMenu::item:selected {background:#363f4e;color:white}
        QMenu::item:disabled {color:#909cb0}
        QMenu::separator {background:#363c47; height:1px; margin:5px}
        QToolTip {background:#282e38; color:#e4e9f0; border:1px solid #454d5a; padding:5px}
        QScrollBar {border:none;background:transparent}
        QScrollBar:vertical {width:10px}
        QScrollBar:horizontal {height:10px}
        QScrollBar::handle {border-radius:4px;background:#3c444f;min-height:30px;min-width:30px}
        QScrollBar::handle:hover {background:#566074}
        QScrollBar::add-line, QScrollBar::sub-line {height:0;width:0}
        QScrollBar::add-page, QScrollBar::sub-page {background:transparent}
    )");
}
