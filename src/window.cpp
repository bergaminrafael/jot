#include "window.h"
#include "comparison.h"
#include "editor.h"
#include "files.h"
#include "folder.h"
#include "palette.h"
#include "style.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QStackedWidget>
#include <QSplitter>
#include <QTabBar>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>
#include <QWindow>
#include <QtConcurrentRun>

namespace {
QHBoxLayout *row(QWidget *parent, int pad = 0, int gap = 0) {
    auto *layout = new QHBoxLayout(parent);
    layout->setContentsMargins(pad, 0, pad, 0);
    layout->setSpacing(gap);
    return layout;
}
QWidget *divider() {
    auto *line = new QWidget;
    line->setObjectName("divider");
    line->setFixedSize(1, 16);
    return line;
}
QString uid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

bool loadDisk(TabState &state, QString &error) {
    FileData file;
    if (!readFile(state.path, file, error)) return false;
    state.content = std::move(file.content);
    state.observed = file.version;
    state.diskHash = file.version.hash;
    state.bom = file.bom;
    if (state.language.isEmpty() && state.content.size() > 8 * 1024 * 1024)
        state.language = "Texto simples";
    return true;
}
}

Window::Window(const QString &directory) : store(directory) {
    setWindowFlag(Qt::FramelessWindowHint);
    setMinimumSize(620, 340);
    resize(1080, 700);
    setAcceptDrops(true);
    buildUi();
    diskTimer.setInterval(1000);
    connect(&diskTimer, &QTimer::timeout, this, &Window::scanFiles);
    autosave.setSingleShot(true);
    autosave.setInterval(900);
    connect(&autosave, &QTimer::timeout, this, &Window::backgroundSave);
    connect(&writer, &QFutureWatcher<QString>::finished, this, [this] {
        failure = writer.result();
        updateStatus();
    });
    qApp->installEventFilter(this);
}

Window::~Window() {
    writer.waitForFinished();
}

