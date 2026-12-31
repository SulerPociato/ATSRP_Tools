#include "mainwindow.h"

#include "driver/hotkeymanager.h"
#include "driver/windowhelpers.h"
#include "data/datapaths.h"
#include "service/auditlog.h"
#include "service/playbacksafety.h"
#include "service/taskscheduler.h"
#include "ui/playbackguarddialog.h"
#include "ui/scripteditordialog.h"
#include "ui/statusindicator.h"
#include "ui_mainwindow.h"

#include <QApplication>
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QTime>
#include <QTimeEdit>
#include <QTimer>
#include <QToolButton>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_coreService(new CoreService(this))
    , m_hotkeyManager(new HotkeyManager(this))
    , m_pageButtonGroup(new QButtonGroup(this))
    , m_modeButtonGroup(new QButtonGroup(this))
    , m_advancedAnimation(new QPropertyAnimation(this))
    , m_messageTimer(new QTimer(this))
{
    ui->setupUi(this);
    setupUI();
    setupPageNavigation();
    loadPlaybackSettings();
    setupConnections();
    refreshWindowList();
    refreshScriptList();

    if (!m_hotkeyManager->registerHotkeys()) {
        onLogMessage(QStringLiteral(
            "全局快捷键不可用，可使用界面按钮操作"));
        showMessage(QStringLiteral(
            "全局快捷键暂不可用，当前仍可使用界面按钮控制录制和回放。"));
    }
    setupTray();
    syncScriptHotkeys();
    QTimer::singleShot(0, this, &MainWindow::runSelfCheck);
}

MainWindow::~MainWindow()
{
    delete ui;
}

int MainWindow::currentPageIndex() const
{
    return ui->mainPageStack->currentIndex();
}

void MainWindow::setupUI()
{
    setWindowTitle(QStringLiteral("ATSRP 自动化工具"));
    resize(1000, 700);

    m_messageTimer->setSingleShot(true);
    m_messageTimer->setInterval(6500);

    m_advancedAnimation->setTargetObject(ui->advancedOptionsPanel);
    m_advancedAnimation->setPropertyName("maximumHeight");
    m_advancedAnimation->setDuration(200);
    m_advancedAnimation->setEasingCurve(QEasingCurve::OutCubic);

    ui->playbackProgressBar->setRange(0, 100);
    ui->playbackProgressBar->setFormat(QStringLiteral("%v / %m"));
    ui->scriptListWidget->setTextElideMode(Qt::ElideRight);
    ui->logTextEdit->document()->setMaximumBlockCount(5000);
    if (!QCoreApplication::applicationVersion().isEmpty()) {
        ui->versionLabel->setText(
            QStringLiteral("v%1").arg(QCoreApplication::applicationVersion()));
    }
    ui->scriptCountLabel->setMaximumHeight(26);
    // Keep the empty-state copy grouped and vertically centered instead of
    // letting each label expand to fill the panel.
    ui->scriptEmptyLayout->insertStretch(0, 1);
    ui->scriptEmptyLayout->addStretch(1);
    ui->scriptEmptyTitleLabel->setSizePolicy(
        QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->scriptEmptyDescriptionLabel->setSizePolicy(
        QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->emptyRecordButton->setSizePolicy(
        QSizePolicy::Fixed, QSizePolicy::Fixed);
    ui->advancedOptionsPanel->setMaximumHeight(0);
    ui->advancedOptionsPanel->hide();

    ui->homePageButton->setIcon(QIcon(QStringLiteral(":/icons/home.svg")));
    ui->scriptsPageButton->setIcon(QIcon(QStringLiteral(":/icons/scripts.svg")));
    ui->activityPageButton->setIcon(QIcon(QStringLiteral(":/icons/activity.svg")));
    ui->recordModeButton->setIcon(QIcon(QStringLiteral(":/icons/record.svg")));
    ui->playbackModeButton->setIcon(QIcon(QStringLiteral(":/icons/play.svg")));
    ui->advancedOptionsButton->setIcon(
        QIcon(QStringLiteral(":/icons/settings.svg")));
    ui->manageScriptsButton->setIcon(
        QIcon(QStringLiteral(":/icons/scripts.svg")));
    ui->refreshWindowButton->setIcon(
        QIcon(QStringLiteral(":/icons/refresh.svg")));
    ui->openScriptsButton->setIcon(
        QIcon(QStringLiteral(":/icons/chevron-right.svg")));
    ui->emptyRecordButton->setIcon(
        QIcon(QStringLiteral(":/icons/record.svg")));
    ui->importScriptButton->setIcon(
        QIcon(QStringLiteral(":/icons/import.svg")));
    ui->exportScriptButton->setIcon(
        QIcon(QStringLiteral(":/icons/export.svg")));
    ui->editScriptButton->setIcon(
        QIcon(QStringLiteral(":/icons/edit.svg")));
    ui->deleteScriptButton->setIcon(
        QIcon(QStringLiteral(":/icons/delete.svg")));

    ui->recordButton->setProperty("role", "record");
    ui->stopRecordButton->setProperty("role", "danger");
    ui->saveScriptButton->setProperty("role", "tonal");
    ui->playButton->setProperty("role", "primary");
    ui->pauseButton->setProperty("role", "primary");
    ui->stopPlayButton->setProperty("role", "danger");
    ui->stepButton->setProperty("role", "tonal");
    ui->detailPlayButton->setProperty("role", "primary");
    ui->editScriptButton->setProperty("role", "tonal");
    ui->duplicateScriptButton->setProperty("role", "tonal");
    ui->editTagsButton->setProperty("role", "tonal");
    ui->exportScriptButton->setProperty("role", "ghost");
    ui->importScriptButton->setProperty("role", "tonal");
    ui->deleteScriptButton->setProperty("role", "danger");

    const auto repolish = [](QWidget *widget) {
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->update();
    };
    repolish(ui->recordButton);
    repolish(ui->stopRecordButton);
    repolish(ui->saveScriptButton);
    repolish(ui->playButton);
    repolish(ui->pauseButton);
    repolish(ui->stopPlayButton);
    repolish(ui->stepButton);
    repolish(ui->detailPlayButton);
    repolish(ui->editScriptButton);
    repolish(ui->duplicateScriptButton);
    repolish(ui->editTagsButton);
    repolish(ui->exportScriptButton);
    repolish(ui->importScriptButton);
    repolish(ui->deleteScriptButton);

    ui->recordButton->setAccessibleDescription(
        QStringLiteral("开始捕获当前录制范围内的键盘和鼠标操作"));
    ui->stopRecordButton->setAccessibleDescription(
        QStringLiteral("停止录制并保留已捕获的事件"));
    ui->playButton->setAccessibleDescription(
        QStringLiteral("回放当前脚本库中选中的脚本"));
    ui->advancedOptionsButton->setAccessibleDescription(
        QStringLiteral("展开录制范围和回放参数"));

    setOperatingStatus(QStringLiteral("idle"), QStringLiteral("就绪"));
    refreshHomeStage();
    updateResponsiveLayout();
}

void MainWindow::setupPageNavigation()
{
    m_pageButtonGroup->setExclusive(true);
    m_pageButtonGroup->addButton(ui->homePageButton, 0);
    m_pageButtonGroup->addButton(ui->scriptsPageButton, 1);
    m_pageButtonGroup->addButton(ui->activityPageButton, 2);
    connect(m_pageButtonGroup, &QButtonGroup::idClicked,
            this, &MainWindow::showPage);

    m_modeButtonGroup->setExclusive(true);
    m_modeButtonGroup->addButton(ui->recordModeButton, 0);
    m_modeButtonGroup->addButton(ui->playbackModeButton, 1);
    connect(m_modeButtonGroup, &QButtonGroup::idClicked,
            this, [this](int id) {
                setHomeMode(id == 1 ? HomeMode::Playback : HomeMode::Record);
            });
}

void MainWindow::setupConnections()
{
    connect(ui->recordButton, &QPushButton::clicked,
            this, &MainWindow::onRecordButtonClicked);
    connect(ui->stopRecordButton, &QPushButton::clicked,
            this, &MainWindow::onStopRecordButtonClicked);
    connect(ui->playButton, &QPushButton::clicked,
            this, &MainWindow::onPlayButtonClicked);
    connect(ui->detailPlayButton, &QPushButton::clicked,
            this, &MainWindow::onPlayButtonClicked);
    connect(ui->pauseButton, &QPushButton::clicked,
            this, &MainWindow::onPauseButtonClicked);
    connect(ui->stopPlayButton, &QPushButton::clicked,
            this, &MainWindow::onStopPlayButtonClicked);
    connect(ui->stepButton, &QPushButton::clicked,
            this, &MainWindow::onStepButtonClicked);
    connect(ui->saveScriptButton, &QPushButton::clicked,
            this, &MainWindow::onSaveScriptButtonClicked);
    connect(ui->deleteScriptButton, &QPushButton::clicked,
            this, &MainWindow::onDeleteScriptButtonClicked);
    connect(ui->renameScriptButton, &QPushButton::clicked,
            this, &MainWindow::onRenameScriptButtonClicked);
    connect(ui->duplicateScriptButton, &QPushButton::clicked,
            this, &MainWindow::onDuplicateScriptButtonClicked);
    connect(ui->editTagsButton, &QPushButton::clicked,
            this, &MainWindow::onEditTagsButtonClicked);
    connect(ui->scriptSearchEdit, &QLineEdit::textChanged,
            this, &MainWindow::onScriptSearchChanged);
    connect(ui->editScriptButton, &QPushButton::clicked,
            this, &MainWindow::onEditScriptButtonClicked);
    connect(ui->importScriptButton, &QPushButton::clicked,
            this, &MainWindow::onImportScriptButtonClicked);
    connect(ui->exportScriptButton, &QPushButton::clicked,
            this, &MainWindow::onExportScriptButtonClicked);
    connect(ui->refreshWindowButton, &QToolButton::clicked,
            this, &MainWindow::onRefreshWindowButtonClicked);
    connect(ui->reportsButton, &QToolButton::clicked,
            this, &MainWindow::onOpenReportsClicked);

    connect(ui->advancedOptionsButton, &QToolButton::toggled,
            this, [this](bool expanded) {
                setAdvancedOptionsExpanded(expanded);
            });
    connect(ui->dismissMessageButton, &QToolButton::clicked,
            this, &MainWindow::clearMessage);
    connect(m_messageTimer, &QTimer::timeout,
            this, &MainWindow::clearMessage);
    connect(ui->manageScriptsButton, &QToolButton::clicked,
            this, [this] {
                showPage(1);
                ui->scriptListWidget->setFocus();
            });
    connect(ui->openScriptsButton, &QToolButton::clicked,
            this, [this] { showPage(1); });
    connect(ui->emptyRecordButton, &QToolButton::clicked,
            this, [this] {
                setHomeMode(HomeMode::Record);
                showPage(0);
                ui->recordButton->setFocus();
            });
    connect(ui->clearActivityButton, &QToolButton::clicked,
            ui->logTextEdit, &QTextEdit::clear);
    connect(ui->selfCheckButton, &QToolButton::clicked,
            this, &MainWindow::onSelfCheckClicked);
    connect(ui->diagnosticsButton, &QToolButton::clicked,
            this, &MainWindow::onExportDiagnosticsClicked);

    connect(ui->scriptListWidget, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem *, QListWidgetItem *) {
                refreshScriptSelection();
                refreshHomeStage();
            });
    connect(ui->homeScriptCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                if (m_updatingScriptSelection || index < 0) return;
                selectScriptById(
                    ui->homeScriptCombo->itemData(index).toInt());
            });
    connect(ui->targetWindowCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this] {
                updateContextSummary();
                refreshHomeStage();
            });

    connect(m_coreService, &CoreService::recordingStarted,
            this, &MainWindow::onRecordingStarted);
    connect(m_coreService, &CoreService::recordingStopped,
            this, &MainWindow::onRecordingStopped);
    connect(m_coreService, &CoreService::recordingSaved,
            this, &MainWindow::onRecordingSaved);
    connect(m_coreService, &CoreService::playbackStarted,
            this, &MainWindow::onPlaybackStarted);
    connect(m_coreService, &CoreService::playbackPaused,
            this, &MainWindow::onPlaybackPaused);
    connect(m_coreService, &CoreService::playbackResumed,
            this, &MainWindow::onPlaybackResumed);
    connect(m_coreService, &CoreService::playbackStopped,
            this, &MainWindow::onPlaybackStopped);
    connect(m_coreService, &CoreService::playbackProgressChanged,
            this, &MainWindow::onPlaybackProgressChanged);
    connect(m_coreService, &CoreService::scriptListUpdated,
            this, &MainWindow::onScriptListUpdated);
    connect(m_coreService, &CoreService::logMessage,
            this, &MainWindow::onLogMessage);
    connect(m_coreService, &CoreService::userError,
            this, &MainWindow::onUserError);

    connect(ui->speedSpinBox,
            qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [this] { applyPlaybackSettings(); });
    connect(ui->loopSpinBox,
            qOverload<int>(&QSpinBox::valueChanged),
            this, [this] { applyPlaybackSettings(); });
    connect(ui->extraDelaySpinBox,
            qOverload<int>(&QSpinBox::valueChanged),
            this, [this] { applyPlaybackSettings(); });
    connect(ui->autoSaveCheckBox, &QCheckBox::toggled,
            this, [this](bool enabled) {
                m_coreService->setAutoSaveEnabled(enabled);
                QSettings().setValue("capture/autoSave", enabled);
            });

    connect(m_hotkeyManager, &HotkeyManager::recordToggleRequested,
            this, &MainWindow::onRecordHotkey);
    connect(m_hotkeyManager, &HotkeyManager::playbackToggleRequested,
            this, &MainWindow::onPlaybackHotkey);
    connect(m_hotkeyManager, &HotkeyManager::scriptHotkeyRequested,
            this, &MainWindow::onScriptHotkeyRequested);
    connect(m_hotkeyManager, &HotkeyManager::errorOccurred,
            this, &MainWindow::onLogMessage);
}

