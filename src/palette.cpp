#include "palette.h"
#include "style.h"

#include <QApplication>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace {
constexpr int RowHeight = 35;
constexpr int ShortcutRole = Qt::UserRole + 1;

QString folded(const QString &text) {
    QString result;
    for (const auto ch : text.normalized(QString::NormalizationForm_D).toCaseFolded())
        if (ch.category() != QChar::Mark_NonSpacing) result += ch;
    return result.simplified();
}

// Prefer the command's own words over aliases and shortcuts. Keep registration
// order for equal scores so the initial list follows the menu.
int score(const QString &title, const QString &extra, const QStringList &words) {
    int total = 0;
    for (const auto &word : words) {
        if (title.startsWith(word)) total += 4;
        else if (title.contains(" " + word)) total += 3;
        else if (title.contains(word)) total += 2;
        else if (extra.contains(word)) ++total;
        else return -1;
    }
    return total;
}

class Row final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return {0, RowHeight};
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const bool selected = option.state & QStyle::State_Selected;
        const auto rect = option.rect.adjusted(1, 1, -1, -1);
        p->setPen(Qt::NoPen);
        if (selected || (option.state & QStyle::State_MouseOver)) {
            p->setBrush(selected ? Theme::highlightMed : Theme::overlay);
            p->drawRoundedRect(rect, 5, 5);
        }
        const int y = rect.center().y();
        index.data(Qt::DecorationRole).value<QIcon>().paint(p, rect.left() + 10, y - 8, 16, 16);
        auto label = rect.adjusted(36, 0, -10, 0);
        const auto shortcut = index.data(ShortcutRole).toString();
        if (!shortcut.isEmpty()) {
            QFont font = option.font;
            font.setPixelSize(11);
            p->setFont(font);
            const int width = p->fontMetrics().horizontalAdvance(shortcut) + 14;
            const QRect key(label.right() - width, y - 10, width, 21);
            p->setBrush(selected ? Theme::overlay : Theme::base);
            p->setPen(selected ? Theme::highlightHigh : Theme::highlightMed);
            p->drawRoundedRect(key, 4, 4);
            p->setPen(selected ? Theme::text : Theme::subtle);
            p->drawText(key, Qt::AlignCenter, shortcut);
            label.setRight(key.left() - 10);
        }
        p->setFont(option.font);
        p->setPen(Theme::text);
        p->drawText(label, Qt::AlignVCenter | Qt::AlignLeft,
                    option.fontMetrics.elidedText(index.data().toString(), Qt::ElideMiddle, label.width()));
        p->restore();
    }
};
}

CommandPalette::CommandPalette(QWidget *parent) : QWidget(parent) {
    setObjectName("commandPalette");
    hide();
    parent->installEventFilter(this);
    panel = new QFrame(this);
    panel->setObjectName("commandPanel");
    auto *shadow = new QGraphicsDropShadowEffect(panel);
    shadow->setBlurRadius(26);
    shadow->setOffset(0, 6);
    shadow->setColor(QColor(0, 0, 0, 135));
    panel->setGraphicsEffect(shadow);
    auto *column = new QVBoxLayout(panel);
    column->setSpacing(0);
    column->setContentsMargins(0, 0, 0, 0);
    auto *header = new QHBoxLayout;
    header->setContentsMargins(15, 0, 12, 0);
    header->setSpacing(10);
    auto *mark = new QLabel;
    mark->setPixmap(Style::icon("prompt", Theme::rose).pixmap(19, 19));
    header->addWidget(mark);
    input = new QLineEdit;
    input->setObjectName("commandQuery");
    input->setAccessibleName("Paleta de comandos");
    input->setPlaceholderText("Buscar comando…");
    input->setFixedHeight(46);
    input->installEventFilter(this);
    header->addWidget(input, 1);
    auto *escape = new QToolButton;
    escape->setObjectName("commandEscape");
    escape->setText("Esc");
    escape->setAccessibleName("Fechar paleta de comandos");
    escape->setFocusPolicy(Qt::NoFocus);
    escape->setCursor(Qt::PointingHandCursor);
    escape->setFixedSize(33, 21);
    header->addWidget(escape);
    column->addLayout(header);
    auto *rule = new QFrame;
    rule->setObjectName("commandRule");
    rule->setFixedHeight(1);
    column->addWidget(rule);
    results = new QListWidget;
    results->setObjectName("commandResults");
    results->setAccessibleName("Comandos");
    results->setFocusPolicy(Qt::NoFocus);
    results->setMouseTracking(true);
    results->setCursor(Qt::PointingHandCursor);
    results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    results->setUniformItemSizes(true);
    results->setItemDelegate(new Row(results));
    column->addWidget(results);
    empty = new QLabel("Nenhum comando encontrado");
    empty->setAlignment(Qt::AlignCenter);
    empty->setFixedHeight(68);
    column->addWidget(empty);
    auto *footer = new QWidget;
    footer->setObjectName("commandFooter");
    footer->setFixedHeight(32);
    auto *hints = new QHBoxLayout(footer);
    hints->setContentsMargins(16, 0, 16, 0);
    hints->addWidget(new QLabel("↑ ↓   Navegar       Enter   Executar"));
    count = new QLabel;
    hints->addStretch();
    hints->addWidget(count);
    column->addWidget(footer);
    connect(escape, &QToolButton::clicked, this, &CommandPalette::dismiss);
    connect(input, &QLineEdit::textChanged, this, &CommandPalette::filter);
    connect(input, &QLineEdit::returnPressed, this, &CommandPalette::execute);
    connect(results, &QListWidget::itemClicked, this, &CommandPalette::execute);
}