void Window::buildUi() {
    auto *outer = new QVBoxLayout(this);
    outer->setSpacing(0);
    outer->setContentsMargins(0, 0, 0, 0);
    header = new QWidget;
    header->setObjectName("header");
    header->setFixedHeight(44);
    auto *top = row(header, 9, 3);
    auto *brand = new QLabel("Jot");
    brand->setObjectName("brand");
    brand->setAccessibleName("Jot");
    brand->setAttribute(Qt::WA_TransparentForMouseEvents);
    const auto wordmark = QIcon(":/wordmark.svg").pixmap(34, 22);
    if (!wordmark.isNull()) brand->setPixmap(wordmark);
    top->addSpacing(4);
    top->addWidget(brand);
    top->addSpacing(7);
    toggleSide = Style::button("side", "Pasta atual  ·  Ctrl+B");
    toggleSide->setCheckable(true);
    top->addWidget(toggleSide);
    top->addSpacing(4);
    tabs = new QTabBar;
    tabs->setObjectName("tabs");
    tabs->setExpanding(false);
    tabs->setDrawBase(false);
    tabs->setIconSize({16, 16});
    tabs->setElideMode(Qt::ElideMiddle);
    tabs->setFocusPolicy(Qt::NoFocus);
    tabs->ensurePolished();
    tabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    top->addWidget(tabs);
    auto *plus = Style::button("plus", "Novo rascunho  ·  Ctrl+N");
    top->addWidget(plus);
    top->addStretch();
    auto *find = Style::button("find", "Buscar  ·  Ctrl+F");
    auto *menuButton = Style::button("menu", "Menu do Jot");
    auto *menu = new QMenu(menuButton);
    menu->setObjectName("mainMenu");
    menuButton->setMenu(menu);
    menuButton->setPopupMode(QToolButton::InstantPopup);
    top->addWidget(find);
    top->addWidget(menuButton);
    top->addSpacing(5);
    top->addWidget(divider());
    top->addSpacing(5);
    auto *minimize = Style::button("minus", "Minimizar");
    auto *restore = Style::button("max", "Maximizar ou restaurar");
    auto *quit = Style::button("close", "Fechar e manter a sessão");
    quit->setObjectName("quit");
    top->addWidget(minimize);
    top->addWidget(restore);
    top->addWidget(quit);
    outer->addWidget(header);

    body = new QSplitter(Qt::Horizontal);
    body->setChildrenCollapsible(false);
    body->setHandleWidth(3);
    connect(body, &QSplitter::splitterMoved, this, [this](int width, int) {
        settings.sidebarWidth = width;
        schedule();
    });
    side = new Folder;
    connect(side, &Folder::openFile, this, [this](const QString &path) { open({path}); });
    side->hide();
    body->addWidget(side);
    auto *workspace = new QWidget;
    workspace->setMinimumWidth(320);
    auto *column = new QVBoxLayout(workspace);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    findBar = new QWidget;
    findBar->setObjectName("findBar");
    auto *fields = new QVBoxLayout(findBar);
    fields->setContentsMargins(8, 6, 8, 6);
    fields->setSpacing(4);
    auto *findRow = new QHBoxLayout;
    findRow->setSpacing(3);
    fields->addLayout(findRow);
    auto *replaceBar = new QWidget;
    fields->addWidget(replaceBar);
    replaceBar->hide();
    auto *replaceRow = row(replaceBar, 0, 4);
    expand = Style::button("down", "Substituir  ·  Ctrl+H");
    expand->setCheckable(true);
    findRow->addWidget(expand);
    query = new QLineEdit;
    query->setObjectName("query");
    query->setPlaceholderText("Buscar no texto");
    findRow->addWidget(query, 1);
    auto textButton = [](QString title, QString hint, int width) {
        auto *button = new QToolButton;
        button->setText(title);
        button->setAccessibleName(hint);
        button->setToolTip(hint);
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedSize(width, 30);
        return button;
    };
    diskBar = new QWidget;
    diskBar->setObjectName("diskBar");
    auto *noticeRow = row(diskBar, 12, 6);
    noticeRow->setContentsMargins(12, 5, 8, 5);
    diskNotice = new QLabel;
    diskNotice->setObjectName("diskNotice");
    diskNotice->setWordWrap(true);
    noticeRow->addWidget(diskNotice, 1);
    auto *keep = textButton("Manter na aba", "Guardar a versão local na sessão", 112);
    keep->setObjectName("keepLocal");
    reloadButton = textButton("Recarregar", "Ler a versão em disco", 100);
    reloadButton->setObjectName("reloadDisk");
    noticeRow->addWidget(keep);
    noticeRow->addWidget(reloadButton);
    column->addWidget(diskBar);
    diskBar->hide();
    connect(keep, &QToolButton::clicked, this, [this] {
        auto *e = current();
        e->keptLocal = true;
        e->tab.modified = true;
        refreshTab(stack->currentIndex());
        updateDiskBar();
        checkpoint();
        e->setFocus();
    });
    connect(reloadButton, &QToolButton::clicked, this, &Window::reloadCurrent);

    matchCase = textButton("Aa", "Diferenciar maiúsculas e minúsculas", 32);
    regex = textButton(".*", "Expressão regular", 32);
    for (auto *option : {matchCase, regex}) {
        option->setCheckable(true);
        findRow->addWidget(option);
    }
    auto *prev = Style::button("up", "Anterior  ·  Shift+Enter");
    auto *next = Style::button("down", "Próxima  ·  Enter");
    auto *hideFind = Style::button("close", "Fechar busca  ·  Esc");
    findRow->addWidget(prev);
    findRow->addWidget(next);
    findRow->addWidget(hideFind);
    replaceRow->addSpacing(29);
    replacement = new QLineEdit;
    replacement->setObjectName("replacement");
    replacement->setPlaceholderText("Substituir por");
    replaceRow->addWidget(replacement, 1);
    QWidget::setTabOrder(query, replacement);
    auto *one = textButton("Substituir", "Substituir seleção e avançar  ·  Enter", 80);
    auto *all = textButton("Todas", "Substituir todas as ocorrências na aba", 68);
    all->setObjectName("replaceAll");
    replaceRow->addWidget(one);
    replaceRow->addWidget(all);
    feedback = new QLabel;
    feedback->setTextFormat(Qt::PlainText);
    feedback->setWordWrap(true);
    feedback->hide();
    fields->addWidget(feedback);
    column->addWidget(findBar);
    findBar->hide();
    goBar = new QWidget;
    goBar->setObjectName("goBar");
    goBar->setFixedHeight(44);
    auto *goRow = row(goBar, 12, 8);
    prompt = new QLabel("Ir para linha");
    lineNumber = new QLineEdit;
    lineNumber->setObjectName("lineNumber");
    lineNumber->setAccessibleName(prompt->text());
    lineNumber->setMaximumWidth(96);
    lineNumber->setMaxLength(9);
    lineNumber->setInputMethodHints(Qt::ImhDigitsOnly);
    lineRange = new QLabel;
    lineRange->setObjectName("lineRange");
    draftName = new QLineEdit;
    draftName->setObjectName("draftName");
    draftName->setAccessibleName("Nome do rascunho");
    draftName->setMaximumWidth(360);
    applyPrompt = textButton({}, {}, 50);
    applyPrompt->setObjectName("jump");
    auto *cancel = Style::button("close", "Cancelar  ·  Esc");
    goRow->addWidget(prompt);
    goRow->addWidget(lineNumber);
    goRow->addWidget(lineRange);
    goRow->addWidget(draftName, 1);
    goRow->addStretch();
    goRow->addWidget(applyPrompt);
    goRow->addWidget(cancel);
    column->addWidget(goBar);
    goBar->hide();
    auto dismiss = [this] {
        goBar->hide();
        current()->setFocus();
    };
    auto submit = [this, dismiss] {
        if (draftName->isVisible()) {
            const auto name = draftName->text().trimmed();
            if (name.isEmpty() || !current()->tab.path.isEmpty()) return;
            current()->tab.title = name;
            refreshTab(stack->currentIndex());
            updateStatus();
            schedule();
            return dismiss();
        }
        const int line = lineNumber->text().toInt();
        if (line < 1 || line > current()->lines()) {
            lineNumber->setStyleSheet("border:1px solid " + Theme::love.name());
            lineNumber->setFocus();
            lineNumber->selectAll();
            return;
        }
        dismiss();
        current()->setCursorPosition(line - 1, 0);
        current()->SendScintilla(Editor::SCI_VERTICALCENTRECARET);
    };
    connect(lineNumber, &QLineEdit::textChanged, this, [this] { lineNumber->setStyleSheet({}); });
    connect(draftName, &QLineEdit::textChanged, this, [this](const QString &text) {
        applyPrompt->setEnabled(!text.trimmed().isEmpty());
    });
    connect(draftName, &QLineEdit::returnPressed, this, submit);
    connect(lineNumber, &QLineEdit::returnPressed, this, submit);
    connect(applyPrompt, &QToolButton::clicked, this, submit);
    connect(cancel, &QToolButton::clicked, this, dismiss);
    stack = new QStackedWidget;
    column->addSpacing(10);
    column->addWidget(stack, 1);
    body->addWidget(workspace);
    body->setStretchFactor(0, 0);
    body->setStretchFactor(1, 1);
    outer->addWidget(body, 1);

    auto *footer = new QWidget;
    footer->setObjectName("footer");
    footer->setFixedHeight(32);
    auto *bottom = row(footer, 13, 7);
    indicator = new QLabel;
    status = new QLabel;
    status->setObjectName("saveStatus");
    status->setTextFormat(Qt::PlainText);
    position = new QLabel;
    encoding = new QLabel;
    wrap = Style::button("wrap", "Quebra visual de linha  ·  Alt+Z");
    wrap->setFixedSize(30, 25);
    wrap->setCheckable(true);
    auto selector = [](QString tip) {
        auto *button = new QToolButton;
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        button->setIcon(Style::icon("down"));
        button->setLayoutDirection(Qt::RightToLeft);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setFocusPolicy(Qt::NoFocus);
        return button;
    };
    language = selector("Realce de sintaxe");
    indent = selector("Indentação da aba");
    indent->setObjectName("indent");
    auto *spaces = new QMenu(indent);
    for (int width : {2, 4}) {
        auto *action = spaces->addAction(QString("%1 espaços").arg(width), this, [this, width] {
            current()->setSpaces(width);
            updateStatus();
            schedule();
        });
        action->setCheckable(true);
        action->setData(width);
    }
    indent->setMenu(spaces);
    indent->setPopupMode(QToolButton::InstantPopup);
    bottom->addWidget(indicator);
    bottom->addWidget(status);
    bottom->addStretch();
    bottom->addWidget(position);
    bottom->addSpacing(5);
    bottom->addWidget(divider());
    bottom->addSpacing(5);
    bottom->addWidget(indent);
    bottom->addWidget(encoding);
    bottom->addWidget(wrap);
    bottom->addWidget(divider());
    bottom->addWidget(language);
    outer->addWidget(footer);

    connect(plus, &QToolButton::clicked, this, &Window::newDraft);
    connect(find, &QToolButton::clicked, this, [this] { toggleSearch(!findBar->isVisible()); });
    connect(expand, &QToolButton::toggled, replaceBar, &QWidget::setVisible);
    connect(query, &QLineEdit::returnPressed, this, [this] {
        search(QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier) ? SearchAction::Previous : SearchAction::Next);
    });
    connect(replacement, &QLineEdit::returnPressed, this, [this] { search(SearchAction::Replace); });
    for (auto *field : {query, replacement}) connect(field, &QLineEdit::textChanged, feedback, &QWidget::hide);
    for (auto *option : {matchCase, regex}) connect(option, &QToolButton::toggled, feedback, &QWidget::hide);
    connect(regex, &QToolButton::toggled, this, [this](bool enabled) {
        replacement->setPlaceholderText(enabled ? "Substituir por  ·  $1, $2, …" : "Substituir por");
    });
    connect(prev, &QToolButton::clicked, this, [this] { search(SearchAction::Previous); });
    connect(next, &QToolButton::clicked, this, [this] { search(SearchAction::Next); });
    connect(one, &QToolButton::clicked, this, [this] { search(SearchAction::Replace); });
    connect(all, &QToolButton::clicked, this, [this] { search(SearchAction::ReplaceAll); });
    connect(hideFind, &QToolButton::clicked, this, [this] { toggleSearch(false); });
    connect(minimize, &QToolButton::clicked, this, &Window::showMinimized);
    connect(restore, &QToolButton::clicked, this, &Window::maximize);
    connect(quit, &QToolButton::clicked, this, &Window::close);
    connect(toggleSide, &QToolButton::toggled, this, [this](bool visible) {
        side->setVisible(visible);
        settings.sidebar = visible;
        if (current()) current()->tab.sidebar = visible;
        if (visible) body->setSizes({settings.sidebarWidth, qMax(1, body->width() - settings.sidebarWidth - body->handleWidth())});
        schedule();
    });
    connect(wrap, &QToolButton::toggled, this, [this](bool checked) {
        settings.wrap = checked;
        for (int i = 0; i < stack->count(); ++i) at(i)->setWrap(checked);
        schedule();
    });
    auto *languages = new QMenu(language);
    for (const auto &name : Editor::languages()) {
        auto *action = languages->addAction(Style::fileIcon(name), name, this, [this, name] {
            current()->setLanguage(name);
            refreshTab(stack->currentIndex());
            updateStatus();
            schedule();
        });
        action->setCheckable(true);
    }
    connect(language, &QToolButton::clicked, this, [this, languages] {
        const auto point = language->mapToGlobal(QPoint(language->width(), 0));
        languages->exec(point - QPoint(languages->sizeHint().width(), languages->sizeHint().height()));
    });
    connect(tabs, &QTabBar::currentChanged, this, &Window::activate);
    connect(tabs, &QTabBar::tabBarDoubleClicked, this, [this](int i) {
        if (i >= 0) rename();
    });
    palette = new CommandPalette(this);
    commands(menu, spaces, languages);
}