void MainWindow::showPage(int pageIndex)
{
    const int bounded = qBound(0, pageIndex, ui->mainPageStack->count() - 1);
    ui->mainPageStack->setCurrentIndex(bounded);
    ui->homePageButton->setChecked(bounded == 0);
    ui->scriptsPageButton->setChecked(bounded == 1);
    ui->activityPageButton->setChecked(bounded == 2);
}

void MainWindow::setHomeMode(HomeMode mode)
{
    if (ui->recordModeButton->isEnabled() == false
        && ui->playbackModeButton->isEnabled() == false) {
        return;
    }
    m_homeMode = mode;
    ui->recordModeButton->setChecked(mode == HomeMode::Record);
    ui->playbackModeButton->setChecked(mode == HomeMode::Playback);
    refreshHomeStage();
}

void MainWindow::setAdvancedOptionsExpanded(bool expanded, bool animated)
{
    if (m_advancedExpanded == expanded
        && ui->advancedOptionsButton->isChecked() == expanded) {
        return;
    }

    m_advancedExpanded = expanded;
    ui->advancedOptionsButton->setChecked(expanded);
    ui->advancedOptionsButton->setText(
        expanded ? QStringLiteral("收起设置")
                 : QStringLiteral("高级设置"));
    m_advancedAnimation->stop();
    if (m_advancedAnimationConnection) {
        disconnect(m_advancedAnimationConnection);
    }

    const int startHeight = ui->advancedOptionsPanel->isVisible()
        ? ui->advancedOptionsPanel->height()
        : 0;
    if (expanded) {
        ui->advancedOptionsPanel->setVisible(true);
    }
    int targetHeight = ui->advancedOptionsPanel->sizeHint().height();
    if (!expanded) targetHeight = 0;

    if (!animated) {
        ui->advancedOptionsPanel->setMaximumHeight(
            expanded ? QWIDGETSIZE_MAX : 0);
        ui->advancedOptionsPanel->setVisible(expanded);
        return;
    }

    m_advancedAnimation->setStartValue(startHeight);
    m_advancedAnimation->setEndValue(targetHeight);
    m_advancedAnimationConnection = connect(
        m_advancedAnimation, &QPropertyAnimation::finished,
        this, [this, expanded] {
            ui->advancedOptionsPanel->setMaximumHeight(
                expanded ? QWIDGETSIZE_MAX : 0);
            ui->advancedOptionsPanel->setVisible(expanded);
        });
    m_advancedAnimation->start();
}

