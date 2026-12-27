#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QList>
#include <QPixmap>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QWidget>
#include <memory>

class ControlProxy;
class LibraryControl;
class ControlPushButton;
class QAbstractItemView;
class QHeaderView;
class QScrollBar;
class WLibrary;
class WLibrarySidebar;
class WSearchLineEdit;

namespace mixxx {
namespace qml {

class QmlLegacyLibraryItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(LegacyLibraryItem)
    /// Additional Qt style sheet applied on top of the default library style,
    /// so QML skins can restyle the embedded library.
    Q_PROPERTY(QString extraStyleSheet READ extraStyleSheet WRITE setExtraStyleSheet
                    NOTIFY extraStyleSheetChanged)
    /// Text shown at the right end of the horizontal scroll bar of the
    /// track list (the tracks shown and their length); empty hides it.
    Q_PROPERTY(QString scrollBarText READ scrollBarText WRITE setScrollBarText
                    NOTIFY scrollBarTextChanged)
    /// Hides the sidebar (search and folders) at once, without restyling
    /// the whole library, so it follows the controller keys without delay.
    Q_PROPERTY(bool sidebarHidden READ sidebarHidden WRITE setSidebarHidden
                    NOTIFY sidebarHiddenChanged)
    /// Colors of the lows, mids and highs of the overview column, drawn as
    /// solid layers like the waveforms of the decks; empty keeps the built-in
    /// look.
    Q_PROPERTY(QList<QColor> overviewColors READ overviewColors WRITE setOverviewColors
                    NOTIFY overviewColorsChanged)
    /// "prism", "horizon" or "comet": the overview column in this look, like
    /// the decks; empty keeps the overview colors.
    Q_PROPERTY(QString overviewLook READ overviewLook WRITE setOverviewLook
                    NOTIFY overviewLookChanged)
    /// Folder (local path) with the skin's own icons of the library
    /// sections; empty keeps the built-in icons.
    Q_PROPERTY(QString sidebarIconDirectory READ sidebarIconDirectory WRITE
                    setSidebarIconDirectory NOTIFY sidebarIconDirectoryChanged)

  public:
    explicit QmlLegacyLibraryItem(QQuickItem* pParent = nullptr);
    ~QmlLegacyLibraryItem() override;

    void paint(QPainter* pPainter) override;
    Q_INVOKABLE void focusSearch();

    QString extraStyleSheet() const {
        return m_extraStyleSheet;
    }
    void setExtraStyleSheet(const QString& styleSheet);

    QString scrollBarText() const {
        return m_scrollBarText;
    }
    void setScrollBarText(const QString& text);

    bool sidebarHidden() const {
        return m_sidebarHidden;
    }
    void setSidebarHidden(bool hidden);

    QList<QColor> overviewColors() const {
        return m_overviewColors;
    }
    void setOverviewColors(const QList<QColor>& colors);

    QString overviewLook() const {
        return m_overviewLook;
    }
    void setOverviewLook(const QString& look);

    QString sidebarIconDirectory() const {
        return m_sidebarIconDirectory;
    }
    void setSidebarIconDirectory(const QString& directory);

  signals:
    void extraStyleSheetChanged();
    void scrollBarTextChanged();
    void sidebarHiddenChanged();
    void sidebarIconDirectoryChanged();
    void overviewColorsChanged();
    void overviewLookChanged();

  protected:
    void mousePressEvent(QMouseEvent* pEvent) override;
    void mouseReleaseEvent(QMouseEvent* pEvent) override;
    void mouseMoveEvent(QMouseEvent* pEvent) override;
    void mouseDoubleClickEvent(QMouseEvent* pEvent) override;
    void mouseUngrabEvent() override;
    void wheelEvent(QWheelEvent* pEvent) override;

    void hoverEnterEvent(QHoverEvent* pEvent) override;
    void hoverMoveEvent(QHoverEvent* pEvent) override;
    void hoverLeaveEvent(QHoverEvent* pEvent) override;

    void keyPressEvent(QKeyEvent* pEvent) override;
    void keyReleaseEvent(QKeyEvent* pEvent) override;

    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void componentComplete() override;
    void updatePolish() override;

  private:
    void updateWidgetSize();
    void renderOffscreen();
    void applyLegacyStylesheet();
    void initializeOverviewTypeControl();
    void applyLegacySearchBoxSkinConfiguration();
    void applyLegacyLibrarySkinConfiguration();
    void enableEmbeddedWidgetInputTracking();
    QWidget* widgetAtRootPos(const QPoint& rootPos) const;
    QAbstractItemView* parentItemView(QWidget* pWidget) const;
    QHeaderView* parentHeaderView(QWidget* pWidget) const;
    QWidget* eventTargetFor(QWidget* pWidget) const;
    QWidget* contextMenuTargetFor(QWidget* pWidget) const;
    bool isHeaderResizeHandle(QHeaderView* pHeader, const QPoint& rootPos) const;
    void maybeApplyHeaderSortFallback(QHeaderView* pHeader, const QPoint& rootPos);
    bool sendMouseToWidget(QMouseEvent* pEvent, QWidget* pTarget);
    void sendSyntheticMouseMoveToWidget(QWidget* pTarget,
            const QPoint& rootPos,
            const QPointF& globalPos,
            Qt::KeyboardModifiers modifiers,
            Qt::MouseButtons buttons = Qt::NoButton);
    bool sendWheelToWidget(QWheelEvent* pEvent);
    bool sendHoverToWidget(QHoverEvent* pEvent);
    void scheduleToolTip(QWidget* pTarget, const QPoint& rootPos);
    void cancelToolTip();
    void showPendingToolTip();
    QString toolTipTextForTarget(QWidget* pTarget, const QPoint& rootPos) const;
    QPoint mapToGlobalScreen(const QPoint& rootPos) const;
    void syncRootWidgetGlobalPosition();
    bool sendContextMenuToWidget(QMouseEvent* pEvent, QWidget* pTarget);
    void updateHoverTarget(QWidget* pTarget,
            const QPoint& rootPos,
            Qt::KeyboardModifiers modifiers);
    void syncCursorFromWidget(QWidget* pTarget, const QPoint& rootPos);
    void repaintEmbeddedViews();
    void repolishEmbeddedWidgets();
    void applyLegacyScrollbarStyles();
    void applyLegacyScrollbarStyle(QScrollBar* pScrollBar);
    void applyScrollBarText();
    void applyLegacyTableViewBridgeOptions();
    void applyLegacyColorPickerBridgeOptions();
    void connectSortBypass();
    void requestRender();
    void installEmbeddedWidgetEventFilters();
    void connectEmbeddedWidgetUpdateSignals();
    void syncEmbeddedTableGeometry(QAbstractItemView* pView);
    void updateEmbeddedFocus(QWidget* pTarget, Qt::FocusReason reason);

