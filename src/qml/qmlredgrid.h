#pragma once

#include <QQuickItem>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace mixxx {
namespace qml {

/// REDGRID by Muuvin Software inside TRACK IDJ: the area of the window where the
/// REDGRID module is shown (tab "REDGRID" of the top bar, like the
/// preparation view of other DJ apps). REDGRID runs as its own program
/// (redgrid\REDGRID.exe next to TRACK IDJ.exe) and its window is placed inside
/// this item. The colors of the current skin go to REDGRID, and everything it
/// adjusts (beat grids, cues, loops, key, grid lock, crates) is applied here
/// through the track objects of TRACK IDJ, so it works at once, also on the track
/// loaded in a deck.
class QmlRedgridView : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QVariantMap theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(bool available READ available CONSTANT)
    QML_NAMED_ELEMENT(RedgridView)

  public:
    explicit QmlRedgridView(QQuickItem* pParent = nullptr);
    ~QmlRedgridView() override;

    bool active() const {
        return m_active;
    }
    void setActive(bool active);
    QVariantMap theme() const {
        return m_theme;
    }
    void setTheme(const QVariantMap& theme);
    /// REDGRID is installed with TRACK IDJ
    bool available() const;

  signals:
    void activeChanged();
    void themeChanged();

  protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

  private:
    void updatePlacement();

    bool m_active{false};
    QVariantMap m_theme;
};

} // namespace qml
} // namespace mixxx