void MainWindow::refreshHomeStage()
{
    const bool recording =
        m_recordingView || m_coreService->isRecording();
    const PlaybackState playbackState =
        m_playbackView != PlaybackState::Stopped
            ? m_playbackView
            : m_coreService->getPlaybackState();
    const bool hasScript = currentScriptId() >= 0;

    ui->homeActionStack->setCurrentIndex(
        m_homeMode == HomeMode::Record ? 0 : 1);
    ui->recordModeButton->setChecked(m_homeMode == HomeMode::Record);
    ui->playbackModeButton->setChecked(m_homeMode == HomeMode::Playback);
    ui->recordModeButton->setEnabled(!recording
        && playbackState == PlaybackState::Stopped);
    ui->playbackModeButton->setEnabled(!recording
        && playbackState == PlaybackState::Stopped);
    const bool idle = !recording
        && playbackState == PlaybackState::Stopped;
    ui->recordButton->setEnabled(idle);
    ui->stopRecordButton->setEnabled(recording);
    // Capture scope and playback parameters are read when a task starts.
    // Disable them while a task is running so the UI cannot imply a change
    // that the running worker will not observe.
    ui->targetWindowCombo->setEnabled(idle);
    ui->refreshWindowButton->setEnabled(idle);
    ui->speedSpinBox->setEnabled(idle);
    ui->loopSpinBox->setEnabled(idle);
    ui->extraDelaySpinBox->setEnabled(idle);
    ui->autoSaveCheckBox->setEnabled(idle);
    ui->pauseButton->setText(
        playbackState == PlaybackState::Paused
            ? QStringLiteral("恢复回放")
            : QStringLiteral("暂停回放"));

    if (m_homeMode == HomeMode::Record) {
        ui->stageTitleLabel->setText(recording
            ? QStringLiteral("正在捕获操作")
            : QStringLiteral("准备录制"));
        ui->stageDescriptionLabel->setText(recording
            ? QStringLiteral(
                "录制正在进行。操作目标应用后回到这里停止录制。")
            : QStringLiteral(
                "选择录制范围后开始操作。ATSRP 会记录键盘、鼠标移动、点击和滚轮事件。"));
        ui->homeModeHintLabel->setText(QStringLiteral("Ctrl+Alt+F9"));
        ui->recordButton->setVisible(!recording);
        ui->stopRecordButton->setVisible(recording);
        ui->saveScriptButton->setVisible(
            !recording && m_coreService->hasRecordingData());
        ui->saveScriptButton->setEnabled(
            !recording && m_coreService->hasRecordingData());
        ui->playButton->setEnabled(false);
    } else {
        if (playbackState == PlaybackState::Playing) {
            ui->stageTitleLabel->setText(QStringLiteral("正在回放"));
            ui->stageDescriptionLabel->setText(
                QStringLiteral("保持目标窗口可见，回放正在按设定速度执行。"));
        } else if (playbackState == PlaybackState::Paused) {
            ui->stageTitleLabel->setText(QStringLiteral("回放已暂停"));
            ui->stageDescriptionLabel->setText(
                QStringLiteral("可以继续回放、单步执行或停止当前任务。"));
        } else {
            ui->stageTitleLabel->setText(
                hasScript ? QStringLiteral("准备回放")
                          : QStringLiteral("选择脚本并开始回放"));
            ui->stageDescriptionLabel->setText(
                hasScript
                    ? QStringLiteral(
                        "脚本已就绪。开始后可使用暂停、单步或停止控制。")
                    : QStringLiteral(
                        "从最近脚本、脚本库，或在高级设置中调整回放参数。"));
        }
        ui->homeModeHintLabel->setText(QStringLiteral("Ctrl+Alt+F10"));
        ui->playButton->setVisible(playbackState == PlaybackState::Stopped);
        ui->pauseButton->setVisible(playbackState != PlaybackState::Stopped);
        ui->stopPlayButton->setVisible(
            playbackState != PlaybackState::Stopped);
        ui->stepButton->setVisible(
            playbackState == PlaybackState::Paused);
        ui->playbackProgressPanel->setVisible(
            playbackState != PlaybackState::Stopped);
        ui->playButton->setEnabled(hasScript && !recording
            && playbackState == PlaybackState::Stopped);
        ui->pauseButton->setEnabled(
            playbackState != PlaybackState::Stopped);
        ui->stopPlayButton->setEnabled(
            playbackState != PlaybackState::Stopped);
        ui->stepButton->setEnabled(
            playbackState == PlaybackState::Paused);
        ui->homeScriptCombo->setEnabled(
            playbackState == PlaybackState::Stopped);
    }

    updateContextSummary();
    updateScriptActionsEnabled();
}

void MainWindow::refreshScriptList()
{
    const int previousId = currentScriptId();
    const auto allRecords = m_coreService->getScriptRecords();
    const QString filter = m_scriptFilter.trimmed();

    QList<ScriptManager::ScriptRecord> records;
    for (const auto &record : allRecords) {
        const bool matches =
            filter.isEmpty()
            || record.name.contains(filter, Qt::CaseInsensitive)
            || record.tags.join(QStringLiteral(" ")).contains(
                filter, Qt::CaseInsensitive);
        if (matches) records.append(record);
    }

    {
        const QSignalBlocker blocker(ui->scriptListWidget);
        ui->scriptListWidget->clear();
        for (const auto &record : records) {
            auto *item = new QListWidgetItem(
                record.name, ui->scriptListWidget);
            item->setData(Qt::UserRole, record.id);
            item->setData(Qt::UserRole + 1, record.name);
            item->setData(Qt::UserRole + 2,
                          record.tags.join(QStringLiteral(", ")));
            item->setData(Qt::UserRole + 3, record.hotkey);
            item->setToolTip(
                record.tags.isEmpty()
                    ? record.name
                    : QStringLiteral("%1\n标签: %2")
                          .arg(record.name,
                               record.tags.join(QStringLiteral(" · "))));
            item->setSizeHint(QSize(0, 42));
        }

        int targetId = previousId;
        bool targetVisible = false;
        for (int row = 0; row < ui->scriptListWidget->count(); ++row) {
            if (ui->scriptListWidget->item(row)
                    ->data(Qt::UserRole).toInt() == targetId) {
                targetVisible = true;
                break;
            }
        }
        if (!targetVisible && !records.isEmpty()) {
            targetId = records.first().id;
        }
        for (int row = 0; row < ui->scriptListWidget->count(); ++row) {
            if (ui->scriptListWidget->item(row)
                    ->data(Qt::UserRole).toInt() == targetId) {
                ui->scriptListWidget->setCurrentRow(row);
                break;
            }
        }
    }

    const auto allScripts = m_coreService->getScriptList();
    populateHomeScriptCombo(allScripts);
    if (filter.isEmpty()) {
        ui->scriptCountLabel->setText(
            QStringLiteral("%1 个").arg(allRecords.size()));
    } else {
        ui->scriptCountLabel->setText(
            QStringLiteral("%1 / %2 个")
                .arg(records.size())
                .arg(allRecords.size()));
    }

    const bool noScripts = allRecords.isEmpty();
    if (noScripts) {
        ui->scriptEmptyTitleLabel->setText(
            QStringLiteral("还没有脚本"));
        ui->scriptEmptyDescriptionLabel->setText(
            QStringLiteral("录制第一个操作，或导入已有的 ATSRP 脚本文件。"));
        ui->emptyRecordButton->setText(QStringLiteral("去录制"));
        ui->emptyRecordButton->setVisible(true);
    } else if (records.isEmpty()) {
        ui->scriptEmptyTitleLabel->setText(
            QStringLiteral("没有匹配的脚本"));
        ui->scriptEmptyDescriptionLabel->setText(
            QStringLiteral("换个关键词或标签，或清空搜索框。"));
        ui->emptyRecordButton->setVisible(false);
    } else {
        ui->scriptEmptyTitleLabel->setText(
            QStringLiteral("还没有脚本"));
        ui->scriptEmptyDescriptionLabel->setText(
            QStringLiteral("录制第一个操作，或导入已有的 ATSRP 脚本文件。"));
        ui->emptyRecordButton->setText(QStringLiteral("去录制"));
        ui->emptyRecordButton->setVisible(true);
    }

    ui->recentScriptsValueLabel->setText(
        allScripts.isEmpty()
            ? QStringLiteral("还没有已保存的脚本")
            : allScripts.first().second);
    ui->recentScriptsValueLabel->setToolTip(
        allScripts.isEmpty() ? QString() : allScripts.first().second);
    refreshScriptSelection();
    refreshHomeStage();
}

