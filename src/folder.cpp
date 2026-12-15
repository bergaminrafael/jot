#include "folder.h"
#include "editor.h"
#include "style.h"

#include <QFileDialog>
#include <QFileSystemModel>
#include <QListView>
#include <QLabel>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
class Files final : public QFileSystemModel {
public:
    using QFileSystemModel::QFileSystemModel;
    QVariant data(const QModelIndex &index, int role) const override {
        if (role == Qt::DecorationRole)
            return isDir(index) ? Style::icon("folder", Theme::gold)
                                : Style::fileIcon(Editor::languageFor(fileName(index)));
        if (role == Qt::ToolTipRole) return filePath(index);
        return QFileSystemModel::data(index, role);
    }
};
}

Folder::Folder(QWidget *parent) : QWidget(parent) {
    setObjectName("sidebar");
    setMinimumWidth(160);
    setMaximumWidth(2000);
    auto *rail = new QVBoxLayout(this);
    rail->setContentsMargins(8, 7, 8, 8);
    rail->setSpacing(5);
    auto *bar = new QHBoxLayout;
    title = Style::button("folder", "Escolher pasta");
    title->setObjectName("directory");
    title->setText("Escolher pasta…");
    title->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    title->setMinimumWidth(0);
    title->setMaximumWidth(QWIDGETSIZE_MAX);
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    up = Style::button("up", "Pasta superior  ·  Backspace");
    up->setEnabled(false);
    bar->addWidget(title, 1);
    bar->addWidget(up);
    rail->addLayout(bar);

    model = new Files(this);
    model->setReadOnly(true);
    model->setOption(QFileSystemModel::DontUseCustomDirectoryIcons);
    model->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden);
    model->sort(0);
    view = new QListView;
    view->setIconSize({16,16});
    view->setUniformItemSizes(true);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setTextElideMode(Qt::ElideMiddle);
    rail->addWidget(view);
    auto *overlay = new QVBoxLayout(view->viewport());
    overlay->setContentsMargins(10, 8, 10, 0);
    empty = new QLabel;
    empty->setObjectName("folderHint");
    empty->setWordWrap(true);
    empty->setAttribute(Qt::WA_TransparentForMouseEvents);
    overlay->addWidget(empty);
    overlay->addStretch();
    view->setEnabled(false);
    connect(title, &QToolButton::clicked, this, [this] {
        const auto path = QFileDialog::getExistingDirectory(this, "Escolher pasta", directory);
        if (!path.isEmpty()) browse(path);
    });
    connect(up, &QToolButton::clicked, this, [this] {
        QDir parent(directory);
        if (parent.cdUp()) browse(parent.absolutePath());
    });
    new QShortcut(QKeySequence(Qt::Key_Backspace), view, [this] { up->click(); }, Qt::WidgetShortcut);
    auto visit = [this](const QModelIndex &index) {
        if (!index.isValid()) return;
        if (model->isDir(index)) browse(model->filePath(index));
        else emit openFile(model->filePath(index));
    };
    connect(view, &QListView::clicked, this, visit);
    new QShortcut(QKeySequence(Qt::Key_Return), view, [this, visit] { visit(view->currentIndex()); },
                  Qt::WidgetShortcut);
    connect(model, &QFileSystemModel::directoryLoaded, this, [this](const QString &path) {
        if (path != directory) return;
        selectActive();
        updateEmpty();
    });
    connect(model, &QFileSystemModel::rowsInserted, this, &Folder::updateEmpty);
    connect(model, &QFileSystemModel::rowsRemoved, this, &Folder::updateEmpty);
}

void Folder::follow(const QString &file) {
    activeFile = file;
    if (!file.isEmpty()) directory = QFileInfo(file).absolutePath();
    if (isVisible()) browse(directory);
}

void Folder::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    browse(directory);
}

void Folder::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    updateTitle();
}

void Folder::updateTitle() {
    if (directory.isEmpty()) return;
    const QDir dir(directory);
    const auto name = dir.isRoot() ? directory : dir.dirName();
    title->setText(title->fontMetrics().elidedText(name, Qt::ElideMiddle, title->width() - 40).replace("&", "&&"));
}

void Folder::updateEmpty() {
    if (directory.isEmpty()) empty->setText("Abra um arquivo ou escolha uma pasta acima.");
    else if (!view->model() || !view->rootIndex().isValid()) empty->setText("Pasta indisponível. Escolha outra pasta acima.");
    else if (!model->rowCount(view->rootIndex())) empty->setText("Esta pasta está vazia.");
    else return empty->hide();
    empty->show();
}

void Folder::browse(const QString &path) {
    if (path.isEmpty()) return updateEmpty();
    directory = path;
    const QDir dir(path);
    up->setEnabled(!dir.isRoot());
    updateTitle();
    title->setToolTip(path + "\nEscolher pasta…");
    if (!dir.exists()) {
        view->setModel(nullptr);
        view->setEnabled(false);
        updateEmpty();
        title->setToolTip(path + "\nPasta indisponível. Escolher outra pasta…");
        return;
    }
    const auto root = model->setRootPath(path);
    if (!view->model()) view->setModel(model);
    view->setRootIndex(root);
    view->setEnabled(root.isValid());
    selectActive();
    updateEmpty();
}

void Folder::selectActive() {
    const auto index = activeFile.isEmpty() || QFileInfo(activeFile).absolutePath() != directory
                       ? QModelIndex() : model->index(activeFile);
    view->setCurrentIndex(index);
    if (index.isValid()) view->scrollTo(index);
    else view->clearSelection();
}