void Window::commands(QMenu *menu, QMenu *spaces, QMenu *languages) {
    QList<PaletteCommand> entries;
    auto command = [this, menu, &entries](QMenu *destination, QString title, QString key, auto fn,
                                          QString icon, QString keywords = {}) {
        auto *act = new QAction(title, this);
        connect(act, &QAction::triggered, this, fn);
        if (!key.isEmpty()) act->setShortcut(QKeySequence(key));
        if (destination == menu) act->setIcon(Style::icon(icon));
        if (destination) destination->addAction(act);
        addAction(act);
        entries.append(PaletteCommand{act, icon, keywords, {}});
        return act;
    };
    auto *showPalette = menu->addAction(Style::icon("prompt", Theme::rose), "Paleta de comandos…");
    showPalette->setShortcut(QKeySequence("Ctrl+Shift+P"));
    addAction(showPalette);
    menu->addSeparator();
    command(menu, "Novo rascunho", "Ctrl+N", &Window::newDraft, "plus", "nova aba");
    auto *openFile = command(menu, "Abrir arquivo…", "Ctrl+O", &Window::chooseFiles, "folder");
    command(menu, "Salvar", "Ctrl+S", [this] { save(false); }, "save");
    command(menu, "Salvar como…", "Ctrl+Shift+S", [this] { save(true); }, "save");
    auto *renameDraft = command(nullptr, "Renomear rascunho…", "F2", &Window::rename, "text", "aba");
    auto *closeAction = command(nullptr, "Fechar aba", "Ctrl+W", [this] { closeTab(tabs->currentIndex()); }, "close");
    tabs->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tabs, &QWidget::customContextMenuRequested, this, [this, renameDraft, closeAction](QPoint pos) {
        const int index = tabs->tabAt(pos);
        if (index < 0) return;
        activate(index);
        QMenu context;
        connect(stack, &QStackedWidget::currentChanged, &context, &QMenu::close);
        if (current()->tab.path.isEmpty()) context.addAction(renameDraft);
        context.addAction(closeAction);
        context.exec(tabs->mapToGlobal(pos));
    });
    menu->addSeparator();
    command(menu, "Buscar…", "Ctrl+F", [this] { toggleSearch(true); }, "find", "localizar procurar");
    command(menu, "Substituir…", "Ctrl+H", [this] { toggleSearch(true, true); }, "replace", "trocar");
    command(nullptr, "Selecionar próxima ocorrência", "Ctrl+D", [this] { current()->selectNext(); }, "select", "multicursor");
    menu->addSeparator();
    auto *compare = menu->addMenu(Style::icon("compare"), "Comparar com…");
    auto populate = [this, compare] {
        compare->clear();
        for (int i = 0; i < stack->count(); ++i) {
            auto *other = at(i);
            if (other == current()) continue;
            const auto &tab = other->tab;
            const auto label = tab.path.isEmpty() ? tab.title : tab.path;
            compare->addAction(Style::fileIcon(tab.language), QString(label).replace("&", "&&"), this,
                [this, other] { showComparison(this, *other, *current(), settings.fontSize); });
        }
        if (compare->isEmpty()) compare->addAction("Abra mais uma aba para comparar")->setEnabled(false);
    };
    connect(compare, &QMenu::aboutToShow, this, populate);
    command(nullptr, "Ir para linha…", "Ctrl+G", &Window::goToLine, "goto", "goto");
    auto format = [this](QString language = {}, bool compact = false) {
        auto report = [this](const QString &error) {
            Style::notice(this, "Não foi possível formatar", error);
        };
        if (language == "Python" || (language.isEmpty() && current()->tab.language == "Python"))
            return current()->formatPython(report);
        QString error;
        if (!current()->format(language, compact, error)) report(error);
    };
    command(menu, "Formatar texto", "Ctrl+Shift+F", [format] { format(); }, "code", "indentar");
    auto *formats = menu->addMenu(Style::icon("code"), "Formatar como");
    for (const QString &name : QStringList{"JSON", "XML", "HTML", "Python"}) {
        const QString label = name == "Python" ? "Python (Ruff)" : name;
        auto *act = formats->addAction(Style::fileIcon(name), label, this, [format, name] { format(name); });
        entries.append(PaletteCommand{act, "code", "indentar", "Formatar como "});
    }
    auto *compact = formats->addAction("Compactar JSON", this, [format] { format("JSON", true); });
    entries.append(PaletteCommand{compact, "json", "minificar", {}});
    auto *lines = menu->addMenu(Style::icon("lines"), "Linhas");
    auto lineOp = [this, lines, &entries](QString label, LineOp op, QString keywords = {}) {
        auto *act = lines->addAction(label, this, [this, op] {
            QString error;
            if (!current()->transformLines(op, error)) Style::notice(this, "Falha ao editar linhas", error);
        });
        entries.append(PaletteCommand{act, "lines", keywords, "Linhas · "});
    };
    lineOp("Ordenar em ordem crescente", LineOp::Sort, "sort");
    lineOp("Ordenar em ordem decrescente", LineOp::SortDescending, "sort");
    lineOp("Inverter ordem", LineOp::Reverse);
    lineOp("Remover duplicadas", LineOp::Unique, "deduplicar unique");
    lineOp("Remover vazias", LineOp::RemoveBlank);
    lineOp("Remover espaços no fim", LineOp::TrimEnd);
    lines->addSeparator();
    auto edit = [this, lines, &entries](QString label, QString shortcut, int message) {
        auto *action = lines->addAction(label, this, [this, message] { current()->SendScintilla(message); });
        action->setShortcut(QKeySequence(shortcut));
        addAction(action);
        entries.append(PaletteCommand{action, "lines", {}, "Linhas · "});
    };
    edit("Duplicar linha ou seleção", "Ctrl+Shift+D", Editor::SCI_SELECTIONDUPLICATE);
    edit("Mover para cima", "Alt+Up", Editor::SCI_MOVESELECTEDLINESUP);
    edit("Mover para baixo", "Alt+Down", Editor::SCI_MOVESELECTEDLINESDOWN);
    menu->addSeparator();
    auto *view = menu->addMenu(Style::icon("view"), "Exibir");
    auto *folder = command(view, "Pasta atual", "Ctrl+B", [this] { toggleSide->toggle(); }, "side", "barra lateral");
    auto *softWrap = command(view, "Quebra visual de linha", "Alt+Z", [this] { wrap->toggle(); }, "wrap", "word wrap");
    view->addSeparator();
    folder->setCheckable(true);
    softWrap->setCheckable(true);
    connect(toggleSide, &QToolButton::toggled, folder, &QAction::setChecked);
    connect(wrap, &QToolButton::toggled, softWrap, &QAction::setChecked);
    auto *increase = command(view, "Aumentar fonte", "Ctrl++", [this] { zoom(1); }, "plus", "zoom");
    increase->setShortcuts({QKeySequence("Ctrl++"), QKeySequence("Ctrl+=")});
    command(view, "Diminuir fonte", "Ctrl+-", [this] { zoom(-1); }, "minus", "zoom");
    command(view, "Restaurar tamanho", "Ctrl+0", [this] { zoom(0); }, "text", "zoom fonte");
    command(menu, "Sair e manter a sessão", "Ctrl+Q", [this] { close(); }, "close", "fechar janela");

    command(nullptr, "Próxima aba", "Ctrl+Tab", [this] {
        activate((tabs->currentIndex() + 1) % tabs->count());
    }, "doc");
    command(nullptr, "Aba anterior", "Ctrl+Shift+Tab", [this] {
        activate((tabs->currentIndex() + tabs->count() - 1) % tabs->count());
    }, "doc");
    command(nullptr, "Buscar próxima ocorrência", "F3", [this] { search(SearchAction::Next); }, "down");
    command(nullptr, "Buscar ocorrência anterior", "Shift+F3", [this] { search(SearchAction::Previous); }, "up");
    for (auto *act : spaces->actions())
        entries.append(PaletteCommand{act, "lines", "indentar", "Indentação · "});
    for (auto *act : languages->actions())
        entries.append(PaletteCommand{act, "code", "realce sintaxe", "Linguagem · "});

    buildDraftHints(openFile, showPalette);

    auto updateChoices = [this, spaces, languages] {
        for (auto *act : spaces->actions())
            act->setChecked(act->data().toInt() == current()->indentationWidth());
        for (auto *act : languages->actions())
            act->setChecked(act->text() == current()->tab.language);
    };
    connect(spaces, &QMenu::aboutToShow, this, updateChoices);
    connect(languages, &QMenu::aboutToShow, this, updateChoices);
    connect(showPalette, &QAction::triggered, this, [this, entries, compare, populate, renameDraft, updateChoices] {
        auto available = entries;
        if (!current()->tab.path.isEmpty()) {
            available.removeIf([renameDraft](const PaletteCommand &cmd) { return cmd.action == renameDraft; });
        }
        updateChoices();
        populate();
        for (auto *act : compare->actions())
            available.append(PaletteCommand{act, "doc", "diff", "Comparar com "});
        palette->open(std::move(available), current());
    });
}