void MainWindow::refreshScriptSelection()
{
    if (m_updatingScriptSelection) return;

    auto *item = ui->scriptListWidget->currentItem();
    const bool hasSelection = item != nullptr;
    ui->scriptListWidget->setVisible(hasSelection);
    ui->scriptEmptyState->setVisible(!hasSelection);
    // Let the empty state absorb the leftover vertical space. Otherwise the
    // header row stretches and the "0 个" label becomes a tall pill.
    ui->scriptEmptyState->setSizePolicy(
        QSizePolicy::Preferred,
        hasSelection ? QSizePolicy::Preferred : QSizePolicy::Expanding);
    ui->scriptDetailPanel->setVisible(hasSelection);
    ui->duplicateScriptButton->setVisible(hasSelection);
    ui->renameScriptButton->setVisible(hasSelection);
    ui->deleteScriptButton->setVisible(hasSelection);
    ui->editTagsButton->setVisible(hasSelection);

    if (!hasSelection) {
        ui->scriptDetailNameLabel->setText(
            QStringLiteral("尚未选择脚本"));
        ui->scriptDetailMetaLabel->setText(
            QStringLiteral("选择一个脚本查看事件数量与可执行操作。"));
        updateScriptActionsEnabled();
        return;
    }

    QString name = item->data(Qt::UserRole + 1).toString();
    if (name.isEmpty()) name = item->text();
    const QVariant idValue = item->data(Qt::UserRole);
    const int id = idValue.isValid() ? idValue.toInt() : -1;

    ui->scriptDetailNameLabel->setText(name);
    ui->scriptDetailNameLabel->setToolTip(name);
    if (id >= 0) {
        const ScriptDocument document =
            m_coreService->getScriptDocument(id);
        QString target = QStringLiteral("未记录环境");
        if (document.metadata.isValid()) {
            target = document.metadata.windowScoped
                ? (document.metadata.targetProcess.isEmpty()
                       ? QStringLiteral("窗口")
                       : document.metadata.targetProcess)
                : QStringLiteral("全部桌面");
        }
        QString recorded;
        if (document.metadata.recordedAt.isValid()) {
            recorded = document.metadata.recordedAt.toString(
                QStringLiteral("yyyy-MM-dd HH:mm"));
        }
        QString tagsText = QStringLiteral("未设置");
        if (!document.tags.isEmpty()) {
            tagsText = document.tags.join(QStringLiteral(" · "));
        }
        const QString hotkeyText = document.hotkey.isEmpty()
            ? QStringLiteral("未设置")
            : document.hotkey;
        const QString scheduleText = document.scheduled
            ? QStringLiteral("每日 %1").arg(document.scheduleTime)
            : QStringLiteral("未设置");
        ui->scriptDetailMetaLabel->setText(
            QStringLiteral("%1 个事件 · %2 · 录制于 %3\n标签：%4 · 快捷键：%5\n定时：%6")
                .arg(document.events.size())
                .arg(target)
                .arg(recorded.isEmpty() ? QStringLiteral("未记录") : recorded)
                .arg(tagsText, hotkeyText, scheduleText));
        const QSignalBlocker blocker(ui->homeScriptCombo);
        const int comboIndex = ui->homeScriptCombo->findData(id);
        if (comboIndex >= 0) {
            ui->homeScriptCombo->setCurrentIndex(comboIndex);
        }
    } else {
        ui->scriptDetailMetaLabel->setText(
            QStringLiteral("这个脚本来自当前视图。"));
    }
    updateScriptActionsEnabled();
}

void MainWindow::updateScriptActionsEnabled()
{
    const bool hasSelection =
        ui->scriptListWidget->currentItem() != nullptr;
    const bool idle = !m_recordingView
        && m_playbackView == PlaybackState::Stopped
        && !m_coreService->isRecording()
        && m_coreService->getPlaybackState() == PlaybackState::Stopped;
    const bool canEdit = hasSelection && idle;
    ui->renameScriptButton->setEnabled(canEdit);
    ui->deleteScriptButton->setEnabled(canEdit);
    ui->duplicateScriptButton->setEnabled(canEdit);
    ui->editTagsButton->setEnabled(canEdit);
    ui->editScriptButton->setEnabled(canEdit);
    ui->exportScriptButton->setEnabled(canEdit);
    ui->importScriptButton->setEnabled(idle);
    ui->detailPlayButton->setEnabled(canEdit);
    ui->playButton->setEnabled(
        m_homeMode == HomeMode::Playback && canEdit);
}

void MainWindow::populateHomeScriptCombo(
    const QList<QPair<int, QString>> &scripts)
{
    const QSignalBlocker blocker(ui->homeScriptCombo);
    const QVariant previousValue = ui->homeScriptCombo->currentData();
    const int previousId =
        previousValue.isValid() ? previousValue.toInt() : -1;
    ui->homeScriptCombo->clear();
    for (const auto &script : scripts) {
        ui->homeScriptCombo->addItem(script.second, script.first);
    }
    if (scripts.isEmpty()) {
        ui->homeScriptCombo->setCurrentIndex(-1);
        return;
    }

    int targetId = previousId;
    if (targetId < 0) targetId = scripts.first().first;
    const int targetIndex = ui->homeScriptCombo->findData(targetId);
    ui->homeScriptCombo->setCurrentIndex(
        targetIndex >= 0 ? targetIndex : 0);
}

void MainWindow::selectScriptById(int scriptId)
{
    if (scriptId < 0) return;
    for (int row = 0; row < ui->scriptListWidget->count(); ++row) {
        QListWidgetItem *item = ui->scriptListWidget->item(row);
        if (item->data(Qt::UserRole).toInt() == scriptId) {
            m_updatingScriptSelection = true;
            ui->scriptListWidget->setCurrentRow(row);
            m_updatingScriptSelection = false;
            refreshScriptSelection();
            refreshHomeStage();
            return;
        }
    }
}

void MainWindow::onRecordButtonClicked()
{
    if (!confirmDiscardPendingRecording()) return;
    const quintptr handle =
        static_cast<quintptr>(
            ui->targetWindowCombo->currentData().toULongLong());
    m_coreService->setCaptureWindow(
        handle, ui->targetWindowCombo->currentText());
    m_coreService->startRecording();
}

void MainWindow::onRecordHotkey()
{
    if (QApplication::activeModalWidget() != nullptr) return;
    if (m_coreService->isRecording()) {
        onStopRecordButtonClicked();
        return;
    }
    if (m_coreService->getPlaybackState() != PlaybackState::Stopped) {
        showMessage(QStringLiteral("回放进行中，请先停止回放再录制。"), true);
        return;
    }
    onRecordButtonClicked();
}

void MainWindow::onPlaybackHotkey()
{
    if (QApplication::activeModalWidget() != nullptr) return;
    if (m_coreService->getPlaybackState() != PlaybackState::Stopped) {
        onStopPlayButtonClicked();
        return;
    }
    if (m_coreService->isRecording()) {
        showMessage(QStringLiteral("录制进行中，请先停止录制再回放。"), true);
        return;
    }
    onPlayButtonClicked();
}

