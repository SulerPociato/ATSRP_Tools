#include "statusindicator.h"

#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPropertyAnimation>
#include <QStyle>

namespace {

QString stateName(StatusIndicator::State state)
{
    switch (state) {
    case StatusIndicator::State::Recording: return QStringLiteral("recording");
    case StatusIndicator::State::Playing: return QStringLiteral("playing");
    case StatusIndicator::State::Paused: return QStringLiteral("paused");
    case StatusIndicator::State::Error: return QStringLiteral("error");
    case StatusIndicator::State::Idle: break;
    }
    return QStringLiteral("idle");
}

bool isAnimated(StatusIndicator::State state)
{
    return state == StatusIndicator::State::Recording
        || state == StatusIndicator::State::Playing;
}

}

StatusIndicator::StatusIndicator(QWidget *parent)
    : QFrame(parent)
    , m_dot(new QLabel(this))
    , m_label(new QLabel(QStringLiteral("就绪"), this))
    , m_dotOpacity(new QGraphicsOpacityEffect(m_dot))
    , m_pulseAnimation(new QPropertyAnimation(m_dotOpacity, "opacity", this))
{
    setObjectName(QStringLiteral("operatingStatusBadge"));
    setAttribute(Qt::WA_StyledBackground, true);
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(11, 7, 12, 7);
    layout->setSpacing(7);

    m_dot->setObjectName(QStringLiteral("operatingStatusDot"));
    m_dot->setFixedSize(8, 8);
    m_dot->setGraphicsEffect(m_dotOpacity);
    m_dotOpacity->setOpacity(1.0);

    m_label->setObjectName(QStringLiteral("operatingStatusLabel"));
    m_label->setTextInteractionFlags(Qt::NoTextInteraction);

    layout->addWidget(m_dot);
    layout->addWidget(m_label);

    m_pulseAnimation->setDuration(1100);
    m_pulseAnimation->setStartValue(0.35);
    m_pulseAnimation->setEndValue(1.0);
    m_pulseAnimation->setEasingCurve(QEasingCurve::InOutSine);
    m_pulseAnimation->setLoopCount(-1);

    applyStateProperty(State::Idle);
}

void StatusIndicator::setState(State state, const QString &text)
{
    m_state = state;
    m_label->setText(text);
    setAccessibleName(QStringLiteral("当前状态：%1").arg(text));
    applyStateProperty(state);
    updatePulse();
}

QString StatusIndicator::text() const
{
    return m_label->text();
}

void StatusIndicator::applyStateProperty(State state)
{
    setProperty("state", stateName(state));
    style()->unpolish(this);
    style()->polish(this);
    m_dot->style()->unpolish(m_dot);
    m_dot->style()->polish(m_dot);
}

void StatusIndicator::updatePulse()
{
    m_pulseAnimation->stop();
    if (isAnimated(m_state)) {
        m_pulseAnimation->start();
        return;
    }

    m_dotOpacity->setOpacity(1.0);
}