void CommandPalette::open(QList<PaletteCommand> items, QWidget *editor) {
    commands = std::move(items);
    previous = QApplication::focusWidget();
    target = editor;
    setGeometry(parentWidget()->rect());
    if (input->text().isEmpty()) filter();
    else input->clear();
    show();
    raise();
    input->setFocus();
}

void CommandPalette::dismiss() {
    hide();
    if (previous && previous->isVisible()) previous->setFocus();
    else if (target) target->setFocus();
    commands.clear();
}

void CommandPalette::execute() {
    auto *item = results->currentItem();
    if (!isVisible() || !item || !target) return;
    auto action = commands.at(item->data(Qt::UserRole).toInt()).action;
    hide();
    commands.clear();
    target->setFocus();
    if (action && action->isEnabled()) action->trigger();
}

void CommandPalette::filter() {
    results->clear();
    const auto words = folded(input->text()).split(' ', Qt::SkipEmptyParts);
    struct Match { int index, rank; QString title, shortcut; };
    QList<Match> matches;
    for (int i = 0; i < commands.size(); ++i) {
        const auto &cmd = commands.at(i);
        if (!cmd.action || !cmd.action->isEnabled()) continue;
        const auto title = cmd.prefix + QString(cmd.action->text()).replace("&&", "&");
        const auto key = cmd.action->shortcut().toString(QKeySequence::NativeText);
        const auto keys = QKeySequence::listToString(cmd.action->shortcuts(), QKeySequence::NativeText);
        const int rank = score(folded(title), folded(cmd.keywords + " " + keys), words);
        if (rank >= 0) matches.append(Match{i, rank, title, key});
    }
    std::stable_sort(matches.begin(), matches.end(), [](const Match &a, const Match &b) {
        return a.rank > b.rank;
    });
    for (const auto &m : matches) {
        const auto &cmd = commands.at(m.index);
        auto icon = cmd.action->icon();
        if (cmd.action->isChecked()) icon = Style::icon("check", Theme::foam);
        else if (icon.isNull()) icon = Style::icon(cmd.icon);
        auto *item = new QListWidgetItem(icon, m.title, results);
        item->setData(Qt::UserRole, m.index);
        item->setData(ShortcutRole, m.shortcut);
        item->setData(Qt::AccessibleTextRole, m.title + " " + m.shortcut);
    }
    results->setVisible(!matches.isEmpty());
    empty->setVisible(matches.isEmpty());
    count->setText(matches.size() == 1 ? "1 comando" : QString("%1 comandos").arg(matches.size()));
    placePanel();
    results->setCurrentRow(0);
    results->scrollToTop();
}

void CommandPalette::placePanel() {
    const int top = qBound(16, height() / 11, 64);
    const int width = qMin(570, this->width() - 40);
    const int rows = qBound(1, (height() - top - 116) / RowHeight, 9);
    results->setFixedHeight(qMin(rows, results->count()) * RowHeight + 12);
    panel->setGeometry((this->width() - width) / 2, top, width, panel->sizeHint().height());
}

bool CommandPalette::eventFilter(QObject *object, QEvent *event) {
    if (object == parentWidget() && event->type() == QEvent::Resize && isVisible()) {
        setGeometry(parentWidget()->rect());
        placePanel();
    }
    if (object != input) return false;
    // Keep window shortcuts (in particular Ctrl+W) away from the underlying tab.
    if (event->type() == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }
    if (event->type() != QEvent::KeyPress) return false;
    auto *key = static_cast<QKeyEvent *>(event);
    const int k = key->key();
    if (k == Qt::Key_Escape || key->keyCombination() == QKeyCombination(Qt::CTRL | Qt::SHIFT, Qt::Key_P)) {
        dismiss();
        return true;
    }
    const bool back = k == Qt::Key_Up || k == Qt::Key_Backtab ||
                      (k == Qt::Key_Tab && key->modifiers().testFlag(Qt::ShiftModifier));
    if (back || k == Qt::Key_Down || k == Qt::Key_Tab) {
        const int n = results->count();
        if (n) results->setCurrentRow((results->currentRow() + (back ? -1 : 1) + n) % n);
        return true;
    }
    if (k == Qt::Key_PageUp || k == Qt::Key_PageDown) {
        QApplication::sendEvent(results, key);
        return true;
    }
    return false;
}

void CommandPalette::mousePressEvent(QMouseEvent *event) {
    if (!panel->geometry().contains(event->pos())) dismiss();
    event->accept();
}
