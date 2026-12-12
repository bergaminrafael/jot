#include "editor.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

void Editor::formatPython(std::function<void(const QString &)> report) {
    if (formatting) return;
    if (SendScintilla(SCI_GETSELECTIONS) != 1)
        return report("Use uma única seleção para formatar Python.");
    if (length() > 8 * 1024 * 1024)
        return report("O Ruff recebe a aba inteira, limitada a 8 MiB.");

    auto program = QStandardPaths::findExecutable("ruff");
    if (program.isEmpty())
        program = QStandardPaths::findExecutable("ruff", {QDir::home().filePath(".local/bin")});
    if (program.isEmpty())
        return report("Ruff não encontrado. Disponibilize o comando ruff no PATH ou em ~/.local/bin.");

    const QString path = tab.path;
    const bool draft = path.isEmpty();
    QStringList arguments{"format", "--no-cache", "--stdin-filename", draft ? "rascunho.py" : path};
    if (draft) arguments << "--isolated";
    if (tab.indent) {
        arguments << "--config" << QString("indent-width=%1").arg(tab.indent)
                  << "--config" << "format.indent-style=\"space\"";
    }
    if (hasSelectedText()) {
        // Ruff counts Unicode code points, including a tab as a single column.
        auto point = [this](int pos) {
            const auto row = SendScintilla(SCI_LINEFROMPOSITION, pos);
            const auto start = SendScintilla(SCI_POSITIONFROMLINE, row);
            return QString("%1:%2").arg(row + 1).arg(SendScintilla(SCI_COUNTCHARACTERS, start, pos) + 1);
        };
        arguments << "--range" << point(SendScintilla(SCI_GETSELECTIONSTART)) + "-" +
                                  point(SendScintilla(SCI_GETSELECTIONEND));
    }
    arguments << "-";

    const auto input = data();
    auto *process = new QProcess(this);
    formatting = true;
    if (!draft) process->setWorkingDirectory(QFileInfo(path).absolutePath());
    auto *timer = new QTimer(process);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, process, &QProcess::kill);
    connect(process, &QProcess::errorOccurred, this, [this, process, report](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        formatting = false;
        process->deleteLater();
        report("Não foi possível iniciar o Ruff. " + process->errorString());
    });
    connect(process, &QProcess::readyReadStandardOutput, process, [process] {
        if (process->bytesAvailable() > 32 * 1024 * 1024) process->kill();
    });
    connect(process, &QProcess::finished, this, [this, process, timer, path, input, report](int code, QProcess::ExitStatus status) {
        formatting = false;
        process->deleteLater();
        if (!timer->isActive()) return report("O Ruff excedeu o limite de 10 segundos.");
        timer->stop();
        if (process->bytesAvailable() > 32 * 1024 * 1024)
            return report("A saída do Ruff excedeu 32 MiB.");
        if (code || status != QProcess::NormalExit) {
            const auto detail = QString::fromUtf8(process->readAllStandardError().left(1500)).trimmed();
            return report("O Ruff não conseguiu formatar o código.\n" + detail);
        }
        const auto output = process->readAllStandardOutput();
        if (output == input) return;
        if (output.contains('\0') || !output.isValidUtf8() || (output.isEmpty() && !input.trimmed().isEmpty()))
            return report("O Ruff não retornou texto válido. O conteúdo foi mantido.");
        if (tab.path != path || data() != input)
            return report("O texto mudou durante a formatação. Execute o Ruff novamente.");
        int line, column;
        getCursorPosition(&line, &column);
        const int first = firstVisibleLine();
        replaceRange(0, input.size(), output, false);
        line = qMin(line, lines() - 1);
        const auto start = SendScintilla(SCI_POSITIONFROMLINE, line);
        const auto end = SendScintilla(SCI_GETLINEENDPOSITION, line);
        setCursorPosition(line, qMin(column, int(SendScintilla(SCI_COUNTCHARACTERS, start, end))));
        setFirstVisibleLine(first);
    });
    timer->start(10000);
    process->start(program, arguments);
    process->write(input);
    process->closeWriteChannel();
}
