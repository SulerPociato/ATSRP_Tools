#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMetaObject>

#include "service/coreservice.h"

class QButtonGroup;
class QCloseEvent;
class HotkeyManager;
class QPropertyAnimation;
class QResizeEvent;
class QTimer;
class QSystemTrayIcon;
class QMenu;
class QAction;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    int currentPageIndex() const;

protected:
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onRecordButtonClicked();
    void onStopRecordButtonClicked();
    void onPlayButtonClicked();
    void onRecordHotkey();
    void onPlaybackHotkey();
    void onPauseButtonClicked();
    void onStopPlayButtonClicked();
    void onStepButtonClicked();
    void onSaveScriptButtonClicked();
    void onDeleteScriptButtonClicked();
    void onRenameScriptButtonClicked();
    void onDuplicateScriptButtonClicked();
    void onEditTagsButtonClicked();
    void onScriptSearchChanged(const QString &text);
    void onEditScriptButtonClicked();
    void onScriptHotkeyRequested(int scriptId);
    void onImportScriptButtonClicked();
    void onExportScriptButtonClicked();
    void onRefreshWindowButtonClicked();
    void onSelfCheckClicked();
    void onExportDiagnosticsClicked();
    void onOpenReportsClicked();

    void onRecordingStarted();
    void onRecordingStopped();
    void onRecordingSaved();
    void onPlaybackStarted();
    void onPlaybackPaused();
    void onPlaybackResumed();
    void onPlaybackStopped();
    void onPlaybackProgressChanged(int current, int total);
    void onScriptListUpdated();
    void onLogMessage(const QString &message);
    void onUserError(const QString &message);

private:
    enum class HomeMode {
        Record,
        Playback
    };

    Ui::MainWindow *ui;
    CoreService *m_coreService;
    HotkeyManager *m_hotkeyManager;
    QButtonGroup *m_pageButtonGroup;
    QButtonGroup *m_modeButtonGroup;
    QPropertyAnimation *m_advancedAnimation;
    QMetaObject::Connection m_advancedAnimationConnection;
    QTimer *m_messageTimer;
    HomeMode m_homeMode = HomeMode::Record;
    bool m_recordingView = false;
    PlaybackState m_playbackView = PlaybackState::Stopped;
    bool m_advancedExpanded = false;
    bool m_updatingScriptSelection = false;
    bool m_hiddenForPlayback = false;
    bool m_quitRequested = false;
    QString m_scriptFilter;
    QSystemTrayIcon *m_trayIcon = nullptr;
    QMenu *m_trayMenu = nullptr;
    QAction *m_trayPauseAction = nullptr;

    void setupUI();
    void setupPageNavigation();
    void setupConnections();
    void setupTray();
    void rebuildTrayMenu();
    void syncScriptHotkeys();
    void runScriptFromTray(int scriptId);
    void showPage(int pageIndex);
    void setHomeMode(HomeMode mode);
    void setAdvancedOptionsExpanded(bool expanded, bool animated = true);
    void refreshHomeStage();
    void refreshScriptList();
    void refreshScriptSelection();
    void refreshWindowList();
    void loadPlaybackSettings();
    void applyPlaybackSettings();
    void updateResponsiveLayout();
    void updateNavigationLabelStyle(bool compact);
    void updateContextSummary();
    void selectScriptById(int scriptId);
    void setOperatingStatus(const QString &state,
                            const QString &text);
    void showMessage(const QString &message, bool error = false);
    void clearMessage();
    void updateScriptActionsEnabled();
    bool confirmDiscardPendingRecording();
    void beginGuardedPlayback(int scriptId);
    void restoreAfterPlayback();
    QString hotkeyStatus() const;
    void runSelfCheck();
    void populateHomeScriptCombo(
        const QList<QPair<int, QString>> &scripts);
    int currentScriptId() const;
    QString currentScriptName() const;
};

#endif // MAINWINDOW_H