Editor *Window::at(int index) const { return static_cast<Editor *>(stack->widget(index)); }
Editor *Window::current() const { return at(stack->currentIndex()); }

bool Window::start(const QStringList &paths) {
    QString error;
    if (!store.load(settings, error)) {
        Style::notice(this, "Falha ao recuperar a sessão", error + "\nA sessão anterior será preservada.");
        return false;
    }
    wrap->setChecked(settings.wrap);
    settings.fontSize = qBound(10, settings.fontSize, 32);
    int active = settings.active;
    QStringList skipped;
    for (int index = 0; index < settings.tabs.size(); ++index) {
        auto &tab = settings.tabs[index];
        if (!tab.needsSnapshot() && !loadDisk(tab, error)) {
            if (index < settings.active) --active;
            skipped << tab.path + " — " + error;
            continue;
        }
        addTab(std::move(tab));
    }
    settings.tabs.clear();
    if (tabs->count()) activate(qMin(active, tabs->count() - 1));
    open(paths);
    if (!current()) newDraft();
    diskTimer.start();
    scanFiles();
    if (!skipped.isEmpty()) Style::notice(this, "Não foi possível reabrir", skipped.join('\n'));
    return true;
}

void Window::open(const QStringList &paths) {
    for (const auto &path : paths) {
        const QFileInfo file(path);
        int index = 0;
        while (index < stack->count() && QFileInfo(at(index)->tab.path) != file) ++index;
        if (index < stack->count()) {
            activate(index);
            continue;
        }
        TabState state;
        state.id = uid();
        state.title = file.fileName();
        state.path = file.absoluteFilePath();
        state.sidebar = toggleSide->isChecked();
        QString error;
        if (loadDisk(state, error)) addTab(std::move(state));
        else Style::notice(this, "Falha ao abrir", path + "\n" + error);
    }
}

