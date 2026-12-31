#include "playbackguarddialog.h"

#include <QCheckBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

PlaybackGuardDialog::PlaybackGuardDialog(
    const ScriptDocument &document,
    const PlaybackAssessment &assessment,
    QWidget *parent)
    : QDialog(parent)
    , m_document(document)
    , m_assessment(assessment)
{
    setObjectName(QStringLiteral("playbackGuardDialog"));
    setWindowTitle(QStringLiteral("回放前检查"));
    setModal(true);
    buildUi();
}

void PlaybackGuardDialog::buildUi()
{
    setMinimumWidth(620);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(14);

    m_titleLabel = new QLabel(
        QStringLiteral("准备回放“%1”").arg(m_document.name), this);
    m_titleLabel->setObjectName(QStringLiteral("guardTitleLabel"));
    m_titleLabel->setWordWrap(true);
    layout->addWidget(m_titleLabel);

    const quint64 durationMs =
        m_document.metadata.durationMs != 0
            ? m_document.metadata.durationMs
            : (m_document.events.isEmpty()
                   ? 0
                   : m_document.events.last().timestamp
                       - m_document.events.first().timestamp);
    QString recorded = QStringLiteral("未记录环境");
    if (m_document.metadata.recordedAt.isValid()) {
        recorded = m_document.metadata.recordedAt.toString(
            QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    }
    auto *meta = new QLabel(
        QStringLiteral("%1 个事件 · 约 %2 秒 · 录制于 %3")
            .arg(m_document.events.size())
            .arg(QString::number(durationMs / 1000.0, 'f', 1))
            .arg(recorded),
        this);
    meta->setObjectName(QStringLiteral("guardMetaLabel"));
    meta->setWordWrap(true);
    layout->addWidget(meta);

    m_summaryLabel = new QLabel(m_assessment.summary(), this);
    m_summaryLabel->setObjectName(QStringLiteral("guardSummaryLabel"));
    m_summaryLabel->setWordWrap(true);
    layout->addWidget(m_summaryLabel);

    m_checksList = new QListWidget(this);
    m_checksList->setObjectName(QStringLiteral("guardChecksList"));
    m_checksList->setSelectionMode(QAbstractItemView::NoSelection);
    m_checksList->setFocusPolicy(Qt::NoFocus);
    m_checksList->setMinimumHeight(170);
    for (const PlaybackCheck &check : m_assessment.checks) {
        QString text = levelPrefix(check.level) + check.title;
        if (!check.detail.isEmpty()) {
            text += QStringLiteral("\n    ") + check.detail;
        }
        auto *item = new QListWidgetItem(text, m_checksList);
        item->setToolTip(check.detail);
    }
    layout->addWidget(m_checksList, 1);

    auto *warning = new QLabel(
        QStringLiteral(
            "回放会向当前桌面注入真实的键盘和鼠标事件。"
            "每次按键或点击前会校验录制时的窗口；不匹配会立即停止。"),
        this);
    warning->setWordWrap(true);
    warning->setObjectName(QStringLiteral("guardWarningLabel"));
    layout->addWidget(warning);

    if (m_assessment.needsConfirmation()) {
        m_confirmCheck = new QCheckBox(
            QStringLiteral(
                "我确认当前窗口/显示器状态可能与录制时不同，仍要回放"),
            this);
        m_confirmCheck->setObjectName(
            QStringLiteral("guardConfirmCheckBox"));
        connect(m_confirmCheck, &QCheckBox::toggled,
                this, &PlaybackGuardDialog::updateStartState);
        layout->addWidget(m_confirmCheck);
    }
    if (m_assessment.needsTypedOverride()) {
        auto *hint = new QLabel(
            QStringLiteral(
                "该脚本没有逐事件窗口锚点。输入脚本名称可强制回放："),
            this);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        m_scriptNameEdit = new QLineEdit(this);
        m_scriptNameEdit->setObjectName(
            QStringLiteral("guardScriptNameEdit"));
        m_scriptNameEdit->setPlaceholderText(m_document.name);
        connect(m_scriptNameEdit, &QLineEdit::textChanged,
                this, &PlaybackGuardDialog::updateStartState);
        layout->addWidget(m_scriptNameEdit);
    }

    m_countdownLabel = new QLabel(this);
    m_countdownLabel->setObjectName(
        QStringLiteral("guardCountdownLabel"));
    m_countdownLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_countdownLabel);

    auto *buttons = new QHBoxLayout();
    m_cancelButton = new QPushButton(QStringLiteral("取消"), this);
    m_cancelButton->setObjectName(QStringLiteral("guardCancelButton"));
    m_startButton = new QPushButton(
        m_assessment.needsTypedOverride()
            ? QStringLiteral("仍然回放（5 秒倒计时）")
            : QStringLiteral("开始回放（3 秒倒计时）"),
        this);
    m_startButton->setObjectName(QStringLiteral("guardStartButton"));
    m_startButton->setProperty("role", "primary");
    buttons->addStretch();
    buttons->addWidget(m_cancelButton);
    buttons->addWidget(m_startButton);
    layout->addLayout(buttons);

    connect(m_cancelButton, &QPushButton::clicked,
            this, &QDialog::reject);
    connect(m_startButton, &QPushButton::clicked,
            this, &PlaybackGuardDialog::onStartClicked);

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout,
            this, &PlaybackGuardDialog::onCountdownTick);

    updateStartState();
    m_startButton->setDefault(true);
    if (m_startButton->isEnabled()) {
        m_startButton->setFocus();
    }
}