bool MainWindow::confirmDiscardPendingRecording()
{
    if (!m_coreService->hasRecordingData()) return true;
    const auto reply = QMessageBox::question(
        this, QStringLiteral("确认开始新录制"),
        QStringLiteral(
            "当前还有尚未保存的录制。开始新录制会丢弃这些事件，确定继续吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return reply == QMessageBox::Yes;
}

void MainWindow::onStopRecordButtonClicked()
{
    m_coreService->stopRecording();
}

void MainWindow::onPlayButtonClicked()
{
    if (currentScriptId() < 0) {
        showMessage(QStringLiteral(
            "请先在脚本库中选择要回放的脚本。"));
        showPage(1);
        ui->scriptListWidget->setFocus();
        return;
    }
    beginGuardedPlayback(currentScriptId());
}

void MainWindow::beginGuardedPlayback(int scriptId)
{
    ScriptDocument document =
        m_coreService->getScriptDocument(scriptId);
    if (document.events.isEmpty()) {
        showMessage(QStringLiteral("脚本为空或不存在。"), true);
        return;
    }

    const PlaybackEnvironment environment =
        PlaybackSafety::captureEnvironment();
    const PlaybackAssessment assessment =
        PlaybackSafety::evaluate(document, environment);
    if (!WindowHelpers::isOwnProcessWindow(
            WindowHelpers::foregroundRootWindow())) {
        PlaybackSafety::activateTarget(
            static_cast<quintptr>(winId()));
    }
    PlaybackGuardDialog dialog(document, assessment, this);
    dialog.raise();
    dialog.activateWindow();
    dialog.startButton()->setFocus();
    if (dialog.exec() != QDialog::Accepted) {
        AuditLog::append(QStringLiteral("guard.cancel"),
                         QStringLiteral("script=%1").arg(scriptId));
        return;
    }

    if (document.metadata.windowScoped) {
        const TargetResolution target =
            PlaybackSafety::resolveTarget(document.metadata, environment);
        if (target.handle == 0) {
            showMessage(
                QStringLiteral("无法定位目标窗口，未开始回放。"), true);
            return;
        }
        if (!PlaybackSafety::activateTarget(target.handle)) {
            showMessage(
                QStringLiteral(
                    "无法把目标窗口切到前台，未开始回放。请手动切换后重试。"),
                true);
            AuditLog::append(QStringLiteral("guard.activate.fail"),
                             QStringLiteral("script=%1").arg(scriptId));
            return;
        }
        document.metadata.targetHandle = target.handle;
        document.metadata.targetRect =
            WindowHelpers::windowRect(target.handle);
        QString startError;
        if (!PlaybackSafety::verifyInjectionStart(
                document.metadata,
                PlaybackSafety::captureEnvironment(),
                &startError)) {
            showMessage(
                QStringLiteral("回放前校验失败，未注入任何事件：%1")
                    .arg(startError),
                true);
            AuditLog::append(QStringLiteral("guard.start.fail"),
                             QStringLiteral("script=%1").arg(scriptId));
            return;
        }
    }

    m_hiddenForPlayback = true;
    hide();
    AuditLog::append(
        QStringLiteral("guard.decision"),
        QStringLiteral("script=%1 accepted=1 warnings=%2")
            .arg(scriptId)
            .arg(assessment.checks.size()));
    m_coreService->startPlayback(document, true);
    if (m_coreService->getPlaybackState() == PlaybackState::Stopped) {
        restoreAfterPlayback();
    }
}

void MainWindow::restoreAfterPlayback()
{
    if (!m_hiddenForPlayback) return;
    m_hiddenForPlayback = false;
    showNormal();
    raise();
    activateWindow();
}

QString MainWindow::hotkeyStatus() const
{
    if (!m_hotkeyManager->isRegistered()) {
        return QStringLiteral("unavailable");
    }
    return QStringLiteral(
        "Ctrl+Alt+F9/F10 registered; script hotkeys=%1")
        .arg(m_hotkeyManager->registeredScriptHotkeyCount());
}

void MainWindow::runSelfCheck()
{
    auto *manager = m_coreService->findChild<ScriptManager *>();
    if (!manager) {
        onLogMessage(QStringLiteral("自检: 脚本服务不可用"));
        return;
    }
    onLogMessage(QStringLiteral("自检: 数据目录 %1")
                     .arg(QFileInfo(manager->databasePath()).absolutePath()));
    onLogMessage(QStringLiteral("自检: 数据库 %1，脚本 %2 个，%3")
                     .arg(manager->isDatabaseReady()
                              ? QStringLiteral("就绪")
                              : QStringLiteral("不可用"))
                     .arg(manager->getAllScripts().size())
                     .arg(manager->hasMetadataColumn()
                              ? QStringLiteral("元数据已启用")
                              : QStringLiteral("无元数据模式")));
    if (manager->isReadOnly()) {
        onLogMessage(QStringLiteral("自检: 数据库为只读模式，无法保存脚本"));
    }
    onLogMessage(QStringLiteral("自检: 快捷键 %1").arg(hotkeyStatus()));
    onLogMessage(QStringLiteral("自检: 屏幕签名 %1")
                     .arg(WindowHelpers::screenSignature()));
}

void MainWindow::onSelfCheckClicked()
{
    runSelfCheck();
    showMessage(QStringLiteral("系统检查已写入活动记录。"));
}

void MainWindow::onExportDiagnosticsClicked()
{
    const QString suggested = QStringLiteral("ATSRP-diagnostics-%1.txt")
        .arg(QDateTime::currentDateTime().toString(
            QStringLiteral("yyyyMMdd-HHmmss")));
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出诊断信息"), suggested,
        QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty()) return;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        showMessage(QStringLiteral("无法写入诊断文件。"), true);
        return;
    }
    const QByteArray data = m_coreService->diagnosticsReport(
        hotkeyStatus()).toUtf8();
    if (file.write(data) != data.size() || !file.commit()) {
        showMessage(QStringLiteral("诊断文件写入失败。"), true);
        return;
    }
    AuditLog::append(QStringLiteral("diagnostics.export"));
    showMessage(QStringLiteral("诊断信息已导出。"));
}

void MainWindow::onOpenReportsClicked()
{
    QDir directory(DataPaths::reportsDirectory());
    directory.mkpath(QStringLiteral("."));
    if (!QDesktopServices::openUrl(
            QUrl::fromLocalFile(directory.absolutePath()))) {
        showMessage(QStringLiteral("无法打开运行报告目录。"), true);
    }
}

void MainWindow::onPauseButtonClicked()
{
    if (m_coreService->getPlaybackState() == PlaybackState::Paused) {
        m_coreService->resumePlayback();
    } else {
        m_coreService->pausePlayback();
    }
}

void MainWindow::onStopPlayButtonClicked()
{
    m_coreService->stopPlayback();
}

void MainWindow::onStepButtonClicked()
{
    m_coreService->stepPlayback();
}

void MainWindow::onSaveScriptButtonClicked()
{
    bool ok = false;
    const QString scriptName = QInputDialog::getText(
        this, QStringLiteral("保存脚本"),
        QStringLiteral("脚本名称:"),
        QLineEdit::Normal, QString(), &ok).trimmed();
    if (ok && !scriptName.isEmpty()) {
        m_coreService->saveRecording(scriptName);
    } else if (ok) {
        showMessage(QStringLiteral("脚本名称不能为空。"));
    }
}

void MainWindow::onDeleteScriptButtonClicked()
{
    if (currentScriptId() < 0) return;
    const int scriptId = currentScriptId();
    const QString scriptName = currentScriptName();
    const auto reply = QMessageBox::question(
        this, QStringLiteral("确认删除"),
        QStringLiteral("确定要删除脚本“%1”吗？此操作无法撤销。")
            .arg(scriptName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        QString taskError;
        if (!TaskScheduler::removeTask(scriptId, &taskError)) {
            showMessage(
                QStringLiteral("删除脚本前无法移除定时任务：%1")
                    .arg(taskError),
                true);
            return;
        }
        m_coreService->deleteScript(scriptId);
    }
}

void MainWindow::onRenameScriptButtonClicked()
{
    if (currentScriptId() < 0) return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, QStringLiteral("重命名脚本"),
        QStringLiteral("新名称:"),
        QLineEdit::Normal, currentScriptName(), &ok).trimmed();
    if (ok && !name.isEmpty()) {
        m_coreService->renameScript(currentScriptId(), name);
    }
}