void Window::newDraft() {
    TabState state;
    state.id = uid();
    state.title = QString("Rascunho %1").arg(settings.nextNumber++);
    addTab(std::move(state));
}

void Window::addTab(TabState state) {
    auto *e = new Editor(std::move(state), settings);
    const int index = stack->addWidget(e);
    {
        QSignalBlocker block(tabs);
        tabs->addTab(e->tab.title);
    }
    auto *button = Style::button("close", "Fechar aba  ·  Ctrl+W");
    button->setFixedSize(20, 20);
    button->setIconSize({14,14});
    tabs->setTabButton(index, QTabBar::RightSide, button);
    tabs->setUsesScrollButtons(tabs->count() > 1);
    connect(button, &QToolButton::clicked, this, [this, e] { closeTab(stack->indexOf(e)); });
    connect(e, &Editor::textChanged, this, [this, e] {
        if (e == current()) {
            feedback->hide();
            updateDraftHints();
        }
        if (auto *b = tabs->tabButton(stack->indexOf(e), QTabBar::RightSide))
            if (!b->property("modified").toBool()) refreshTab(stack->indexOf(e));
        schedule();
        updateStatus();
    });
    connect(e, &Editor::SCN_UPDATEUI, this, [this, e](int changed) {
        if (!changed || e != current()) return;
        updateStatus();
        if (changed & (Editor::SC_UPDATE_SELECTION | Editor::SC_UPDATE_V_SCROLL | Editor::SC_UPDATE_H_SCROLL))
            schedule();
    });
    refreshTab(index);
    activate(index);
    e->restorePosition();
}

void Window::activate(int i) {
    if (i < 0 || i >= stack->count()) return;
    if (palette->isVisible()) palette->dismiss();
    QSignalBlocker block(tabs);
    tabs->setCurrentIndex(i);
    stack->setCurrentIndex(i);
    updateDraftHints();
    goBar->hide();
    feedback->hide();
    if (!current()->tab.sidebar) toggleSide->setChecked(false);
    side->follow(current()->tab.path);
    toggleSide->setChecked(current()->tab.sidebar);
    updateDiskBar();
    current()->setFocus();
    updateStatus();
    schedule();
}