void PlaybackGuardDialog::setCountdownSeconds(int seconds)
{
    m_countdown = qMax(0, seconds);
}

void PlaybackGuardDialog::setBlockedCountdownSeconds(int seconds)
{
    m_blockedCountdown = qMax(0, seconds);
}

int PlaybackGuardDialog::countdownSeconds() const
{
    return m_countdown;
}

int PlaybackGuardDialog::blockedCountdownSeconds() const
{
    return m_blockedCountdown;
}

bool PlaybackGuardDialog::countdownRunning() const
{
    return m_countdownRunning;
}

bool PlaybackGuardDialog::typedOverrideAccepted() const
{
    return m_scriptNameEdit != nullptr
        && m_scriptNameEdit->text().trimmed() == m_document.name;
}

QStringList PlaybackGuardDialog::checkTexts() const
{
    QStringList texts;
    for (int row = 0; row < m_checksList->count(); ++row) {
        texts.append(m_checksList->item(row)->text());
    }
    return texts;
}

QPushButton *PlaybackGuardDialog::startButton() const
{
    return m_startButton;
}

QString PlaybackGuardDialog::levelPrefix(PlaybackCheckLevel level) const
{
    switch (level) {
    case PlaybackCheckLevel::Pass: return QStringLiteral("[通过] ");
    case PlaybackCheckLevel::Info: return QStringLiteral("[提示] ");
    case PlaybackCheckLevel::Warn: return QStringLiteral("[警告] ");
    case PlaybackCheckLevel::Confirm: return QStringLiteral("[确认] ");
    case PlaybackCheckLevel::Block: return QStringLiteral("[阻断] ");
    }
    return {};
}

void PlaybackGuardDialog::updateStartState()
{
    bool enabled = !m_countdownRunning;
    if (m_assessment.hasNonOverridableBlock()) {
        enabled = false;
    }
    if (m_assessment.needsConfirmation()
        && m_confirmCheck && !m_confirmCheck->isChecked()) {
        enabled = false;
    }
    if (m_assessment.needsTypedOverride()) {
        enabled = enabled && typedOverrideAccepted();
    }
    m_startButton->setEnabled(enabled);
    if (!m_countdownRunning) {
        if (m_assessment.hasNonOverridableBlock()) {
            m_startButton->setText(QStringLiteral("目标不可用"));
        } else if (m_assessment.needsTypedOverride()
                   && !typedOverrideAccepted()) {
            m_startButton->setText(QStringLiteral("请输入脚本名称"));
        } else if (m_assessment.needsConfirmation()
                   && m_confirmCheck
                   && !m_confirmCheck->isChecked()) {
            m_startButton->setText(QStringLiteral("请先勾选确认"));
        } else if (m_assessment.needsTypedOverride()) {
            m_startButton->setText(
                QStringLiteral("仍然回放（5 秒倒计时）"));
        } else {
            m_startButton->setText(
                QStringLiteral("开始回放（3 秒倒计时）"));
        }
    }
}

void PlaybackGuardDialog::onStartClicked()
{
    if (!m_startButton->isEnabled()) return;
    if (m_assessment.needsConfirmation()
        && m_confirmCheck && !m_confirmCheck->isChecked()) {
        return;
    }
    if (m_assessment.needsTypedOverride()
        && !typedOverrideAccepted()) {
        return;
    }
    m_countdownRunning = true;
    m_remaining =
        m_assessment.needsTypedOverride() ? m_blockedCountdown : m_countdown;
    m_startButton->setEnabled(false);
    m_cancelButton->setEnabled(true);
    if (m_confirmCheck) m_confirmCheck->setEnabled(false);
    if (m_scriptNameEdit) m_scriptNameEdit->setEnabled(false);
    m_countdownLabel->setText(
        QStringLiteral("%1 秒后开始回放").arg(m_remaining));
    if (m_remaining <= 0) {
        accept();
        return;
    }
    m_timer->start();
}

void PlaybackGuardDialog::onCountdownTick()
{
    --m_remaining;
    if (m_remaining <= 0) {
        m_timer->stop();
        accept();
        return;
    }
    m_countdownLabel->setText(
        QStringLiteral("%1 秒后开始回放").arg(m_remaining));
}