    bool eventFilter(QObject* pWatched, QEvent* pEvent) override;

    enum class HeaderInteraction {
        None,
        Resize,
        MoveCandidate,
        MoveActive,
    };

    void startHeaderInteraction(QWidget* pTarget, const QPoint& rootPos);
    bool shouldForwardHeaderMove(QWidget* pTarget, const QPoint& rootPos);
    void resetHeaderInteraction(bool stopAutoScroll = false);
    void startBridgeAutoScroll();
    void stopBridgeAutoScroll();
    void doBridgeAutoScroll();

    std::unique_ptr<QWidget> m_pRootWidget;
    QString m_extraStyleSheet;
    QString m_scrollBarText;
    bool m_sidebarHidden = false;
    QString m_sidebarIconDirectory;
    QList<QColor> m_overviewColors;
    QString m_overviewLook;

    // Non-owning pointers (owned by m_pRootWidget's widget tree)
    WLibrary* m_pLibraryWidget = nullptr;
    WLibrarySidebar* m_pSidebar = nullptr;
    QWidget* m_pSidebarPage = nullptr;
    WSearchLineEdit* m_pSearchLineEdit = nullptr;

    // Track the offscreen QWidget mouse state explicitly. Since the visible
    // native window is QQuickWindow, QWidget's implicit grab/cursor machinery
    // cannot escape the hidden widget tree on its own.
    QPointer<QWidget> m_pPressedWidget;
    QPointer<QWidget> m_pGrabbedWidget;
    // Qt Quick re-delivers the hover position after every frame; only a real
    // mouse movement may re-render the widget tree
    QPointF m_lastHoverPosition{-1.0, -1.0};
    QPointer<QWidget> m_pLastHoverWidget;
    QPointer<QHeaderView> m_pPressedHeader;
    QPointF m_lastHoverRootPos;
    QPoint m_pressRootPos;
    int m_pressedHeaderSection = -1;
    int m_pressedHeaderSortSection = -1;
    Qt::SortOrder m_pressedHeaderSortOrder = Qt::AscendingOrder;
    Qt::MouseButtons m_pressedButtons = Qt::NoButton;
    HeaderInteraction m_headerInteraction = HeaderInteraction::None;
    QPoint m_lastForwardedHeaderMoveRootPos;
    // Bridge-owned autoscroll for header column moves. Qt's native
    // QHeaderView autoscroll cannot work in an offscreen widget because
    // doAutoScroll() never updates draggedPosition for MoveSection state
    // and depends on continuous OS mouse-drag events the bridge does not
    // receive.  We disable native autoscroll and run our own timer that
    // scrolls the pParent table's scrollbar and sends a synthetic mouse
    // move to keep the header's section-move state in sync.
    QTimer m_headerAutoScrollTimer;
    int m_headerAutoScrollCount = 0;

    // Track which embedded widget has "keyboard focus". Since the offscreen
    // widget tree can never gain real focus (WA_DontShowOnScreen), we
    // synthesize FocusIn/FocusOut events manually.
    QPointer<QWidget> m_pFocusedWidget;
    QPointer<LibraryControl> m_pLibraryControl;

    // Qt normally creates delayed QHelpEvents for visible QWidget trees. The
    // embedded library is hidden and painted into QML, so the bridge owns that
    // tooltip wake-up path explicitly.
    QTimer m_toolTipTimer;
    // Rendering the widget tree blocks the GUI thread; rate limit it so model
    // updates during playback don't steal frames from the waveforms.
    QTimer m_renderThrottleTimer;
    QElapsedTimer m_lastRenderTimer;
    QPointer<QWidget> m_pToolTipTarget;
    QPoint m_toolTipRootPos;
    QString m_toolTipText;

    std::unique_ptr<ControlProxy> m_pPreviewDeckPlay;
    std::unique_ptr<ControlProxy> m_pPreviewDeckTrackLoaded;

    // Owns the [Waveform],WaveformOverviewType ControlPushButton that is
    // normally created by DlgPrefWaveform. In QML mode that dialog does not
    // exist, so we create and own the CO here so that OverviewDelegate can
    // read the correct overview type (RGB by default).
    std::unique_ptr<ControlPushButton> m_pOverviewTypeControl;
    QPixmap m_offscreenPixmap;
    bool m_isRendering = false;
    bool m_componentComplete = false; // gates rendering until QML component is constructed
    bool m_isDirty = false;           // true only when content has actually changed
};

} // namespace qml
} // namespace mixxx
