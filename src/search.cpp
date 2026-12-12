#include "editor.h"

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <memory>

namespace {
template<class T, void (*Free)(T *)>
using Handle = std::unique_ptr<T, decltype(Free)>;

PCRE2_SPTR pcreBytes(const QByteArray &text) {
    return reinterpret_cast<PCRE2_SPTR>(text.constData());
}

QString detail(int code) {
    PCRE2_UCHAR message[256];
    if (pcre2_get_error_message(code, message, sizeof message) < 0) return QString::number(code);
    return QString::fromUtf8(reinterpret_cast<char *>(message));
}
}

// The editor and PCRE2 both use UTF-8 byte offsets. No UTF-16 offset table
// or copy of the document is needed to move to the next match.
int Editor::search(const Search &options, SearchAction action, QString &error, const QString &replacement) {
    error.clear();
    if (options.query.isEmpty()) return 0;
    const int size = length();
    const bool all = action == SearchAction::ReplaceAll;
    const bool replace = action == SearchAction::Replace;
    const bool backward = action == SearchAction::Previous;
    if (all && size > 32 * 1024 * 1024) {
        error = "Substituir tudo aceita até 32 MiB.";
        return -1;
    }
    const auto pattern = options.query.toUtf8();
    uint32_t flags = PCRE2_UTF | (options.matchCase ? 0 : PCRE2_CASELESS);
    flags |= options.regex ? (PCRE2_MULTILINE | PCRE2_UCP | PCRE2_NEVER_BACKSLASH_C) : PCRE2_LITERAL;
    Handle<pcre2_compile_context, pcre2_compile_context_free> context(
        pcre2_compile_context_create(nullptr), pcre2_compile_context_free);
    pcre2_set_newline(context.get(), PCRE2_NEWLINE_ANYCRLF);
    int code;
    PCRE2_SIZE offset;
    Handle<pcre2_code, pcre2_code_free> re(
        pcre2_compile(pcreBytes(pattern), pattern.size(), flags, &code, &offset, context.get()), pcre2_code_free);
    if (!re) {
        error = QString("Expressão inválida no byte %1. ").arg(offset) + detail(code);
        return -1;
    }
    Handle<pcre2_match_data, pcre2_match_data_free> match(
        pcre2_match_data_create_from_pattern(re.get(), nullptr), pcre2_match_data_free);
    Handle<pcre2_match_context, pcre2_match_context_free> limits(
        pcre2_match_context_create(nullptr), pcre2_match_context_free);
    pcre2_set_match_limit(limits.get(), 1000000);
    pcre2_set_depth_limit(limits.get(), 1000);

    const int start = SendScintilla(SCI_GETSELECTIONSTART), end = SendScintilla(SCI_GETSELECTIONEND);
    const bool sameEmpty = start == end && start == emptyMatch && options.query == emptyPattern && options.regex;
    const bool single = SendScintilla(SCI_GETSELECTIONS) == 1;
    // Do not send any Scintilla messages while reading this pointer.
    const auto text = static_cast<PCRE2_SPTR>(SendScintillaPtrResult(SCI_GETCHARACTERPOINTER));
    auto *span = pcre2_get_ovector_pointer(match.get());
    auto find = [&](int from) {
        if (from > size) return false;
        // Jot only accepts UTF-8. All subsequent offsets are complete code points.
        const int rc = pcre2_match(re.get(), text, size, from, PCRE2_NO_UTF_CHECK, match.get(), limits.get());
        if (rc < 0 && rc != PCRE2_ERROR_NOMATCH) error = "Falha na busca. " + detail(rc);
        return rc >= 0;
    };
    auto advance = [&](int at) {
        if (at + 1 < size && text[at] == '\r' && text[at + 1] == '\n') return at + 2;
        while (++at < size && (text[at] & 0xc0) == 0x80) {}
        return at;
    };
    const bool exact = replace && (start != end || sameEmpty) && single &&
                       find(start) && int(span[0]) == start && int(span[1]) == end;
    if (!error.isEmpty()) return -1;
    if (all || exact) {
        const auto into = replacement.toUtf8();
        uint32_t mode = PCRE2_NO_UTF_CHECK;
        mode |= all ? PCRE2_SUBSTITUTE_GLOBAL : PCRE2_SUBSTITUTE_MATCHED | PCRE2_SUBSTITUTE_REPLACEMENT_ONLY;
        mode |= options.regex ? PCRE2_SUBSTITUTE_EXTENDED | PCRE2_SUBSTITUTE_UNSET_EMPTY : PCRE2_SUBSTITUTE_LITERAL;
        QByteArray result;
        int count;
        constexpr int maxOutput = 64 * 1024 * 1024;
        int capacity = all ? qMin(maxOutput, size + 4096) : 4096;
        for (;;) {
            result.resize(capacity);
            PCRE2_SIZE written = capacity;
            count = pcre2_substitute(re.get(), text, size, all ? 0 : start, mode, match.get(), limits.get(),
                                     pcreBytes(into), into.size(), reinterpret_cast<PCRE2_UCHAR *>(result.data()), &written);
            if (count >= 0) {
                result.resize(written);
                break;
            }
            if (count != PCRE2_ERROR_NOMEMORY || capacity == maxOutput) {
                error = count == PCRE2_ERROR_NOMEMORY ? "A substituição ultrapassa 64 MiB."
                                                      : "Substituição inválida. " + detail(count);
                return -1;
            }
            capacity = qMin(maxOutput, capacity * 2);
        }
        if (!count) return 0;
        if (result.contains('\0') || !result.isValidUtf8()) {
            error = "A substituição precisa gerar texto UTF-8 sem bytes nulos.";
            return -1;
        }
        const int a = all ? 0 : start, b = all ? size : end;
        if (QByteArrayView(reinterpret_cast<const char *>(text + a), b - a) != result)
            replaceRange(a, b, result, false);
        if (!all) {
            SendScintilla(SCI_SETEMPTYSELECTION, a + int(result.size()));
            emptyMatch = start == end ? a + result.size() : -1;
            search(options, SearchAction::Next, error);
        }
        return count;
    }

    int a = -1, b = -1;
    if (backward) {
        // Expressions can span lines or use lookbehind. Keep the last complete
        // match before the selection, wrapping only if there isn't one.
        bool before = false;
        for (int pos = 0; find(pos);) {
            const int left = span[0], right = span[1];
            const bool eligible = right <= start && !(sameEmpty && left == start);
            if (before && !eligible) break;
            before = eligible;
            a = left;
            b = right;
            pos = left == right ? advance(right) : right;
        }
    } else if (find(sameEmpty ? advance(end) : end) || (error.isEmpty() && end > 0 && find(0))) {
        a = span[0];
        b = span[1];
    }
    if (!error.isEmpty()) return -1;
    if (a < 0) return 0;
    emptyMatch = a == b ? a : -1;
    emptyPattern = options.query;
    SendScintilla(SCI_SETSEL, a, b);
    SendScintilla(SCI_SCROLLCARET);
    return 1;
}
