#ifndef PLAYBACKGUARDDIALOG_H
#define PLAYBACKGUARDDIALOG_H

#include "data/scriptdocument.h"
#include "service/playbacksafety.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;

class PlaybackGuardDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PlaybackGuardDialog(const ScriptDocument &document,
                                 const PlaybackAssessment &assessment,
                                 QWidget *parent = nullptr);

    void setCountdownSeconds(int seconds);
    void setBlockedCountdownSeconds(int seconds);
    int countdownSeconds() const;
    int blockedCountdownSeconds() const;
    bool countdownRunning() const;
    bool typedOverrideAccepted() const;
    QStringList checkTexts() const;
    QPushButton *startButton() const;

private slots:
    void onStartClicked();
    void onCountdownTick();

private:
    void buildUi();
    void updateStartState();
    QString levelPrefix(PlaybackCheckLevel level) const;

    ScriptDocument m_document;
    PlaybackAssessment m_assessment;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QLabel *m_countdownLabel = nullptr;
    QListWidget *m_checksList = nullptr;
    QCheckBox *m_confirmCheck = nullptr;
    QLineEdit *m_scriptNameEdit = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QTimer *m_timer = nullptr;
    int m_countdown = 3;
    int m_blockedCountdown = 5;
    int m_remaining = 0;
    bool m_countdownRunning = false;
};

#endif // PLAYBACKGUARDDIALOG_H
