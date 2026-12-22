#pragma once

#include <memory>
#include <vector>

#include "library/tabledelegates/checkboxdelegate.h"

class PollingControlProxy;
class QTimer;

class BPMDelegate : public CheckboxDelegate {
    Q_OBJECT
  public:
    explicit BPMDelegate(QTableView* pTableView);
    ~BPMDelegate() override;

    // The BPM and, next to it, how the track fits the deck that plays now
    // (1:1, 3:2, 4:3, ... or no fit), like the sync would play it
    void paintItem(QPainter* painter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override;

    bool helpEvent(QHelpEvent* pEvent,
            QAbstractItemView* pView,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) override;

  private:
    struct Fit {
        bool shown = false;
        bool fits = false;
        QString ratio;
        double targetBpm = 0.0;
        double change = 0.0;
        int deck = 0;
        double referenceBpm = 0.0;
    };
    struct Deck {
        std::unique_ptr<PollingControlProxy> pPlay;
        std::unique_ptr<PollingControlProxy> pVolume;
        std::unique_ptr<PollingControlProxy> pBpm;
    };

    // The deck that plays now (the loudest one if several play) and its BPM
    void reference(int* pDeck, double* pBpm) const;
    Fit fitOf(const QModelIndex& index) const;
    void slotRefresh();

    QItemEditorFactory* m_pFactory;
    std::vector<Deck> m_decks;
    QTimer* m_pRefreshTimer;
    int m_shownDeck = 0;
    double m_shownBpm = 0.0;
    mutable bool m_widened = false;
};