void MainWindow::onDuplicateScriptButtonClicked()
{
    if (currentScriptId() < 0) return;
    QString newName;
    const int newId = m_coreService->duplicateScript(
        currentScriptId(), &newName);
    if (newId < 0) {
        showMessage(QStringLiteral("复制失败，请查看活动记录。"), true);
        return;
    }
    m_scriptFilter.clear();
    ui->scriptSearchEdit->clear();
    refreshScriptList();
    selectScriptById(newId);
    showMessage(QStringLiteral("已复制为“%1”。").arg(newName));
}

void MainWindow::onEditTagsButtonClicked()
{
    if (currentScriptId() < 0) return;
    const int id = currentScriptId();
    const ScriptDocument document = m_coreService->getScriptDocument(id);

    const bool hotkeysWereEnabled = m_hotkeyManager->hotkeysEnabled();
    m_hotkeyManager->setHotkeysEnabled(false);

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("脚本设置"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout();
    auto *tagsEdit = new QLineEdit(
        document.tags.join(QStringLiteral(", ")), &dialog);
    tagsEdit->setPlaceholderText(QStringLiteral("工作, 浏览器"));
    auto *hotkeyEdit = new QKeySequenceEdit(
        QKeySequence(document.hotkey), &dialog);
    hotkeyEdit->setObjectName(QStringLiteral("scriptHotkeyEdit"));
    hotkeyEdit->setMaximumSequenceLength(1);
    form->addRow(QStringLiteral("标签"), tagsEdit);
    form->addRow(QStringLiteral("快捷键"), hotkeyEdit);

    auto *scheduleCheck = new QCheckBox(
        QStringLiteral("每日定时运行"), &dialog);
    scheduleCheck->setObjectName(QStringLiteral("scriptScheduleCheck"));
    scheduleCheck->setChecked(document.scheduled);
    const QTime savedTime = QTime::fromString(
        document.scheduleTime, QStringLiteral("HH:mm"));
    auto *scheduleTimeEdit = new QTimeEdit(
        savedTime.isValid() ? savedTime : QTime(9, 0), &dialog);
    scheduleTimeEdit->setObjectName(QStringLiteral("scriptScheduleTime"));
    scheduleTimeEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    scheduleTimeEdit->setEnabled(document.scheduled);
    QObject::connect(scheduleCheck, &QCheckBox::toggled,
                     scheduleTimeEdit, &QWidget::setEnabled);
    auto *scheduleRow = new QWidget(&dialog);
    auto *scheduleLayout = new QHBoxLayout(scheduleRow);
    scheduleLayout->setContentsMargins(0, 0, 0, 0);
    scheduleLayout->addWidget(scheduleCheck);
    scheduleLayout->addWidget(scheduleTimeEdit);
    scheduleLayout->addStretch();
    form->addRow(QStringLiteral("定时"), scheduleRow);
    layout->addLayout(form);
    auto *hint = new QLabel(
        QStringLiteral(
            "快捷键需包含 Ctrl+Alt，例如 Ctrl+Alt+1；F9/F10 保留。"
            "留空表示不设置。\n"
            "定时任务由 Windows 任务计划程序在当前用户登录时运行，"
            "必须使用指定窗口录制；无人值守失败会写运行报告并返回非 0 退出码。"),
        &dialog);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText(
        QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(
        QStringLiteral("取消"));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted,
            &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected,
            &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) {
        m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
        return;
    }

    QString text = tagsEdit->text();
    text.replace(QStringLiteral("，"), QStringLiteral(","));
    text.replace(QStringLiteral("、"), QStringLiteral(","));
    QStringList tags;
    for (const QString &part : text.split(
             QRegularExpression(QStringLiteral("[,\\s]+")),
             Qt::SkipEmptyParts)) {
        const QString tag = part.trimmed();
        if (!tag.isEmpty() && !tags.contains(tag)) tags.append(tag);
    }

    const QString hotkey = hotkeyEdit->keySequence().toString(
        QKeySequence::PortableText);
    if (!hotkey.isEmpty()) {
        QString error;
        if (!HotkeyManager::validateSequence(hotkey, &error)) {
            m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
            QMessageBox::warning(this, QStringLiteral("快捷键无效"), error);
            return;
        }
    }

    const bool scheduled = scheduleCheck->isChecked();
    const QString scheduleTime = scheduleTimeEdit->time().toString(
        QStringLiteral("HH:mm"));
    if (scheduled
        && (!document.metadata.windowScoped
            || document.metadata.targetProcess.isEmpty())) {
        m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
        QMessageBox::warning(
            this, QStringLiteral("无法创建定时任务"),
            QStringLiteral(
                "定时任务只支持“指定窗口”录制的脚本，并且必须记录到目标进程。"
                "请重新用窗口范围录制。"));
        return;
    }

    if (!m_coreService->setScriptTags(id, tags)
        || !m_coreService->setScriptHotkey(id, hotkey)) {
        m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
        showMessage(QStringLiteral("脚本设置保存失败，请查看活动记录。"), true);
        return;
    }

    QString scheduleError;
    const bool scheduleChanged = scheduled
        ? TaskScheduler::createDailyTask(
              id, scheduleTime, QCoreApplication::applicationFilePath(),
              &scheduleError)
        : TaskScheduler::removeTask(id, &scheduleError);
    if (!scheduleChanged) {
        m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
        QMessageBox::warning(
            this, QStringLiteral("定时任务失败"), scheduleError);
        return;
    }
    if (!m_coreService->setScriptSchedule(id, scheduled, scheduleTime)) {
        if (scheduled) TaskScheduler::removeTask(id);
        m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
        showMessage(QStringLiteral("定时任务状态保存失败，请查看活动记录。"), true);
        return;
    }
    m_hotkeyManager->setHotkeysEnabled(hotkeysWereEnabled);
    refreshScriptList();
    selectScriptById(id);
    showMessage(scheduled
        ? QStringLiteral("脚本设置和每日定时已更新。")
        : QStringLiteral("脚本设置已更新。"));
}

void MainWindow::onScriptSearchChanged(const QString &text)
{
    m_scriptFilter = text.trimmed();
    refreshScriptList();
}

void MainWindow::onEditScriptButtonClicked()
{
    if (currentScriptId() < 0) return;
    const int id = currentScriptId();
    ScriptDocument document = m_coreService->getScriptDocument(id);
    if (document.events.isEmpty()) {
        showMessage(QStringLiteral("脚本为空或不存在。"), true);
        return;
    }
    ScriptEditorDialog dialog(document, this);
    if (dialog.exec() == QDialog::Accepted) {
        m_coreService->overwriteScript(
            id, document.name, dialog.events());
    }
}

void MainWindow::onImportScriptButtonClicked()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入脚本"), QString(),
        QStringLiteral("ATSRP 脚本 (*.json)"));
    if (path.isEmpty()) return;
    if (!m_coreService->importScriptFile(path)) {
        showMessage(QStringLiteral("导入失败，请查看活动记录。"), true);
    } else {
        showMessage(QStringLiteral("脚本已导入。"));
    }
}

void MainWindow::onExportScriptButtonClicked()
{
    if (currentScriptId() < 0) return;
    const auto warning = QMessageBox::warning(
        this, QStringLiteral("导出明文脚本"),
        QStringLiteral(
            "导出的 JSON 包含原始按键和窗口信息，可能包含密码等敏感内容。"
            "请妥善保管。"),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (warning != QMessageBox::Yes) return;
    QString suggested = currentScriptName();
    suggested.replace(QRegularExpression(R"([\\/:*?"<>|])"),
                      QStringLiteral("_"));
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出脚本"),
        suggested + QStringLiteral(".json"),
        QStringLiteral("ATSRP 脚本 (*.json)"));
    if (path.isEmpty()) return;
    if (!m_coreService->exportScriptFile(currentScriptId(), path)) {
        showMessage(QStringLiteral("导出失败，请查看活动记录。"), true);
    } else {
        showMessage(QStringLiteral("脚本已导出。"));
    }
}

