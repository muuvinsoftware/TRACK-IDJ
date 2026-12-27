#pragma once

#include <QBasicTimer>
#include <QModelIndex>
#include <QSet>
#include <QString>
#include <QTreeView>

#include "library/library_decl.h"
#include "widget/wbasewidget.h"

class LibraryFeature;
class QPoint;

class WLibrarySidebar : public QTreeView, public WBaseWidget {
    Q_OBJECT
  public:
    explicit WLibrarySidebar(QWidget* parent = nullptr);

    void contextMenuEvent(QContextMenuEvent* pEvent) override;
    void dragMoveEvent(QDragMoveEvent* pEvent) override;
    void dragEnterEvent(QDragEnterEvent* pEvent) override;
    void dragLeaveEvent(QDragLeaveEvent* pEvent) override;
    void dropEvent(QDropEvent* pEvent) override;
    void keyPressEvent(QKeyEvent* pEvent) override;
    void mousePressEvent(QMouseEvent* pEvent) override;
    void focusInEvent(QFocusEvent* pEvent) override;
    void timerEvent(QTimerEvent* pEvent) override;
    void setModel(QAbstractItemModel* pModel) override;
    void toggleSelectedItem();
    void renameSelectedItem();
    bool isLeafNodeSelected();
    bool isChildIndexSelected(const QModelIndex& index);
    bool isFeatureRootIndexSelected(LibraryFeature* pFeature);
    /// Identifies an item by the chain of its labels
    static QString itemPath(const QModelIndex& index);
    /// Selects and opens the item with that path. False when it is gone.
    bool activatePath(const QString& path);

  public slots:
    void selectIndex(const QModelIndex& index, bool scrollToIndex = true);
    void selectChildIndex(const QModelIndex&, bool selectItem = true);
    void slotSetFont(const QFont& font);
    void slotSetExpandOnHoverDelay(int delay);

  signals:
    void rightClicked(const QPoint&, const QModelIndex&);
    void renameItem(const QModelIndex&);
    void deleteItem(const QModelIndex&);
    FocusWidget setLibraryFocus(FocusWidget newFocus,
            Qt::FocusReason focusReason = Qt::OtherFocusReason);

  protected:
    bool event(QEvent* pEvent) override;

  private:
    void focusSelectedIndex();
    QModelIndex selectedIndex();

    void toggleDragHoverPropertyAndUpdateStyle(bool enabled);
    void resetHoverIndexAndDragMoveResult();

    // Keep the folders the user opened (and the selection) when a library
    // feature rebuilds its tree, e.g. the smart crates after each analysed
    // track. A model reset would otherwise collapse the whole sidebar.
    void saveTreeState();
    void restoreTreeState();
    void collectExpanded(const QModelIndex& parent);
    void expandSaved(const QModelIndex& parent, QModelIndex* pSelected);

    QSet<QString> m_savedExpandedPaths;
    QString m_savedSelectedPath;
    int m_savedScrollValue;
    bool m_treeStateSaved;

    QBasicTimer m_expandTimer;
    int m_hoverExpandDelay;
    QModelIndex m_hoverIndex;
    bool m_lastDragMoveAccepted;
};
