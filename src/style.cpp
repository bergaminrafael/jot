#include "style.h"

#include <QApplication>
#include <QEvent>
#include <QHash>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QLabel>
#include <QToolButton>

QIcon Style::icon(const QString &name, const QColor &tint) {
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
    const auto color = tint.name();
    const auto key = name + color;
    if (const auto it = cache.constFind(key); it != cache.cend()) return it.value();
    const auto svg = QString(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="48" height="48">
        <path d="%1" stroke="%2" fill="none" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"/></svg>)")
                         .arg(strokes.value(name), color);
    QPixmap pix;
    pix.loadFromData(svg.toUtf8(), "SVG");
    return cache[key] = QIcon(pix);
}

QIcon Style::fileIcon(const QString &language) {
    if (language == "JSON") return icon("json", Theme::gold);
    if (language == "SQL") return icon("sql", Theme::foam);
    if (language == "Texto simples") return icon("text", Theme::subtle);
    if (language == "Markdown") return icon("doc", Theme::rose);
    return icon("code", Theme::iris);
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
using Box = QMessageBox;

Box::StandardButton message(QWidget *parent, const QString &title, const QString &detail,
                            Box::StandardButton action, const QString &verb, const QString &name = {}) {
    // Standard message boxes inherit button icons, order and sizing from the platform theme.
    QDialog dialog(parent, Qt::Dialog | Qt::FramelessWindowHint);
    dialog.setObjectName("message");
    dialog.setWindowTitle(title);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(0);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    auto *heading = new QLabel(title);
    heading->setObjectName("messageTitle");
    heading->setTextFormat(Qt::PlainText);
    layout->addWidget(heading);
    layout->addSpacing(10);

    // Wrap unbroken filenames and paths. Long error reports scroll independently of the actions.
    auto *body = new QTextEdit;
    body->setObjectName("messageBody");
    body->setReadOnly(true);
    body->setFocusPolicy(Qt::NoFocus);
    body->setFrameShape(QFrame::NoFrame);
    body->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    body->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body->setFixedWidth(376);
    layout->addWidget(body);
    body->ensurePolished();
    body->document()->setDocumentMargin(0);
    if (!name.isEmpty()) {
        auto cursor = body->textCursor();
        QTextCharFormat file;
        file.setForeground(Theme::iris);
        file.setFontWeight(QFont::Medium);
        cursor.insertText(name, file);
        QTextBlockFormat paragraph;
        paragraph.setTopMargin(5);
        cursor.insertBlock(paragraph, QTextCharFormat());
        cursor.insertText(detail);
    } else {
        body->setPlainText(detail);
    }
    body->document()->setTextWidth(body->width());
    body->setFixedHeight(qMin(220, qCeil(body->document()->size().height())));
    layout->addSpacing(24);

    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    actions->setSpacing(8);
    auto button = [&](Box::StandardButton id, const QString &label, const QString &role) {
        auto *b = new QPushButton(label);
        b->setObjectName(role);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoDefault(false);
        actions->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, &dialog, [&dialog, id] { dialog.done(id); });
        return b;
    };
    if (action == Box::Save) button(Box::Discard, "Descartar", "discard");
    actions->addStretch();
    auto *cancel = action == Box::Ok ? nullptr : button(Box::Cancel, "Cancelar", "cancel");
    auto *primary = button(action, verb, "primary");
    auto *safe = cancel ? cancel : primary;
    safe->setDefault(true);
    safe->setFocus();
    const int result = dialog.exec();
    return result == QDialog::Rejected ? Box::Cancel : static_cast<Box::StandardButton>(result);
}
}

void Style::notice(QWidget *parent, const QString &title, const QString &detail) {
    message(parent, title, detail, QMessageBox::Ok, "OK");
}

bool Style::confirm(QWidget *parent, const QString &title, const QString &detail, const QString &verb) {
    return message(parent, title, detail, QMessageBox::Yes, verb) == QMessageBox::Yes;
}

QMessageBox::StandardButton Style::confirmClose(QWidget *parent, const QString &name, bool draft) {
    const QString detail = draft
        ? "Se descartar, o rascunho será removido da sessão."
        : "Se descartar, você perderá as alterações desta aba.";
    return message(parent, "Salvar antes de fechar?", detail, QMessageBox::Save, "Salvar", name);
}

