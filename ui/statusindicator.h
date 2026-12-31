#ifndef STATUSINDICATOR_H
#define STATUSINDICATOR_H

#include <QFrame>

class QGraphicsOpacityEffect;
class QLabel;
class QPropertyAnimation;

class StatusIndicator : public QFrame
{
    Q_OBJECT

public:
    enum class State {
        Idle,
        Recording,
        Playing,
        Paused,
        Error
    };

    explicit StatusIndicator(QWidget *parent = nullptr);

    void setState(State state, const QString &text);
    QString text() const;

private:
    void applyStateProperty(State state);
    void updatePulse();

    QLabel *m_dot;
    QLabel *m_label;
    QGraphicsOpacityEffect *m_dotOpacity;
    QPropertyAnimation *m_pulseAnimation;
    State m_state = State::Idle;
};

#endif // STATUSINDICATOR_H