void Window::refreshTab(int i) {
    if (i < 0) return;
    const auto &t = at(i)->tab;
    const auto icon = Style::fileIcon(t.language);
    tabs->setTabText(i, QString(t.title).replace("&", "&&"));
    tabs->setTabIcon(i, icon);
    const bool alert = t.diskChanged() && !at(i)->keptLocal;
    tabs->setTabTextColor(i, alert ? Theme::gold : QColor());
    tabs->setTabToolTip(i, t.path.isEmpty() ? t.title : t.path);
    if (auto *b = qobject_cast<QToolButton *>(tabs->tabButton(i, QTabBar::RightSide))) {
        b->setProperty("modified", t.modified);
        b->setIcon(Style::icon("close", !t.path.isEmpty() && t.modified ? Theme::rose : Theme::subtle));
    }
}

void Window::updateStatus() {
    auto *e = current();
    if (!e) return;
    const bool draft = e->tab.path.isEmpty();
    setWindowTitle(e->tab.title + " — Jot");
    const auto &color = !failure.isEmpty() ? Theme::love : e->dirty ? Theme::subtle : Theme::foam;
    indicator->setPixmap(Style::icon("check", color).pixmap(15,15));
    status->setToolTip(!failure.isEmpty() ? failure : e->tab.path);
    if (!failure.isEmpty()) status->setText("Falha ao guardar sessão");
    else if (e->dirty || writer.isRunning()) status->setText("Guardando sessão…");
    else if (e->tab.diskChanged()) status->setText(e->keptLocal ? "Versão local na sessão" : "Arquivo divergente");
    else if (draft) status->setText(e->length() ? "Rascunho guardado" : "Novo rascunho");
    else status->setText(e->tab.modified ? "Na sessão · arquivo alterado" : "Salvo em disco");
    const int caret = e->SendScintilla(Editor::SCI_GETCURRENTPOS);
    const int line = e->SendScintilla(Editor::SCI_LINEFROMPOSITION, caret);
    const int col = e->SendScintilla(Editor::SCI_GETCOLUMN, caret);
    const int selections = e->SendScintilla(Editor::SCI_GETSELECTIONS);
    position->setText(selections > 1 ? QString("%1 seleções").arg(selections)
                                    : QString("Ln %1, Col %2").arg(line + 1).arg(col + 1));
    encoding->setText(QString("UTF-8%1    %2").arg(e->tab.bom ? " BOM" : "",
                      e->eolMode() == Editor::EolWindows ? "CRLF" : "LF"));
    language->setText(e->tab.language);
    indent->setText(QString("%1 espaços").arg(e->indentationWidth()));
}

void Window::scanFiles() {
    if (checkingDisk) return;
    struct Check {
        QString path, id;
        QByteArray base;
        DiskVersion previous, result;
    };
    QVector<Check> files;
    for (int i = 0; i < stack->count(); ++i) {
        const auto &t = at(i)->tab;
        if (!t.path.isEmpty()) files.append({t.path, t.id, t.diskHash, t.observed, {}});
    }
    if (files.isEmpty()) return;
    checkingDisk = true;
    auto *job = new QFutureWatcher<QVector<Check>>(this);
    connect(job, &QFutureWatcher<QVector<Check>>::finished, this, [this, job] {
        checkingDisk = false;
        job->deleteLater();
        for (const auto &check : job->result()) {
            if (check.previous.sameStamp(check.result)) continue;
            for (int i = 0; i < stack->count(); ++i) {
                const auto &t = at(i)->tab;
                // Ignore a stale result after closing, saving as, or reloading.
                if (t.id == check.id && t.path == check.path && t.diskHash == check.base &&
                    t.observed.sameStamp(check.previous)) {
                    observe(at(i), check.result);
                    break;
                }
            }
        }
    });
    job->setFuture(QtConcurrent::run([files = std::move(files)]() mutable {
        for (auto &file : files) file.result = checkDisk(file.path, file.previous);
        return std::move(files);
    }));
}

void Window::observe(Editor *e, const DiskVersion &version) {
    auto &t = e->tab;
    const bool changed = t.diskChanged();
    const auto before = t.observed;
    t.observed = version;
    if (before.state == version.state && before.hash == version.hash) return;
    e->keptLocal = false;
    if (!changed && !t.diskChanged()) return;
    if (!t.modified && changed != t.diskChanged()) {
        // Preserve the only remaining copy of a clean file until the user
        // decides what to do. Never replace the hash used for safe saving.
        e->dirty = t.diskChanged();
        if (!e->dirty) t.content.clear();
    }
    refreshTab(stack->indexOf(e));
    if (e == current()) {
        updateDiskBar();
        updateStatus();
    }
    schedule();
}

void Window::updateDiskBar() {
    auto *e = current();
    const auto &t = e->tab;
    diskBar->setVisible(t.diskChanged() && !e->keptLocal);
    if (!t.diskChanged() || e->keptLocal) return;
    const bool available = t.observed.state == DiskVersion::Present;
    diskNotice->setText(available ? "O arquivo mudou no disco." :
                        t.observed.state == DiskVersion::Missing ? "O arquivo foi removido ou movido."
                                                                 : "O arquivo está indisponível.");
    reloadButton->setText(available ? "Recarregar" : "Salvar como…");
    reloadButton->setToolTip(available ? "Ler a versão em disco" : "Gravar uma cópia em outro local");
    reloadButton->setAccessibleName(reloadButton->text());
}

void Window::reloadCurrent() {
    auto *e = current();
    if (e->tab.observed.state != DiskVersion::Present) {
        save(true);
        return;
    }
    if (e->tab.modified && !Style::confirm(this, "Recarregar o arquivo?",
            "A versão em disco substituirá as alterações desta aba.", "Recarregar")) return;
    if (current() != e) return;
    FileData file;
    QString error;
    if (!readFile(e->tab.path, file, error)) {
        Style::notice(this, "Falha ao recarregar", error);
        return;
    }
    e->reload(std::move(file));
    refreshTab(stack->currentIndex());
    feedback->hide();
    goBar->hide();
    updateDiskBar();
    checkpoint();
    e->setFocus();
}