void MainWindow::onRefreshWindowButtonClicked()
{
    refreshWindowList();
    showMessage(QStringLiteral("录制窗口列表已刷新。"));
}

void MainWindow::onRecordingStarted()
{
    m_homeMode = HomeMode::Record;
    m_recordingView = true;
    setOperatingStatus(
        QStringLiteral("recording"), QStringLiteral("正在录制"));
    clearMessage();
    refreshHomeStage();
}

void MainWindow::onRecordingStopped()
{
    m_recordingView = false;
    setOperatingStatus(
        QStringLiteral("idle"), QStringLiteral("就绪"));
    refreshHomeStage();
}

void MainWindow::onRecordingSaved()
{
    refreshHomeStage();
    showMessage(QStringLiteral("录制已保存到脚本库。"));
}

void MainWindow::onPlaybackStarted()
{
    m_homeMode = HomeMode::Playback;
    m_playbackView = PlaybackState::Playing;
    ui->playbackProgressBar->setRange(0, 100);
    ui->playbackProgressBar->setValue(0);
    setOperatingStatus(
        QStringLiteral("playing"), QStringLiteral("正在回放"));
    clearMessage();
    refreshHomeStage();
}

void MainWindow::onPlaybackPaused()
{
    m_homeMode = HomeMode::Playback;
    m_playbackView = PlaybackState::Paused;
    ui->pauseButton->setText(QStringLiteral("恢复回放"));
    setOperatingStatus(
        QStringLiteral("paused"), QStringLiteral("回放已暂停"));
    refreshHomeStage();
}

void MainWindow::onPlaybackResumed()
{
    m_playbackView = PlaybackState::Playing;
    ui->pauseButton->setText(QStringLiteral("暂停回放"));
    setOperatingStatus(
        QStringLiteral("playing"), QStringLiteral("正在回放"));
    refreshHomeStage();
}

void MainWindow::onPlaybackStopped()
{
    m_playbackView = PlaybackState::Stopped;
    ui->pauseButton->setText(QStringLiteral("暂停回放"));
    ui->playbackProgressBar->setRange(0, 100);
    ui->playbackProgressBar->setValue(0);
    setOperatingStatus(
        QStringLiteral("idle"), QStringLiteral("就绪"));
    refreshHomeStage();
    restoreAfterPlayback();
}

void MainWindow::onPlaybackProgressChanged(int current, int total)
{
    const int boundedTotal = qMax(0, total);
    ui->playbackProgressBar->setRange(0, boundedTotal);
    ui->playbackProgressBar->setValue(qBound(0, current, boundedTotal));
    ui->playbackProgressPanel->setVisible(boundedTotal > 0);
}

void MainWindow::setupTray()
{
    if (qEnvironmentVariableIsSet("ATSRP_DISABLE_TRAY")) return;
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;

    m_trayIcon = new QSystemTrayIcon(
        QIcon(QStringLiteral(":/icons/record.svg")), this);
    m_trayIcon->setToolTip(QStringLiteral("ATSRP 自动化工具"));
    m_trayMenu = new QMenu(this);
    m_trayIcon->setContextMenu(m_trayMenu);
    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick) {
                    showNormal();
                    raise();
                    activateWindow();
                }
            });
    rebuildTrayMenu();
    m_trayIcon->show();
}

void MainWindow::rebuildTrayMenu()
{
    if (!m_trayMenu) return;
    m_trayMenu->clear();
    m_trayPauseAction = nullptr;

    auto *showAction = m_trayMenu->addAction(
        QStringLiteral("显示主窗口"));
    connect(showAction, &QAction::triggered, this, [this] {
        showNormal();
        raise();
        activateWindow();
    });

    auto *scriptsMenu = m_trayMenu->addMenu(QStringLiteral("运行脚本"));
    const auto records = m_coreService->getScriptRecords();
    int shown = 0;
    for (const auto &record : records) {
        if (shown >= 30) break;
        const QString label = record.hotkey.isEmpty()
            ? record.name
            : QStringLiteral("%1\t%2").arg(record.name, record.hotkey);
        auto *action = scriptsMenu->addAction(label);
        connect(action, &QAction::triggered, this,
                [this, id = record.id] { runScriptFromTray(id); });
        ++shown;
    }
    if (shown == 0) {
        auto *emptyAction = scriptsMenu->addAction(
            QStringLiteral("暂无脚本"));
        emptyAction->setEnabled(false);
    }

    m_trayMenu->addSeparator();
    m_trayPauseAction = m_trayMenu->addAction(
        QStringLiteral("暂停快捷键"));
    m_trayPauseAction->setCheckable(true);
    {
        const QSignalBlocker blocker(m_trayPauseAction);
        m_trayPauseAction->setChecked(
            !m_hotkeyManager->hotkeysEnabled());
    }
    connect(m_trayPauseAction, &QAction::toggled,
            this, [this](bool paused) {
                m_hotkeyManager->setHotkeysEnabled(!paused);
                m_trayPauseAction->setText(
                    paused ? QStringLiteral("恢复快捷键")
                           : QStringLiteral("暂停快捷键"));
                onLogMessage(paused
                    ? QStringLiteral("全局快捷键已暂停")
                    : QStringLiteral("全局快捷键已恢复"));
            });

    m_trayMenu->addSeparator();
    auto *reportsAction = m_trayMenu->addAction(
        QStringLiteral("打开报告目录"));
    connect(reportsAction, &QAction::triggered,
            this, &MainWindow::onOpenReportsClicked);
    m_trayMenu->addSeparator();
    auto *quitAction = m_trayMenu->addAction(QStringLiteral("退出"));
    connect(quitAction, &QAction::triggered, this, [this] {
        m_quitRequested = true;
        close();
    });
}

void MainWindow::syncScriptHotkeys()
{
    if (!m_hotkeyManager) return;
    m_hotkeyManager->clearScriptHotkeys();
    if (!m_hotkeyManager->isRegistered()) {
        if (m_trayIcon) {
            m_trayIcon->setToolTip(
                QStringLiteral("ATSRP 自动化工具\n全局快捷键不可用"));
        }
        return;
    }

    int registered = 0;
    for (const auto &record : m_coreService->getScriptRecords()) {
        if (record.hotkey.isEmpty()) continue;
        QString error;
        if (!m_hotkeyManager->registerScriptHotkey(
                record.id, record.hotkey, &error)) {
            onLogMessage(
                QStringLiteral("脚本“%1”的快捷键不可用：%2")
                    .arg(record.name, error));
        } else {
            ++registered;
        }
    }
    if (m_trayIcon) {
        m_trayIcon->setToolTip(
            QStringLiteral("ATSRP 自动化工具\n脚本快捷键：%1 个")
                .arg(registered));
    }
}

void MainWindow::runScriptFromTray(int scriptId)
{
    if (m_coreService->isRecording()
        || m_coreService->getPlaybackState() != PlaybackState::Stopped) {
        showMessage(QStringLiteral("当前正在录制或回放，暂时不能运行其他脚本。"),
                    true);
        return;
    }
    showNormal();
    raise();
    activateWindow();
    showPage(1);
    selectScriptById(scriptId);
    beginGuardedPlayback(scriptId);
}

void MainWindow::onScriptHotkeyRequested(int scriptId)
{
    if (m_coreService->isRecording()
        || m_coreService->getPlaybackState() != PlaybackState::Stopped) {
        showMessage(QStringLiteral("当前正在录制或回放，暂时不能运行其他脚本。"),
                    true);
        return;
    }
    showNormal();
    raise();
    activateWindow();
    showPage(1);
    selectScriptById(scriptId);
    beginGuardedPlayback(scriptId);
}

void MainWindow::onScriptListUpdated()
{
    refreshScriptList();
    syncScriptHotkeys();
    rebuildTrayMenu();
}

void MainWindow::onLogMessage(const QString &message)
{
    ui->logTextEdit->append(
        QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss"))
        + QStringLiteral("  ")
        + message);
}

