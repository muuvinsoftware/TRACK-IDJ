#include "library/tabledelegates/bpmdelegate.h"

#include <QAbstractItemView>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QHelpEvent>
#include <QItemEditorCreatorBase>
#include <QItemEditorFactory>
#include <QPainter>
#include <QPainterPath>
#include <QTableView>
#include <QTimer>
#include <QToolTip>
#include <cmath>

#include "control/pollingcontrolproxy.h"
#include "engine/sync/autosync.h"
#include "moc_bpmdelegate.cpp"

namespace {

// Decks looked at for the fit (the TRACK IDJ skins have up to 4)
constexpr int kMaxDecks = 4;
// Width of the fit badge and the room around it
constexpr int kBadgeWidth = 30;
constexpr int kBadgeMargin = 3;
// The BPM column is made this wide once, so the badge has its room next to
// the BPM (the user can still resize it)
constexpr int kWidenedColumn = 104;

QString ratioName(double factor) {
    if (factor == 1.0) {
        return QStringLiteral("1:1");
    }
    if (factor == 0.5) {
        return QStringLiteral("1:2");
    }
    if (factor == 2.0) {
        return QStringLiteral("2:1");
    }
    if (std::abs(factor - 2.0 / 3.0) < 1e-9) {
        return QStringLiteral("2:3");
    }
    if (std::abs(factor - 1.5) < 1e-9) {
        return QStringLiteral("3:2");
    }
    if (std::abs(factor - 3.0 / 4.0) < 1e-9) {
        return QStringLiteral("3:4");
    }
    if (std::abs(factor - 4.0 / 3.0) < 1e-9) {
        return QStringLiteral("4:3");
    }
    return QString::number(factor, 'f', 2);
}

} // namespace

// We override the typical QDoubleSpinBox editor by registering this class with
// a QItemEditorFactory for the BPMDelegate.
class BpmEditorCreator : public QItemEditorCreatorBase {
  public:
    BpmEditorCreator() {}
    ~BpmEditorCreator() override {
    }

    QWidget* createWidget(QWidget* parent) const override {
        QDoubleSpinBox* pBpmSpinbox = new QDoubleSpinBox(parent);
        pBpmSpinbox->setFrame(false);
        pBpmSpinbox->setMinimum(0);
        pBpmSpinbox->setMaximum(9999);
        pBpmSpinbox->setSingleStep(1e-3);
        pBpmSpinbox->setDecimals(8);
        pBpmSpinbox->setObjectName("LibraryBPMSpinBox");
        return pBpmSpinbox;
    }

    QByteArray valuePropertyName() const override {
        return QByteArray("value");
    }
};

BPMDelegate::BPMDelegate(QTableView* pTableView)
        : CheckboxDelegate(pTableView, QStringLiteral("LibraryBPMButton")),
          m_pRefreshTimer(new QTimer(this)) {
    // Register a custom QItemEditorFactory to override the default
    // QDoubleSpinBox editor.
    m_pFactory = new QItemEditorFactory();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    m_pFactory->registerEditor(QMetaType::Double, new BpmEditorCreator());
#else
    m_pFactory->registerEditor(QVariant::Double, new BpmEditorCreator());
#endif
    setItemEditorFactory(m_pFactory);

    for (int i = 1; i <= kMaxDecks; ++i) {
        const QString group = QStringLiteral("[Channel%1]").arg(i);
        Deck deck;
        deck.pPlay = std::make_unique<PollingControlProxy>(
                group, QStringLiteral("play"), ControlFlag::AllowMissingOrInvalid);
        deck.pVolume = std::make_unique<PollingControlProxy>(
                group, QStringLiteral("volume"), ControlFlag::AllowMissingOrInvalid);
        deck.pBpm = std::make_unique<PollingControlProxy>(
                group, QStringLiteral("bpm"), ControlFlag::AllowMissingOrInvalid);
        m_decks.push_back(std::move(deck));
    }
    // The badges follow the deck that plays: repainted when it or its
    // tempo changes
    m_pRefreshTimer->setInterval(700);
    connect(m_pRefreshTimer, &QTimer::timeout, this, &BPMDelegate::slotRefresh);
    m_pRefreshTimer->start();
}

BPMDelegate::~BPMDelegate() = default;

void BPMDelegate::reference(int* pDeck, double* pBpm) const {
    *pDeck = 0;
    *pBpm = 0.0;
    double loudest = 0.0;
    for (std::size_t i = 0; i < m_decks.size(); ++i) {
        const Deck& deck = m_decks[i];
        if (!deck.pPlay->valid() || !deck.pVolume->valid() || !deck.pBpm->valid()) {
            continue;
        }
        const double bpm = deck.pBpm->get();
        const double volume = deck.pVolume->get();
        if (deck.pPlay->get() <= 0.0 || bpm <= 0.0 || volume <= 0.05) {
            continue;
        }
        if (volume > loudest) {
            loudest = volume;
            *pDeck = static_cast<int>(i) + 1;
            *pBpm = bpm;
        }
    }
}

void BPMDelegate::slotRefresh() {
    int deck = 0;
    double bpm = 0.0;
    reference(&deck, &bpm);
    // A tenth of a BPM is enough to see the change in the badges
    bpm = std::round(bpm * 10.0) / 10.0;
    if (deck == m_shownDeck && bpm == m_shownBpm) {
        return;
    }
    m_shownDeck = deck;
    m_shownBpm = bpm;
    if (m_pTableView && m_pTableView->viewport()) {
        m_pTableView->viewport()->update();
    }
}