void Window::schedule() {
    if (!autosave.isActive()) autosave.start();
}

Session Window::collect() {
    Session snapshot = settings;
    // Both callers wait for the previous writer before touching its cache.
    for (int i = 0; i < stack->count(); ++i) {
        auto *editor = at(i);
        if (editor->dirty) store.releaseContent(editor->tab.id);
        snapshot.tabs.append(editor->snapshot());
    }
    snapshot.active = qMax(0, stack->currentIndex());
    return snapshot;
}

void Window::backgroundSave() {
    // Only the GUI thread reads Scintilla. A single writer owns the session
    // store while the editor is free to accept more keystrokes.
    if (writer.isRunning()) return schedule();
    writer.setFuture(QtConcurrent::run([this, session = collect()] {
        QString error;
        store.save(session, error);
        return error;
    }));
}

bool Window::checkpoint() {
    autosave.stop();
    writer.waitForFinished();
    // Consume any pending completion before publishing a newer result.
    QCoreApplication::sendPostedEvents(&writer, QEvent::FutureCallOut);
    const bool saved = store.save(collect(), failure);
    updateStatus();
    return saved;
}

void Window::closeEvent(QCloseEvent *event) {
    // Catch a change in the interval between the last scan and closing.
    for (int i = 0; i < stack->count(); ++i) {
        auto *e = at(i);
        if (!e->tab.needsSnapshot()) observe(e, checkDisk(e->tab.path, e->tab.observed));
    }
    if (!checkpoint()) {
        event->ignore();
        Style::notice(this, "A sessão não foi guardada", failure + "\nSalve seu trabalho antes de sair.");
        return;
    }
    event->accept();
}

void Window::closeTab(int i) {
    if (i < 0) return;
    auto *e = at(i);
    if (!e->tab.needsSnapshot()) observe(e, checkDisk(e->tab.path, e->tab.observed));
    if ((e->tab.path.isEmpty() && e->length()) || e->tab.diskChanged() ||
        (!e->tab.path.isEmpty() && e->tab.modified)) {
        activate(i);
        const auto answer = Style::confirmClose(this, e->tab.title, e->tab.path.isEmpty());
        if (current() != e) return;
        if (answer != QMessageBox::Discard && (answer != QMessageBox::Save || !save(false))) return;
    }
    const bool closingActive = current() == e;
    QSignalBlocker block(tabs);
    tabs->removeTab(i);
    tabs->setUsesScrollButtons(tabs->count() > 1);
    stack->removeWidget(e);
    e->deleteLater();
    if (!stack->count()) newDraft();
    else {
        auto &next = at(tabs->currentIndex())->tab;
        if (closingActive && next.path.isEmpty()) next.sidebar = false;
        activate(tabs->currentIndex());
    }
    checkpoint();
}

void Window::buildDraftHints(QAction *openFile, QAction *showPalette) {
    draftHints = new QWidget(stack);
    draftHints->setObjectName("draftHints");
    auto *hints = new QVBoxLayout(draftHints);
    hints->setContentsMargins(0, 0, 0, 0);
    hints->setSpacing(3);
    for (auto *action : {openFile, showPalette}) {
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedSize(276, 36);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setText("  " + QString(action->text()).remove("…"));
        auto *layout = row(button, 10);
        auto *key = new QLabel(action->shortcut().toString(QKeySequence::NativeText));
        key->setAttribute(Qt::WA_TransparentForMouseEvents);
        layout->addStretch();
        layout->addWidget(key, 0, Qt::AlignVCenter);
        hints->addWidget(button);
    }
    draftHints->adjustSize();
    draftHints->hide();
}

void Window::updateDraftHints() {
    auto *e = current();
    const bool visible = e && e->tab.path.isEmpty() && !e->length() &&
                         stack->width() >= draftHints->width() + 24 && stack->height() >= 160;
    if (!visible && draftHints->isHidden()) return;
    if (visible) {
        draftHints->move((stack->width() - draftHints->width()) / 2, (stack->height() - draftHints->height()) / 2);
        draftHints->raise();
    }
    draftHints->setVisible(visible);
}

void Window::rename() {
    if (current()->tab.path.isEmpty()) showPrompt(true);
    else Style::notice(this, "Renomear arquivo", "Use Salvar como… para criar uma cópia com outro nome.");
}

void Window::chooseFiles() {
    open(QFileDialog::getOpenFileNames(this, "Abrir arquivos"));
}

bool Window::save(bool saveAs) {
    auto *e = current();
    auto &t = e->tab;
    auto path = t.path;
    if (saveAs || path.isEmpty()) {
        path = QFileDialog::getSaveFileName(this, "Salvar como", path, {}, nullptr,
                                            QFileDialog::DontConfirmOverwrite);
        if (path.isEmpty() || current() != e) return false;
    }
    for (int i = 0; i < stack->count(); ++i) {
        if (at(i) != e && QFileInfo(at(i)->tab.path) == QFileInfo(path)) {
            Style::notice(this, "Não foi possível salvar", "O destino já está aberto em outra aba.");
            return false;
        }
    }
    const auto content = e->data();
    const auto expected = t.path == path ? t.diskHash : QByteArray();
    QByteArray hash;
    QString error;
    auto result = writeFile(path, content, t.bom, expected, hash, error);
    if (result == WriteResult::Conflict) {
        const auto conflict = checkDisk(path, {});
        if (conflict.state == DiskVersion::Unavailable) {
            Style::notice(this, "Não foi possível salvar", "Não foi possível conferir o destino. Use Salvar como.");
            return false;
        }
        const bool missing = conflict.state == DiskVersion::Missing;
        if (!Style::confirm(this, missing ? "Recriar o arquivo?" : "Sobrescrever o arquivo?",
                            error + "\n" + path, missing ? "Recriar" : "Sobrescrever")) return false;
        if (current() != e || e->data() != content) {
            Style::notice(this, "Não foi possível salvar", "A aba mudou durante a confirmação. Tente novamente.");
            return false;
        }
        result = writeFile(path, content, t.bom, conflict.hash, hash, error);
        if (result == WriteResult::Conflict) error = "O destino mudou novamente. Confira o arquivo antes de salvar.";
    }
    if (result != WriteResult::Saved) {
        Style::notice(this, "Falha ao salvar", error);
        return false;
    }
    const bool changedPath = t.path != path;
    t.path = path;
    t.title = QFileInfo(path).fileName();
    t.diskHash = hash;
    t.observed = {};
    e->keptLocal = false;
    updateDiskBar();
    t.content.clear();
    t.modified = e->dirty = false;
    e->setModified(false);
    if (changedPath) {
        side->follow(path);
        goBar->hide();
        updateDraftHints();
    }
    if (changedPath && content.size() <= 8 * 1024 * 1024) e->setLanguage(Editor::languageFor(path));
    refreshTab(stack->currentIndex());
    checkpoint();
    return true;
}