void MainWindow::onUserError(const QString &message)
{
    onLogMessage(QStringLiteral("错误: %1").arg(message));
    setOperatingStatus(
        QStringLiteral("error"), QStringLiteral("需要处理"));
    showMessage(
        QStringLiteral("%1 请查看“活动”页获取详情。").arg(message),
        true);
    statusBar()->showMessage(message, 8000);
    refreshHomeStage();
}

void MainWindow::refreshWindowList()
{
    const quintptr selected = static_cast<quintptr>(
        ui->targetWindowCombo->currentData().toULongLong());
    {
        const QSignalBlocker blocker(ui->targetWindowCombo);
        ui->targetWindowCombo->clear();
        ui->targetWindowCombo->addItem(
            QStringLiteral("全部桌面"),
            QVariant::fromValue<qulonglong>(0));
        for (const WindowInfo &window : WindowHelpers::topLevelWindows()) {
            const QString label = window.processName.isEmpty()
                ? window.title
                : QStringLiteral("%1 - %2")
                      .arg(window.processName, window.title);
            ui->targetWindowCombo->addItem(
                label, QVariant::fromValue<qulonglong>(window.handle));
        }
        for (int index = 0;
             index < ui->targetWindowCombo->count(); ++index) {
            if (ui->targetWindowCombo->itemData(index)
                    .toULongLong() == selected) {
                ui->targetWindowCombo->setCurrentIndex(index);
                break;
            }
        }
    }
    updateContextSummary();
}

void MainWindow::loadPlaybackSettings()
{
    QSettings settings;
    ui->speedSpinBox->setValue(
        settings.value(QStringLiteral("playback/speed"), 1.0).toDouble());
    ui->loopSpinBox->setValue(
        settings.value(QStringLiteral("playback/loops"), 1).toInt());
    ui->extraDelaySpinBox->setValue(
        settings.value(
            QStringLiteral("playback/extraDelayMs"), 0).toInt());
    ui->autoSaveCheckBox->setChecked(
        settings.value(QStringLiteral("capture/autoSave"), true).toBool());
    applyPlaybackSettings();
}

void MainWindow::applyPlaybackSettings()
{
    PlaybackOptions options;
    options.speed = ui->speedSpinBox->value();
    options.loopCount = ui->loopSpinBox->value();
    options.extraDelayMs = ui->extraDelaySpinBox->value();
    m_coreService->setPlaybackOptions(options);

    m_coreService->setAutoSaveEnabled(ui->autoSaveCheckBox->isChecked());
    QSettings settings;
    settings.setValue(QStringLiteral("playback/speed"), options.speed);
    settings.setValue(QStringLiteral("playback/loops"), options.loopCount);
    settings.setValue(
        QStringLiteral("playback/extraDelayMs"), options.extraDelayMs);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_trayIcon && m_trayIcon->isVisible()
        && !m_quitRequested
        && !QCoreApplication::closingDown()
        && m_coreService->getPlaybackState() == PlaybackState::Stopped
        && !m_hiddenForPlayback
        && !m_coreService->isRecording()
        && !m_coreService->hasRecordingData()) {
        hide();
        m_trayIcon->showMessage(
            QStringLiteral("ATSRP 自动化工具"),
            QStringLiteral("已隐藏到托盘，快捷键仍可使用；从托盘菜单退出。"),
            QSystemTrayIcon::Information, 2500);
        event->ignore();
        return;
    }

    if (m_coreService->getPlaybackState() != PlaybackState::Stopped
        || m_hiddenForPlayback) {
        m_coreService->stopPlayback();
        restoreAfterPlayback();
        AuditLog::append(QStringLiteral("playback.stop.on-close"));
    }
    if (m_coreService->isRecording() || m_coreService->hasRecordingData()) {
        const auto reply = QMessageBox::question(
            this, QStringLiteral("确认退出"),
            QStringLiteral(
                "当前录制尚未保存。退出会丢失已捕获的事件，确定退出吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateResponsiveLayout();
}

void MainWindow::updateResponsiveLayout()
{
    const bool compact = width() < 960;
    const bool veryCompact = width() < 840;

    ui->navigationRail->setFixedWidth(compact ? 76 : 104);
    updateNavigationLabelStyle(compact);
    ui->shortcutHintLabel->setVisible(!compact);
    ui->homeModeHintLabel->setVisible(!compact);
    ui->pageSubtitleLabel->setVisible(!veryCompact);
    ui->recentScriptsStrip->setVisible(!veryCompact);

    ui->workspaceLayout->setContentsMargins(
        compact ? 16 : 28, 18, compact ? 16 : 28, 16);
    ui->stageLayout->setContentsMargins(
        compact ? 18 : 30, compact ? 20 : 26,
        compact ? 18 : 30, compact ? 20 : 26);
    ui->scriptLibraryPanel->setMaximumWidth(compact ? 300 : 380);

    if (compact) {
        ui->scriptSplitter->setSizes({260, 440});
    }
    updateContextSummary();
}

void MainWindow::updateNavigationLabelStyle(bool compact)
{
    const auto style = compact
        ? Qt::ToolButtonIconOnly
        : Qt::ToolButtonTextUnderIcon;
    ui->homePageButton->setToolButtonStyle(style);
    ui->scriptsPageButton->setToolButtonStyle(style);
    ui->activityPageButton->setToolButtonStyle(style);
}

void MainWindow::updateContextSummary()
{
    QString prefix;
    QString value;
    if (m_homeMode == HomeMode::Record) {
        prefix = QStringLiteral("录制范围 · ");
        value = ui->targetWindowCombo->currentText();
        if (value.isEmpty()) value = QStringLiteral("全部桌面");
    } else {
        prefix = QStringLiteral("当前脚本 · ");
        value = currentScriptName();
        if (value.isEmpty()) value = QStringLiteral("尚未选择");
    }

    const QString full = prefix + value;
    const int available = width() < 960 ? 180 : 420;
    const QString elided = ui->contextSummaryLabel->fontMetrics().elidedText(
        full, Qt::ElideMiddle, available);
    ui->contextSummaryLabel->setText(elided);
    ui->contextSummaryLabel->setToolTip(full);
}

void MainWindow::setOperatingStatus(
    const QString &state, const QString &text)
{
    StatusIndicator::State indicatorState = StatusIndicator::State::Idle;
    if (state == QStringLiteral("recording")) {
        indicatorState = StatusIndicator::State::Recording;
    } else if (state == QStringLiteral("playing")) {
        indicatorState = StatusIndicator::State::Playing;
    } else if (state == QStringLiteral("paused")) {
        indicatorState = StatusIndicator::State::Paused;
    } else if (state == QStringLiteral("error")) {
        indicatorState = StatusIndicator::State::Error;
    }
    ui->operatingStatusBadge->setState(indicatorState, text);
}

void MainWindow::showMessage(const QString &message, bool error)
{
    ui->inlineMessageBanner->setProperty(
        "severity", error ? "error" : "info");
    ui->messageBannerLabel->setText(message);
    ui->inlineMessageBanner->setVisible(true);
    ui->inlineMessageBanner->style()->unpolish(ui->inlineMessageBanner);
    ui->inlineMessageBanner->style()->polish(ui->inlineMessageBanner);
    m_messageTimer->stop();
    if (!error) m_messageTimer->start();
}

void MainWindow::clearMessage()
{
    m_messageTimer->stop();
    ui->inlineMessageBanner->hide();
    ui->messageBannerLabel->clear();
}

int MainWindow::currentScriptId() const
{
    const QListWidgetItem *item = ui->scriptListWidget->currentItem();
    if (item) {
        const QVariant value = item->data(Qt::UserRole);
        return value.isValid() ? value.toInt() : -1;
    }
    const QVariant comboValue = ui->homeScriptCombo->currentData();
    return comboValue.isValid() ? comboValue.toInt() : -1;
}

QString MainWindow::currentScriptName() const
{
    const QListWidgetItem *item = ui->scriptListWidget->currentItem();
    if (item) {
        QString name = item->data(Qt::UserRole + 1).toString();
        if (name.isEmpty()) name = item->text();
        return name;
    }
    return ui->homeScriptCombo->currentText();
}
