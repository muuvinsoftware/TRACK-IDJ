#include "util/widgethelper.h"

#include <QApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QStyle>
#include <QTimer>
#include <QWindow>

#include "util/math.h"

namespace mixxx {

namespace widgethelper {

namespace {

QScreen* screenForVisibleWindow(QWindow* pWindow) {
    if (!pWindow || !pWindow->isVisible()) {
        return nullptr;
    }

    switch (pWindow->type()) {
    case Qt::Popup:
    case Qt::ToolTip:
    case Qt::SplashScreen:
        return nullptr;
    default:
        break;
    }

    return pWindow->screen();
}

} // namespace

QPoint mapPopupToScreen(
        const QWidget& widget,
        const QPoint& popupUpperLeft,
        const QSize& popupSize) {
    const auto* const pScreen = getScreen(widget);
    VERIFY_OR_DEBUG_ASSERT(pScreen) {
        // This should never fail
        return popupUpperLeft;
    }

    // the screen geometry is the physical screen of the virtual desktop
    // this will be offset by it's top and left starting points
    const auto screenSize = pScreen->geometry();

    // math_clamp() cannot be used, because if the dimensions of
    // the popup menu are greater than the screen size a debug
    // assertion would be triggered!
    const auto adjustedX = math_max(0,
            math_min(
                    popupUpperLeft.x(),
                    screenSize.right() - popupSize.width()));
    const auto adjustedY = math_max(0,
            math_min(
                    popupUpperLeft.y(),
                    screenSize.bottom() - popupSize.height()));
    return QPoint(adjustedX, adjustedY);
}

QWindow* getWindow(
        const QWidget& widget) {
    if (auto* window = widget.windowHandle()) {
        return window;
    }
    if (auto* nativeParent = widget.nativeParentWidget()) {
        return nativeParent->windowHandle();
    }
    return nullptr;
}

QScreen* getScreenForWidgetOrApplication(
        const QWidget& widget) {
    VERIFY_OR_DEBUG_ASSERT(qGuiApp) {
        return nullptr;
    }

    if (QScreen* pScreen = screenForVisibleWindow(qGuiApp->focusWindow())) {
        return pScreen;
    }

    if (QWidget* pActiveWindow = QApplication::activeWindow()) {
        if (QScreen* pScreen = getScreen(*pActiveWindow)) {
            return pScreen;
        }
    }

    if (widget.isVisible()) {
        if (QScreen* pScreen = getScreen(widget)) {
            return pScreen;
        }
    }

    const QWindowList topLevelWindows = qGuiApp->topLevelWindows();
    for (QWindow* pWindow : topLevelWindows) {
        if (QScreen* pScreen = screenForVisibleWindow(pWindow)) {
            return pScreen;
        }
    }

    if (QScreen* pScreen = getScreen(widget)) {
        return pScreen;
    }

    QScreen* pScreen = qGuiApp->primaryScreen();
    VERIFY_OR_DEBUG_ASSERT(pScreen) {
        return nullptr;
    }
    qWarning() << "Unable to detect an application window screen. "
                  "Using primary screen"
               << pScreen->name();
    return pScreen;
}

void showOverApplication(QWidget* pDialog) {
    VERIFY_OR_DEBUG_ASSERT(pDialog && qGuiApp) {
        return;
    }
    if (!pDialog->parentWidget()) {
        // Creates the native window, which has to exist to get an owner
        pDialog->winId();
        QWindow* pOwner = nullptr;
        const QWindowList topLevelWindows = qGuiApp->topLevelWindows();
        for (QWindow* pWindow : topLevelWindows) {
            if (!pWindow->inherits("QQuickWindow") || !screenForVisibleWindow(pWindow)) {
                continue;
            }
            // The main window is the biggest one
            if (!pOwner || pWindow->width() * pWindow->height() >
                            pOwner->width() * pOwner->height()) {
                pOwner = pWindow;
            }
        }
        if (pOwner && pDialog->windowHandle()) {
            pDialog->windowHandle()->setTransientParent(pOwner);
        }
    }
    pDialog->show();
    pDialog->raise();
    pDialog->activateWindow();
    // The final place and frame are only known after the window was shown
    QTimer::singleShot(0, pDialog, [pDialog] {
        const QScreen* pScreen = getScreen(*pDialog);
        if (!pScreen || !pDialog->isVisible()) {
            return;
        }
        QRect available = pScreen->availableGeometry();
        // A taskbar that hides itself takes no room, but comes back over
        // the lower edge
        constexpr int kHiddenTaskbarHeight = 56;
        if (available.bottom() == pScreen->geometry().bottom()) {
            available.setBottom(available.bottom() - kHiddenTaskbarHeight);
        }
        const QRect frame = pDialog->frameGeometry();
        const int x = math_max(available.left(),
                math_min(frame.left(), available.right() + 1 - frame.width()));
        const int y = math_max(available.top(),
                math_min(frame.top(), available.bottom() + 1 - frame.height()));
        if (QPoint(x, y) != frame.topLeft()) {
            pDialog->move(x, y);
        }
    });
}

void growListWidget(QListWidget& listWidget, const QWidget& parent) {
    // Try to display all files and the complete file locations to avoid
    // horizontal scrolling.
    // Get the screen dimensions
    QScreen* const pScreen = getScreen(parent);
    QSize screenSpace;
    VERIFY_OR_DEBUG_ASSERT(pScreen) {
        qWarning() << "Screen not detected. Assuming screen size of 800x600px.";
        screenSpace = QSize(800, 600);
    }
    else {
        screenSpace = pScreen->size();
    }
    // Calculate the dimensions of the file list to show all.
    int margin = 2 * listWidget.frameWidth() +
            listWidget.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    int minW = listWidget.sizeHintForColumn(0) + margin;
    int minH = listWidget.sizeHintForRow(0) * listWidget.count() + margin;
    // The file list should fit into the window, but clamp to 75% of screen size
    // so (hoepfully) the entire containing dialog is visible even if there are
    // toolbars at the screen edges
    int newW = std::min(minW, static_cast<int>(screenSpace.width() * 0.75));
    int newH = std::min(minH, static_cast<int>(screenSpace.height() * 0.75));
    // Apply new size
    if (newW > 0 && newH > 0) {
        listWidget.setMinimumSize(newW, newH);
    }
}

// get the base color of a widget, or recursively search the parent tree for one
QColor findBaseColor(QWidget* pWidget) {
    while (pWidget) {
        if (pWidget->palette().isBrushSet(QPalette::Normal, QPalette::Base)) {
            return pWidget->palette().color(QPalette::Base);
        }
        pWidget = qobject_cast<QWidget*>(pWidget->parent());
    }
    return QColor(0, 0, 0);
}

} // namespace widgethelper

} // namespace mixxx