void Window::zoom(int change) {
    settings.fontSize = change ? qBound(10, settings.fontSize + change, 32) : 15;
    for (int i = 0; i < stack->count(); ++i) at(i)->setSize(settings.fontSize);
    schedule();
}

void Window::goToLine() {
    showPrompt(false);
}

void Window::showPrompt(bool naming) {
    findBar->hide();
    prompt->setText(naming ? "Nome da aba" : "Ir para linha");
    lineNumber->setVisible(!naming);
    lineRange->setVisible(!naming);
    draftName->setVisible(naming);
    applyPrompt->setEnabled(true);
    applyPrompt->setText(naming ? "Renomear  ↵" : "Ir  ↵");
    applyPrompt->setFixedWidth(naming ? 100 : 50);
    applyPrompt->setToolTip(naming ? "Renomear rascunho  ·  Enter" : "Ir para a linha  ·  Enter");
    applyPrompt->setAccessibleName(applyPrompt->toolTip());
    if (naming) {
        draftName->setText(current()->tab.title);
    } else {
        const auto line = current()->SendScintilla(Editor::SCI_LINEFROMPOSITION,
                                                  current()->SendScintilla(Editor::SCI_GETCURRENTPOS));
        lineRange->setText(QString("1 – %1").arg(current()->lines()));
        lineNumber->setText(QString::number(line + 1));
        lineNumber->setStyleSheet({});
    }
    goBar->show();
    auto *field = naming ? draftName : lineNumber;
    field->setFocus();
    field->selectAll();
}

void Window::toggleSearch(bool visible, bool replace) {
    goBar->hide();
    feedback->hide();
    if (visible) expand->setChecked(replace);
    findBar->setVisible(visible);
    if (visible) {
        auto *e = current();
        // QScintilla's selectedText() assumes a single contiguous range.
        const int main = e->SendScintilla(Editor::SCI_GETMAINSELECTION);
        const int start = e->SendScintilla(Editor::SCI_GETSELECTIONNSTART, main);
        const int end = e->SendScintilla(Editor::SCI_GETSELECTIONNEND, main);
        if (end > start && end - start < 512) {
            const auto selection = e->text(start, end);
            if (!selection.contains('\n')) query->setText(selection);
        }
        query->setFocus();
        query->selectAll();
    } else current()->setFocus();
}

void Window::search(SearchAction action) {
    if (query->text().isEmpty()) return toggleSearch(true, expand->isChecked());
    QString message;
    const auto options = Search{query->text(), regex->isChecked(), matchCase->isChecked()};
    const auto count = current()->search(options, action, message, replacement->text());
    if (!count) message = "Nenhuma ocorrência";
    if (count > 0 && action == SearchAction::ReplaceAll)
        message = count == 1 ? "1 substituição" : QString("%1 substituições").arg(count);
    feedback->setStyleSheet("color:" + (count < 0 ? Theme::love : Theme::foam).name());
    feedback->setText(message);
    feedback->setVisible(!message.isEmpty());
    if (!message.isEmpty()) { goBar->hide(); findBar->show(); }
}

void Window::maximize() {
    isMaximized() ? showNormal() : showMaximized();
}

bool Window::eventFilter(QObject *object, QEvent *event) {
    if (object == stack && event->type() == QEvent::Resize) updateDraftHints();
    if (event->type() == QEvent::KeyPress && !palette->isVisible() && (goBar->isVisible() || findBar->isVisible()) &&
        static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape && isActiveWindow()) {
        toggleSearch(false);
        return true;
    }
    if (event->type() == QEvent::MouseButtonDblClick && object == header) {
        maximize();
        return true;
    }
    if (event->type() != QEvent::MouseButtonPress || !windowHandle()) return false;
    auto *widget = qobject_cast<QWidget *>(object);
    auto *mouse = static_cast<QMouseEvent *>(event);
    if (!widget || widget->window() != this) return false;
    if (object == tabs && mouse->button() == Qt::MiddleButton) {
        closeTab(tabs->tabAt(mouse->pos()));
        return true;
    }
    if (mouse->button() != Qt::LeftButton) return false;
    const auto p = mapFromGlobal(mouse->globalPosition().toPoint());
    Qt::Edges edges;
    if (p.x() < 4) edges |= Qt::LeftEdge;
    if (p.x() >= width() - 4) edges |= Qt::RightEdge;
    if (p.y() < 4) edges |= Qt::TopEdge;
    if (p.y() >= height() - 4) edges |= Qt::BottomEdge;
    if (edges && !isMaximized()) return windowHandle()->startSystemResize(edges);
    if (object == header) return windowHandle()->startSystemMove();
    return false;
}

void Window::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls()) event->acceptProposedAction();
}

void Window::dropEvent(QDropEvent *event) {
    QStringList paths;
    for (const auto &url : event->mimeData()->urls())
        if (url.isLocalFile()) paths << url.toLocalFile();
    open(paths);
    event->acceptProposedAction();
}