BPMDelegate::Fit BPMDelegate::fitOf(const QModelIndex& index) const {
    Fit fit;
    if (m_shownDeck <= 0 || m_shownBpm <= 0.0) {
        return fit;
    }
    const double bpm = index.data(Qt::EditRole).toDouble();
    if (!(bpm > 0.0)) {
        return fit;
    }
    fit.shown = true;
    fit.deck = m_shownDeck;
    fit.referenceBpm = m_shownBpm;
    // The same choice the sync makes when this track follows that deck
    const double factor = mixxx::autosync::followFactor(bpm, m_shownBpm);
    if (factor <= 0.0) {
        return fit;
    }
    fit.fits = true;
    fit.ratio = ratioName(factor);
    fit.targetBpm = m_shownBpm * factor;
    fit.change = fit.targetBpm / bpm - 1.0;
    return fit;
}

void BPMDelegate::paintItem(QPainter* painter,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) const {
    // Room for the badge next to the BPM: the column is widened once
    if (!m_widened && m_pTableView && option.rect.width() < kWidenedColumn) {
        m_widened = true;
        const int column = index.column();
        QTableView* pView = m_pTableView;
        QTimer::singleShot(0, pView, [pView, column]() {
            if (pView->horizontalHeader()->sectionSize(column) < kWidenedColumn) {
                pView->horizontalHeader()->resizeSection(column, kWidenedColumn);
            }
        });
    } else if (option.rect.width() >= kWidenedColumn) {
        m_widened = true;
    }

    const Fit fit = fitOf(index);
    const int badgeRoom = kBadgeWidth + 2 * kBadgeMargin;
    if (!fit.shown || option.rect.width() < badgeRoom + 40) {
        CheckboxDelegate::paintItem(painter, option, index);
        return;
    }

    // The BPM (and its lock) in the cell without the room of the badge
    QStyleOptionViewItem bpmOption = option;
    bpmOption.rect.setRight(option.rect.right() - badgeRoom);
    QStyleOptionViewItem badgeOption = option;
    badgeOption.rect.setLeft(bpmOption.rect.right() + 1);
    paintItemBackground(painter, badgeOption, index);
    if (option.state & QStyle::State_Selected) {
        painter->fillRect(badgeOption.rect, option.palette.highlight());
    }
    CheckboxDelegate::paintItem(painter, bpmOption, index);

    // The badge: green when the tempo hardly changes, yellow up to 8 %,
    // orange when the track is slowed down more, gray when it does not fit
    QColor color(QStringLiteral("#7d7d7d"));
    QString text = QStringLiteral("—");
    if (fit.fits) {
        text = fit.ratio;
        const double change = std::abs(fit.change);
        if (change <= 0.03) {
            color = QColor(QStringLiteral("#2ecc71"));
        } else if (change <= 0.08 + 1e-9) {
            color = QColor(QStringLiteral("#f5c518"));
        } else {
            color = QColor(QStringLiteral("#ff8c1a"));
        }
    }
    // A small solid tag with dark text: readable on any row color
    const int height = std::max(10, std::min(option.rect.height() - 6, 15));
    const QRectF badge(badgeOption.rect.left() + kBadgeMargin,
            option.rect.top() + std::round((option.rect.height() - height) / 2.0),
            kBadgeWidth,
            height);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    QPainterPath path;
    path.addRoundedRect(badge, 2.5, 2.5);
    painter->fillPath(path, fit.fits ? color : QColor(QStringLiteral("#3a3a3a")));
    painter->setPen(fit.fits ? QColor(QStringLiteral("#101010"))
                             : QColor(QStringLiteral("#b0b0b0")));
    QFont font = option.font;
    font.setWeight(QFont::DemiBold);
    font.setPixelSize(std::max(9, height - 4));
    font.setLetterSpacing(QFont::AbsoluteSpacing, 0.3);
    painter->setFont(font);
    painter->drawText(badge, Qt::AlignCenter, text);
    painter->restore();
}

bool BPMDelegate::helpEvent(QHelpEvent* pEvent,
        QAbstractItemView* pView,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) {
    const Fit fit = fitOf(index);
    if (pEvent && fit.shown &&
            pEvent->pos().x() >= option.rect.right() - (kBadgeWidth + 2 * kBadgeMargin)) {
        QString text;
        if (fit.fits) {
            const double percent = fit.change * 100.0;
            text = tr("Fits %1 with deck %2 (%3 BPM): plays at %4 BPM (%5%6 %)")
                           .arg(fit.ratio,
                                   QString::number(fit.deck),
                                   QString::number(fit.referenceBpm, 'f', 1),
                                   QString::number(fit.targetBpm, 'f', 1),
                                   percent >= 0 ? QStringLiteral("+") : QString(),
                                   QString::number(percent, 'f', 1));
        } else {
            text = tr("Does not fit deck %1 (%2 BPM) without changing the tempo too much: "
                      "SYNC keeps its tempo and locks to the beat")
                           .arg(QString::number(fit.deck),
                                   QString::number(fit.referenceBpm, 'f', 1));
        }
        QToolTip::showText(pEvent->globalPos(), text, pView);
        return true;
    }
    return CheckboxDelegate::helpEvent(pEvent, pView, option, index);
}