namespace {
// Platform themes such as gtk3 assign the desktop font to these widget classes, which mixes
// sizes in rows that combine labels, buttons and fields. Every class uses the interface font.
void pinFonts() {
    static const char *const classes[] = {
        "QMenu", "QMenuBar", "QMenuItem", "QLabel", "QPushButton", "QToolButton", "QCheckBox",
        "QRadioButton", "QAbstractItemView", "QListView", "QHeaderView", "QListBox", "QStatusBar",
        "QTipLabel", "QMessageBox", "QComboLineEdit", "QComboMenuItem", "QMdiSubWindowTitleBar",
        "QDockWidgetTitle", "QSmallFont", "QMiniFont"};
    const auto font = QApplication::font();
    for (const char *name : classes)
        if (QApplication::font(name) != font) QApplication::setFont(font, name);
}

// The theme can rebuild its class fonts after startup, for example once it reads the desktop
// settings or when they change. Restore them before a new widget is shown.
class ThemeFonts : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *watched, QEvent *event) override {
        const auto type = event->type();
        if (type == QEvent::Polish || type == QEvent::ThemeChange) pinFonts();
        return QObject::eventFilter(watched, event);
    }
};
}

void Style::apply(QApplication &app) {
    app.setStyle("Fusion");
    QFont font;
    font.setFamilies({"Inter", "Noto Sans", "Sans Serif"});
    font.setPixelSize(13);
    app.setFont(font);
    pinFonts();
    app.installEventFilter(new ThemeFonts(&app));
    app.setWindowIcon(QIcon(":/jot.svg"));
    QPalette palette;
    palette.setColor(QPalette::Window, Theme::base);
    palette.setColor(QPalette::WindowText, Theme::text);
    palette.setColor(QPalette::Base, Theme::base);
    palette.setColor(QPalette::AlternateBase, Theme::surface);
    palette.setColor(QPalette::Button, Theme::overlay);
    palette.setColor(QPalette::ButtonText, Theme::text);
    palette.setColor(QPalette::Text, Theme::text);
    palette.setColor(QPalette::PlaceholderText, Theme::subtle);
    palette.setColor(QPalette::Highlight, Theme::highlightMed);
    palette.setColor(QPalette::HighlightedText, Theme::text);
    palette.setColor(QPalette::ToolTipBase, Theme::overlay);
    palette.setColor(QPalette::ToolTipText, Theme::text);
    palette.setColor(QPalette::Link, Theme::foam);
    palette.setColor(QPalette::LinkVisited, Theme::iris);
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, Theme::muted);
    app.setPalette(palette);
    QString sheet = QStringLiteral(R"(
        #compareBar {background:@surface; border-bottom:1px solid @overlay}
        #header, #footer {background:@surface}
        #header {border-bottom:1px solid @overlay}
        #footer {border-top:1px solid @overlay}
        #brand {font-weight:650; font-size:16px; color:@subtle}
        #divider {background:@highlightMed}
        QToolButton {border:0; border-radius:5px; color:@subtle; padding:0; background:transparent}
        QToolButton:hover, QToolButton:checked {background:@overlay;color:@text}
        QToolButton:pressed {background:@highlightMed}
        #quit:hover {background:@dangerBg}
        QToolButton::menu-indicator {image:none}
        #tabs::tab {height:43px; min-width:128px; max-width:180px; padding:0 12px;
            border:0; border-right:1px solid @overlay; color:@subtle; background:@surface}
        #tabs::tab:hover {background:@overlay;color:@text}
        #tabs::tab:selected {height:41px; background:@overlay; border-top:2px solid @rose; color:@text}
        #tabs::scroller {width:24px}
        #draftHints QToolButton {text-align:left; padding-left:9px; color:@subtle}
        #draftHints QToolButton:hover {color:@text; background:@overlay}
        #draftHints QLabel {font-size:11px; color:@text; background:@overlay;
            border:1px solid @highlightMed; padding:2px 6px; border-radius:4px}
        #footer QLabel, #footer QToolButton {font-size:12px;color:@subtle}
        #footer QToolButton {padding:4px 6px}
        #footer QToolButton:hover {color:@text}
        #sidebar {background:@base}
        QSplitter::handle {background:@surface}
        QSplitter::handle:hover, QSplitter::handle:pressed {background:@rose}
        #directory {font-weight:600;color:@text;text-align:left;padding-left:5px}
        #folderHint {font-size:12px; color:@subtle}
        #sidebar QListView {background:transparent; border:0;outline:0; color:@text}
        #sidebar QListView::item {height:33px; border-radius:5px; padding:0 8px 0 19px}
        #sidebar QListView::item:selected {background:@overlay;color:@text}
        #sidebar QListView::item:hover:!selected {background:@surface}
        #diskBar {background:@warningBg; border-bottom:1px solid @warningEdge}
        #diskNotice {color:@gold}
        #keepLocal {color:@text}
        #reloadDisk {background:@gold;color:@base;font-weight:600}
        #reloadDisk:hover {background:@rose}
        #lineRange {color:@subtle}
        #jump {background:@rose;color:@base;font-weight:600}
        #jump:hover {background:@iris}
        #jump:disabled {background:@highlightMed;color:@subtle}
        #goBar, #findBar {background:@surface; border-bottom:1px solid @overlay}
        #findBar QToolButton:checked {background:@checkedBg;color:@iris;border:1px solid @iris}
        QLineEdit {border:1px solid @highlightMed; background:@base; padding:5px 8px; border-radius:5px}
        QLineEdit:focus {border-color:@rose}
        #commandPanel {background:@surface; border:1px solid @highlightHigh; border-radius:10px}
        #commandQuery {border:0; background:transparent; padding:0; font-size:15px; color:@text}
        #commandEscape {border:1px solid @highlightMed; font-size:11px; border-radius:4px}
        #commandResults {background:transparent; border:0; padding:6px; outline:0}
        #commandRule {background:@highlightMed}
        #commandFooter {border-top:1px solid @highlightMed}
        #commandFooter QLabel {font-size:11px; color:@subtle}
        #message {background:@surface; border:1px solid @highlightMed}
        #messageTitle {color:@text; font-size:16px; font-weight:600}
        #messageBody {color:@subtle; background:transparent; border:none}
        #message QPushButton {color:@text; background:@overlay; border:1px solid @highlightMed;
            font-family:Inter, "Noto Sans", sans-serif; font-size:13px; font-weight:500; min-width:56px; padding:7px 13px; border-radius:6px}
        #message QPushButton:hover {background:@highlightMed}
        #message #primary {color:@base;background:@rose;border-color:@rose;font-weight:600}
        #message #primary:hover {background:@iris}
        #message #discard {color:@love;background:transparent;border-color:transparent;padding:7px 5px}
        #message #discard:hover {background:@dangerBg}
        #message QPushButton:focus {border-color:@iris}
        QMenu {border:1px solid @highlightHigh; border-radius:7px; background:@surface; padding:5px}
        QMenu::item {padding:7px 21px 7px 7px; border-radius:4px}
        QMenu::item:selected {background:@highlightMed;color:@text}
        QMenu::item:disabled {color:@muted}
        QMenu::separator {background:@highlightMed; height:1px; margin:5px}
        QToolTip {background:@overlay; color:@text; border:1px solid @highlightHigh; padding:5px}
        QScrollBar {border:none;background:transparent}
        QScrollBar:vertical {width:10px}
        QScrollBar:horizontal {height:10px}
        QScrollBar::handle {border-radius:4px;background:@highlightMed;min-height:30px;min-width:30px}
        QScrollBar::handle:hover {background:@highlightHigh}
        QScrollBar::add-line, QScrollBar::sub-line {height:0;width:0}
        QScrollBar::add-page, QScrollBar::sub-page {background:transparent}
    )");
    sheet.replace("@base", Theme::base.name())
         .replace("@surface", Theme::surface.name())
         .replace("@overlay", Theme::overlay.name())
         .replace("@muted", Theme::muted.name())
         .replace("@subtle", Theme::subtle.name())
         .replace("@text", Theme::text.name())
         .replace("@highlightMed", Theme::highlightMed.name())
         .replace("@highlightHigh", Theme::highlightHigh.name())
         .replace("@rose", Theme::rose.name())
         .replace("@gold", Theme::gold.name())
         .replace("@love", Theme::love.name())
         .replace("@iris", Theme::iris.name())
         .replace("@dangerBg", Theme::tint(Theme::love, 24).name())
         .replace("@warningBg", Theme::tint(Theme::gold, 10).name())
         .replace("@warningEdge", Theme::tint(Theme::gold, 30).name())
         .replace("@checkedBg", Theme::tint(Theme::iris, 16).name());
    Q_ASSERT(!sheet.contains('@'));
    app.setStyleSheet(sheet);
}
