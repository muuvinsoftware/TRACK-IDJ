#include "skin/legacy/launchimage.h"

#include <QDate>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QStyleOption>
#include <QVBoxLayout>

#include "moc_launchimage.cpp"

namespace {
[[maybe_unused]] bool isIn2024ChristmasHolidays() {
    auto currentDate = QDate::currentDate();
    return (currentDate.month() == 12 && currentDate.day() >= 24) ||
            (currentDate.month() == 1 && currentDate.day() <= 6);
}
} // namespace

LaunchImage::LaunchImage(QWidget* pParent, const QString& styleSheet)
        : QWidget(pParent) {
    // TRACK IDJ: simbolo do disco com o anel em degrade na abertura, o ano todo

    if (styleSheet.isEmpty()) {
        setStyleSheet(
                "LaunchImage { background-color: #111216; }"
                "QLabel { "
                "image: url(:/images/trackidj_launch_symbol.png);"
                "padding:0;"
                "margin:0;"
                "border:none;"
                "min-width: 220px;"
                "min-height: 220px;"
                "max-width: 220px;"
                "max-height: 220px;"
                "}"
                "QProgressBar {"
                "background-color: #23242c; "
                "border:none;"
                "border-radius: 2px;"
                "min-width: 220px;"
                "min-height: 4px;"
                "max-width: 220px;"
                "max-height: 4px;"
                "margin-top: 18px;"
                "}"
                "QProgressBar::chunk { border-radius: 2px; background-color: "
                "qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #00e5ff, "
                "stop:0.5 #7c4dff, stop:1 #ff2bd6); }");
    } else {
        setStyleSheet(styleSheet);
    }

    QLabel *label = new QLabel(this);

    m_pProgressBar = new QProgressBar(this);
    m_pProgressBar->setTextVisible(false);

    QHBoxLayout* hbox = new QHBoxLayout(this);
    QVBoxLayout* vbox = new QVBoxLayout();
    vbox->addStretch();
    vbox->addWidget(label);
    vbox->addWidget(m_pProgressBar);
    vbox->addStretch();
    hbox->addStretch();
    hbox->addLayout(vbox);
    hbox->addStretch();
}

void LaunchImage::progress(int value, const QString& serviceName) {
    m_pProgressBar->setValue(value);
    // TODO: show serviceName
    Q_UNUSED(serviceName);
}

void LaunchImage::paintEvent(QPaintEvent *)
{
    QStyleOption opt;
    opt.initFrom(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
}
