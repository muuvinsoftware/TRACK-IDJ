#pragma once

#include <QListWidget>
#include <QPoint>
#include <QSize>
#include <QWidget>
#include <QWindow>

#include "util/assert.h"

namespace mixxx {

namespace widgethelper {

/// Returns an adjusted upper left point for displaying the popup
/// with the given size on the screen, shifting the popup if it would go off
/// the right or bottom edges of the screen.
QPoint mapPopupToScreen(
        const QWidget& widget,
        const QPoint& popupUpperLeft,
        const QSize& popupSize);

/// Obtains the corresponding window for the given widget.
///
/// Might return nullptr if no window could be determined.
///
/// Adopted from windowForWidget() in qtbase/src/widgets/kernel/qapplication_p.h
QWindow* getWindow(
        const QWidget& widget);

/// Obtains the corresponding screen for the given widget.
///
/// Might return nullptr if no screen could be determined.
inline QScreen* getScreen(
        const QWidget& widget) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    return widget.screen();
#else
    const auto* pWindow = getWindow(widget);
    if (!pWindow && widget.parent()) {
        // The window might still be hidden and invisible. Then we
        // try to obtain the screen from its parent recursively.
        return getScreen(*qobject_cast<QWidget*>(widget.parent()));
    }
    if (!pWindow) {
        // This might happen if the widget is not yet displayed
        return nullptr;
    }
    return pWindow->screen();
#endif
}

/// Obtains the screen for the active application window or the given widget.
///
/// This supports both QWidget and QML top-level windows. A visible widget's
/// screen is used before scanning all top-level windows. Falls back to the
/// primary screen if no application or widget screen is available yet.
QScreen* getScreenForWidgetOrApplication(
        const QWidget& widget);

/// Shows a top-level dialog that has no parent widget over the main window.
///
/// The main window of the QML skins is not a QWidget, so such a dialog had no
/// owner: a click on the library put it behind the maximized application,
/// where it looked gone. It could also open with its lower row of buttons
/// behind the taskbar. Here the main window owns it, and it is moved into the
/// free area of the screen once the window system has placed it.
void showOverApplication(QWidget* pDialog);

/// QSize for stretching a list widget attempting to show entire column
void growListWidget(QListWidget& listWidget, const QWidget& parent);

// Get the base color of a widget, or recursively search the parent tree for one.
//
// Returns QColor(0,0,0) when none is found. As the recursion can go quite deep,
// avoid calling repeatedly, but only when needed, e.g in a showEvent.
QColor findBaseColor(QWidget* pWidget);

} // namespace widgethelper

} // namespace mixxx
