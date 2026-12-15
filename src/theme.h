#pragma once

#include <QColor>

// Rosé Pine (main) — https://rosepinetheme.com/en/palette/
namespace Theme {
inline const QColor base("#191724");
inline const QColor surface("#1f1d2e");
inline const QColor overlay("#26233a");
inline const QColor muted("#6e6a86");
inline const QColor subtle("#908caa");
inline const QColor text("#e0def4");
inline const QColor love("#eb6f92");
inline const QColor gold("#f6c177");
inline const QColor rose("#ebbcba");
inline const QColor pine("#31748f");
inline const QColor foam("#9ccfd8");
inline const QColor iris("#c4a7e7");
inline const QColor highlightLow("#21202e");
inline const QColor highlightMed("#403d52");
inline const QColor highlightHigh("#524f67");

// Scintilla line markers require opaque colours. Keep the text legible
// by compositing large areas against the editor background.
inline QColor tint(const QColor &accent, int percent) {
    auto mix = [percent](int bg, int fg) { return (bg * (100 - percent) + fg * percent) / 100; };
    return QColor(mix(base.red(), accent.red()), mix(base.green(), accent.green()),
                  mix(base.blue(), accent.blue()));
}
}
