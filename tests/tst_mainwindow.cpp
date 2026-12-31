#include "mainwindow.h"
#include "driver/eventanchor.h"
#include "driver/hotkeymanager.h"
#include "driver/hotkeymanager.h"
#include "driver/windowhelpers.h"
#include "data/datapaths.h"
#include "data/scriptdocument.h"
#include "data/scriptfileservice.h"
#include "data/scriptmetadata.h"
#include "service/auditlog.h"
#include "service/diagnostics.h"
#include "service/inputfilters.h"
#include "service/playbacktiming.h"
#include "service/playbacksafety.h"
#include "service/taskscheduler.h"
#include "service/headlessrunner.h"
#include "testpaths.h"
#include "ui/apptheme.h"
#include "ui/playbackguarddialog.h"
#include "ui/scripteditordialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QtTest>

#include <algorithm>

namespace {

EventData makeMouseMove(quint64 timestamp,
                        const QPoint &position = QCursor::pos())
{
    EventData event;
    event.type = EventType::MOUSE_MOVE;
    event.position = position;
    event.timestamp = timestamp;
    event.description = QStringLiteral("move");
    return event;
}

ScriptMetadata makeMetadata(const QString &process,
                            const QString &windowClass = {},
                            quintptr handle = 0,
                            bool windowScoped = true)
{
    ScriptMetadata metadata;
    metadata.windowScoped = windowScoped;
    metadata.targetProcess = process;
    metadata.targetClass = windowClass;
    metadata.targetTitle = QStringLiteral("%1 window").arg(process);
    metadata.targetHandle = handle;
    metadata.targetRect = QRect(10, 20, 800, 600);
    metadata.virtualGeometry = QRect(0, 0, 1920, 1080);
    metadata.screenSignature = QStringLiteral("screen-a");
    metadata.recordedAt = QDateTime::currentDateTime();
    metadata.durationMs = 1200;
    return metadata;
}

EventData makeAnchoredKey(const QString &process,
                          const QString &windowClass = {},
                          quintptr handle = 0)
{
    EventData event;
    event.type = EventType::KEY_PRESS;
    event.keyCode = 65;
    event.timestamp = 1000;
    event.windowProcess = process;
    event.windowClass = windowClass;
    event.windowHandle = handle;
    return event;
}

PlaybackEnvironment makeEnvironment(const QString &foregroundProcess,
                                     const QString &foregroundClass = {})
{
    PlaybackEnvironment environment;
    environment.foregroundProcess = foregroundProcess;
    environment.foregroundClass = foregroundClass;
    environment.screenSignature = QStringLiteral("screen-a");
    environment.virtualGeometry = QRect(0, 0, 1920, 1080);
    WindowInfo window;
    window.handle = 100;
    window.title = QStringLiteral("%1 window").arg(foregroundProcess);
    window.processName = foregroundProcess;
    environment.windows.append(window);
    return environment;
}

}

class MainWindowTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qputenv("ATSRP_DISABLE_TRAY", "1");
        QStandardPaths::setTestModeEnabled(true);
        TestPaths::reset();
    }

    void init()
    {
        TestPaths::cleanDatabase();
    }

    void pausedPlaybackOffersResumeAndStep()
    {
        MainWindow window;

        auto *playButton = window.findChild<QPushButton *>("playButton");
        auto *pauseButton = window.findChild<QPushButton *>("pauseButton");
        auto *stepButton = window.findChild<QPushButton *>("stepButton");
        QVERIFY(playButton);
        QVERIFY(pauseButton);
        QVERIFY(stepButton);

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackPaused", Qt::DirectConnection));

        QCOMPARE(pauseButton->text(), QStringLiteral("恢复回放"));
        QVERIFY(pauseButton->isEnabled());
        QVERIFY(!playButton->isEnabled());
        QVERIFY(stepButton->isEnabled());
    }

    void homeIsDefaultAndAdvancedOptionsAreHidden()
    {
        MainWindow window;
        window.show();

        auto *stack = window.findChild<QStackedWidget *>("mainPageStack");
        auto *homeButton = window.findChild<QToolButton *>("homePageButton");
        auto *advanced = window.findChild<QWidget *>("advancedOptionsPanel");
        QVERIFY(stack);
        QVERIFY(homeButton);
        QVERIFY(advanced);

        QCOMPARE(stack->currentIndex(), 0);
        QVERIFY(homeButton->isChecked());
        QVERIFY(!advanced->isVisibleTo(&window));
    }

    void navigationSwitchesBetweenHomeScriptsAndActivity()
    {
        MainWindow window;
        window.show();

        auto *stack = window.findChild<QStackedWidget *>("mainPageStack");
        auto *scriptsButton =
            window.findChild<QToolButton *>("scriptsPageButton");
        auto *activityButton =
            window.findChild<QToolButton *>("activityPageButton");
        QVERIFY(stack);
        QVERIFY(scriptsButton);
        QVERIFY(activityButton);

        QTest::mouseClick(scriptsButton, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 1);
        QTest::mouseClick(activityButton, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 2);
    }

    void homeModeChangesPrimaryActionAndCopy()
    {
        MainWindow window;
        window.show();

        auto *playbackMode =
            window.findChild<QToolButton *>("playbackModeButton");
        auto *playButton = window.findChild<QPushButton *>("playButton");
        auto *stageTitle = window.findChild<QLabel *>("stageTitleLabel");
        QVERIFY(playbackMode);
        QVERIFY(playButton);
        QVERIFY(stageTitle);

        QTest::mouseClick(playbackMode, Qt::LeftButton);
        QVERIFY(playButton->isVisibleTo(&window));
        QVERIFY(stageTitle->text().contains(QStringLiteral("回放")));
    }

    void advancedDisclosureTogglesOptionsAndReportsState()
    {
        MainWindow window;
        window.show();

        auto *button =
            window.findChild<QToolButton *>("advancedOptionsButton");
        auto *panel = window.findChild<QWidget *>("advancedOptionsPanel");
        QVERIFY(button);
        QVERIFY(panel);
        QVERIFY(!panel->isVisibleTo(&window));

        QTest::mouseClick(button, Qt::LeftButton);
        QTRY_VERIFY(panel->isVisibleTo(&window));
        QVERIFY(button->isChecked());

        QTest::mouseClick(button, Qt::LeftButton);
        QTRY_VERIFY(!panel->isVisibleTo(&window));
        QVERIFY(!button->isChecked());
    }

    void recordingStateUsesOnePrimaryStopAction()
    {
        MainWindow window;
        window.show();

        auto *recordButton = window.findChild<QPushButton *>("recordButton");
        auto *stopButton =
            window.findChild<QPushButton *>("stopRecordButton");
        auto *status = window.findChild<QLabel *>("operatingStatusLabel");
        QVERIFY(recordButton);
        QVERIFY(stopButton);
        QVERIFY(status);

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordingStarted", Qt::DirectConnection));
        QVERIFY(stopButton->isVisibleTo(&window));
        QVERIFY(!recordButton->isVisibleTo(&window));
        QVERIFY(status->text().contains(QStringLiteral("录制")));
    }

    void scriptWorkspaceShowsAnActionableEmptyState()
    {
        MainWindow window;
        window.show();

        auto *scriptsButton =
            window.findChild<QToolButton *>("scriptsPageButton");
        auto *emptyState = window.findChild<QWidget *>("scriptEmptyState");
        auto *importButton =
            window.findChild<QPushButton *>("importScriptButton");
        QVERIFY(scriptsButton);
        QVERIFY(emptyState);
        QVERIFY(importButton);

        QTest::mouseClick(scriptsButton, Qt::LeftButton);
        QVERIFY(emptyState->isVisibleTo(&window));
        QVERIFY(importButton->isVisibleTo(&window));
    }

    void scriptWorkspaceHidesListWhenLibraryIsEmpty()
    {
        MainWindow window;
        window.show();
        auto *scriptsButton =
            window.findChild<QToolButton *>("scriptsPageButton");
        auto *list = window.findChild<QListWidget *>("scriptListWidget");
        auto *emptyState = window.findChild<QWidget *>("scriptEmptyState");
        QVERIFY(scriptsButton);
        QVERIFY(list);
        QVERIFY(emptyState);

        QTest::mouseClick(scriptsButton, Qt::LeftButton);
        QVERIFY(!list->isVisibleTo(&window));
        QVERIFY(emptyState->isVisibleTo(&window));
    }

    void scriptSelectionUpdatesDetailWithoutLeavingWorkspace()
    {
        MainWindow window;
        window.show();

        auto *scriptsButton =
            window.findChild<QToolButton *>("scriptsPageButton");
        auto *list = window.findChild<QListWidget *>("scriptListWidget");
        auto *detail =
            window.findChild<QLabel *>("scriptDetailNameLabel");
        auto *stack = window.findChild<QStackedWidget *>("mainPageStack");
        auto *core = window.findChild<CoreService *>();
        QVERIFY(scriptsButton);
        QVERIFY(list);
        QVERIFY(detail);
        QVERIFY(stack);
        QVERIFY(core);
        auto *manager = core->findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("示例脚本"), {makeMouseMove(100)}));
        QMetaObject::invokeMethod(
            &window, "onScriptListUpdated", Qt::DirectConnection);

        QTest::mouseClick(scriptsButton, Qt::LeftButton);
        QVERIFY(list->currentItem());
        QTRY_COMPARE(detail->text(), QStringLiteral("示例脚本"));
        QCOMPARE(stack->currentIndex(), 1);
    }

    void scriptSearchFiltersByNameAndTag()
    {
        MainWindow window;
        window.show();

        auto *core = window.findChild<CoreService *>();
        auto *manager = core ? core->findChild<ScriptManager *>() : nullptr;
        auto *search = window.findChild<QLineEdit *>("scriptSearchEdit");
        auto *list = window.findChild<QListWidget *>("scriptListWidget");
        auto *emptyTitle = window.findChild<QLabel *>(
            "scriptEmptyTitleLabel");
        QVERIFY(core);
        QVERIFY(manager);
        QVERIFY(search);
        QVERIFY(list);
        QVERIFY(emptyTitle);

        QVERIFY(manager->createScript(
            QStringLiteral("Edge 登录"), {makeMouseMove(100)}, {},
            {QStringLiteral("工作"), QStringLiteral("浏览器")}));
        QVERIFY(manager->createScript(
            QStringLiteral("报表导出"), {makeMouseMove(200)}, {},
            {QStringLiteral("工作")}));
        QMetaObject::invokeMethod(
            &window, "onScriptListUpdated", Qt::DirectConnection);
        QCOMPARE(list->count(), 2);

        search->setText(QStringLiteral("浏览器"));
        QCOMPARE(list->count(), 1);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Edge")));

        search->setText(QStringLiteral("工作"));
        QCOMPARE(list->count(), 2);

        search->setText(QStringLiteral("不存在"));
        QCOMPARE(list->count(), 0);
        QCOMPARE(emptyTitle->text(), QStringLiteral("没有匹配的脚本"));

        search->clear();
        QCOMPARE(list->count(), 2);
    }

    void duplicateScriptCopiesEventsAndTags()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("原脚本"), {makeMouseMove(100)}, {},
            {QStringLiteral("工作")}, QStringLiteral("Ctrl+Alt+9")));
        const int sourceId = manager->getAllScripts().first().first;

        QString newName;
        const int copyId = service.duplicateScript(sourceId, &newName);
        QVERIFY(copyId > 0);
        QVERIFY(copyId != sourceId);
        QCOMPARE(newName, QStringLiteral("原脚本 副本"));

        const ScriptDocument copy = service.getScriptDocument(copyId);
        QCOMPARE(copy.name, newName);
        QCOMPARE(copy.events.size(), 1);
        QCOMPARE(copy.tags, QStringList({QStringLiteral("工作")}));
        QVERIFY(copy.hotkey.isEmpty());
        QCOMPARE(service.getScriptDocument(sourceId).name,
                 QStringLiteral("原脚本"));
        QVERIFY(service.setScriptHotkey(
            sourceId, QStringLiteral("Ctrl+Alt+2")));
        QCOMPARE(service.getScriptDocument(sourceId).hotkey,
                 QStringLiteral("Ctrl+Alt+2"));
    }

    void compactWindowKeepsPrimaryActionVisible()
    {
        MainWindow window;
        window.resize(880, 600);
        window.show();

        auto *recordButton = window.findChild<QPushButton *>("recordButton");
        QVERIFY(recordButton);
        QTRY_VERIFY(recordButton->isVisibleTo(&window));

        window.resize(760, 560);
        QTRY_VERIFY(recordButton->isVisibleTo(&window));
    }

    void operatingStatusNeverReliesOnColorAlone()
    {
        MainWindow window;
        window.show();

        auto *status = window.findChild<QLabel *>("operatingStatusLabel");
        QVERIFY(status);
        QVERIFY(status->text().contains(QStringLiteral("就绪")));

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackPaused", Qt::DirectConnection));
        QVERIFY(status->text().contains(QStringLiteral("暂停")));
    }

    void saveButtonDisabledWithoutPendingRecordingData()
    {
        MainWindow window;
        auto *saveButton = window.findChild<QPushButton *>("saveScriptButton");
        QVERIFY(saveButton);
        QVERIFY(!saveButton->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordingStopped", Qt::DirectConnection));
        QVERIFY(!saveButton->isEnabled());
    }

    void recordingAndPlaybackControlsAreMutuallyExclusive()
    {
        MainWindow window;
        auto *recordButton = window.findChild<QPushButton *>("recordButton");
        auto *playButton = window.findChild<QPushButton *>("playButton");
        QVERIFY(recordButton);
        QVERIFY(playButton);

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordingStarted", Qt::DirectConnection));
        QVERIFY(!playButton->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordingStopped", Qt::DirectConnection));
        QVERIFY(recordButton->isEnabled());
        QVERIFY(!playButton->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackStarted", Qt::DirectConnection));
        QVERIFY(!recordButton->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackStopped", Qt::DirectConnection));
        QVERIFY(recordButton->isEnabled());
    }

    void eventDriverErrorsReachUiLog()
    {
        CoreService service;
        auto *eventDriver = service.findChild<EventDriver *>();
        QVERIFY(eventDriver);
        QSignalSpy logSpy(&service, &CoreService::logMessage);

        emit eventDriver->errorOccurred(QStringLiteral("hook failure"));

        QCOMPARE(logSpy.count(), 1);
        QVERIFY(logSpy.takeFirst().at(0).toString().contains(
            QStringLiteral("hook failure")));
    }

    void eventDriverRejectsClosedTargetWindow()
    {
        EventDriver eventDriver;
        QSignalSpy errorSpy(
            &eventDriver, &EventDriver::errorOccurred);
        eventDriver.setTargetWindow(0x1234);

        QVERIFY(!eventDriver.startCapture());
        QCOMPARE(errorSpy.count(), 1);
        QVERIFY(errorSpy.first().at(0).toString().contains(
            QStringLiteral("已关闭")));
        QVERIFY(!eventDriver.isCapturing());
    }

    void hotkeyManagerFailsGracefully()
    {
        HotkeyManager manager;
        QSignalSpy errorSpy(&manager, &HotkeyManager::errorOccurred);
        const bool registered = manager.registerHotkeys();
        if (!registered) {
            QVERIFY(!errorSpy.isEmpty());
            return;
        }
        // While the first manager owns the hotkeys, a second instance must not
        // pretend to have registered them.
        HotkeyManager second;
        QSignalSpy secondErrorSpy(&second, &HotkeyManager::errorOccurred);
        QVERIFY(!second.registerHotkeys());
        QVERIFY(!secondErrorSpy.isEmpty());
    }

    void windowEnumerationReturnsValidEntries()
    {
        const auto windows = WindowHelpers::topLevelWindows();
        QVERIFY(!windows.isEmpty());
        const DWORD ownProcess = GetCurrentProcessId();
        for (const WindowInfo &window : windows) {
            QVERIFY(window.handle != 0);
            QVERIFY(!window.title.isEmpty());
            DWORD processId = 0;
            GetWindowThreadProcessId(
                reinterpret_cast<HWND>(window.handle), &processId);
            QVERIFY(processId != ownProcess);
        }
    }

    void mainWindowExposesCaptureAndPlaybackOptions()
    {
        MainWindow window;
        auto *targetWindow = window.findChild<QComboBox *>("targetWindowCombo");
        auto *speed = window.findChild<QDoubleSpinBox *>("speedSpinBox");
        auto *loops = window.findChild<QSpinBox *>("loopSpinBox");
        auto *delay = window.findChild<QSpinBox *>("extraDelaySpinBox");
        auto *autoSave = window.findChild<QCheckBox *>("autoSaveCheckBox");
        QVERIFY(targetWindow);
        QVERIFY(speed);
        QVERIFY(loops);
        QVERIFY(delay);
        QVERIFY(autoSave);
        QVERIFY(targetWindow->count() >= 1);
        QCOMPARE(targetWindow->itemText(0), QStringLiteral("全部桌面"));
        QVERIFY(loops->minimum() == 1);
        QVERIFY(delay->minimum() == 0);
    }

    void databaseErrorsReachUiLog()
    {
        CoreService service;
        auto *scriptManager = service.findChild<ScriptManager *>();
        QVERIFY(scriptManager);
        QSignalSpy logSpy(&service, &CoreService::logMessage);

        emit scriptManager->databaseError(QStringLiteral("database failure"));

        QCOMPARE(logSpy.count(), 1);
        QVERIFY(logSpy.takeFirst().at(0).toString().contains(
            QStringLiteral("database failure")));
    }

    void scriptManagerReportsDatabaseOpenFailure()
    {
        auto directory = TestPaths::makeTempDir();
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("missing/scripts.db")));

        QVERIFY(!manager.isDatabaseReady());
        QVERIFY(!manager.lastError().isEmpty());
    }

    void scriptManagerRoundTripsEvents()
    {
        auto directory = TestPaths::makeTempDir();
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY2(manager.isDatabaseReady(),
                 qPrintable(manager.lastError()));

        EventData click;
        click.type = EventType::MOUSE_LEFT_PRESS;
        click.position = QPoint(12, 34);
        click.timestamp = 123456;
        click.description = QStringLiteral("click");

        EventData key;
        key.type = EventType::KEY_PRESS;
        key.keyCode = 65;
        key.timestamp = 123999;
        key.description = QStringLiteral("key");

        const QList<EventData> original{click, key};
        QVERIFY(manager.createScript(QStringLiteral("round-trip"), original));
        const auto scripts = manager.getAllScripts();
        QCOMPARE(scripts.size(), 1);
        QCOMPARE(scripts.first().second, QStringLiteral("round-trip"));

        const auto restored = manager.getScriptEvents(scripts.first().first);
        QCOMPARE(restored.size(), 2);
        QCOMPARE(restored.at(0).type, EventType::MOUSE_LEFT_PRESS);
        QCOMPARE(restored.at(0).position, QPoint(12, 34));
        QCOMPARE(restored.at(0).timestamp, quint64(123456));
        QCOMPARE(restored.at(0).description, QStringLiteral("click"));
        QCOMPARE(restored.at(1).type, EventType::KEY_PRESS);
        QCOMPARE(restored.at(1).keyCode, 65);
        QCOMPARE(restored.at(1).timestamp, quint64(123999));

        QVERIFY(manager.updateScript(
            scripts.first().first, QStringLiteral("updated"), {key}));
        QCOMPARE(manager.getAllScripts().first().second,
                 QStringLiteral("updated"));
        QCOMPARE(manager.getScriptEvents(scripts.first().first).size(), 1);

        QVERIFY(manager.deleteScript(scripts.first().first));
        QVERIFY(manager.getAllScripts().isEmpty());
    }

    void scriptManagerRoundTripsTagsAndHotkey()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("tags"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY2(manager.isDatabaseReady(),
                 qPrintable(manager.lastError()));
        QVERIFY(manager.hasTagsColumn());
        QVERIFY(manager.hasHotkeyColumn());

        EventData event;
        event.type = EventType::KEY_PRESS;
        event.keyCode = 65;
        event.timestamp = 1;
        QVERIFY(manager.createScript(
            QStringLiteral("tagged"), {event}, {},
            {QStringLiteral("工作"), QStringLiteral("浏览器")},
            QStringLiteral("Ctrl+Alt+1")));

        const int id = manager.getAllScripts().first().first;
        ScriptManager::ScriptRecord record = manager.getScriptRecord(id);
        QCOMPARE(record.name, QStringLiteral("tagged"));
        QCOMPARE(record.tags,
                 QStringList({QStringLiteral("工作"),
                              QStringLiteral("浏览器")}));
        QCOMPARE(record.hotkey, QStringLiteral("Ctrl+Alt+1"));

        QVERIFY(manager.setScriptTags(
            id, {QStringLiteral("报表"), QStringLiteral("工作")}));
        record = manager.getScriptRecord(id);
        QCOMPARE(record.tags,
                 QStringList({QStringLiteral("报表"),
                              QStringLiteral("工作")}));
        QVERIFY(manager.setScriptHotkey(id, QString()));
        QVERIFY(manager.getScriptRecord(id).hotkey.isEmpty());

        QVERIFY(manager.updateScript(
            id, QStringLiteral("renamed"), {event}));
        record = manager.getScriptRecord(id);
        QCOMPARE(record.name, QStringLiteral("renamed"));
        QCOMPARE(record.tags.size(), 2);
        QCOMPARE(record.tags.first(), QStringLiteral("报表"));
    }

    void scriptHotkeyValidationRules()
    {
        QString error;
        QVERIFY2(HotkeyManager::validateSequence(
                     QStringLiteral("Ctrl+Alt+1"), &error),
                 qPrintable(error));
        QVERIFY(HotkeyManager::validateSequence(
            QStringLiteral("Ctrl+Alt+Shift+F12"), &error));
        QVERIFY(!HotkeyManager::validateSequence(
            QStringLiteral("Ctrl+1"), &error));
        QVERIFY(!HotkeyManager::validateSequence(
            QStringLiteral("Alt+1"), &error));
        QVERIFY(!HotkeyManager::validateSequence(
            QStringLiteral("Ctrl+Alt+F9"), &error));
        QVERIFY(!HotkeyManager::validateSequence(
            QStringLiteral("Ctrl+Alt+F10"), &error));
        QVERIFY(!HotkeyManager::validateSequence(
            QStringLiteral("Shift+Alt+1"), &error));
    }

    void scriptHotkeyRegistersWhenAvailable()
    {
        HotkeyManager manager;
        if (!manager.registerHotkeys()) {
            QSKIP("global hotkeys unavailable in this session");
        }
        QString error;
        QVERIFY2(manager.registerScriptHotkey(
                     42, QStringLiteral("Ctrl+Alt+Shift+F12"), &error),
                 qPrintable(error));
        QCOMPARE(manager.registeredScriptHotkeyCount(), 1);
        manager.unregisterScriptHotkey(42);
        QCOMPARE(manager.registeredScriptHotkeyCount(), 0);
    }

    void scriptManagerRejectsDuplicateNames()
    {
        auto directory = TestPaths::makeTempDir();
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        EventData event;
        event.type = EventType::KEY_PRESS;
        event.keyCode = 65;
        event.timestamp = 1;

        QVERIFY(manager.createScript(QStringLiteral("Duplicate"), {event}));
        QVERIFY(!manager.createScript(QStringLiteral(" duplicate "), {event}));
        QVERIFY(manager.lastError().contains(QStringLiteral("已存在")));
    }

    void scriptEditorDeletesAndReordersEvents()
    {
        ScriptDocument document;
        document.name = QStringLiteral("editor");
        EventData first;
        first.type = EventType::KEY_PRESS;
        first.keyCode = 65;
        first.timestamp = 100;
        EventData second;
        second.type = EventType::KEY_RELEASE;
        second.keyCode = 65;
        second.timestamp = 200;
        document.events = {first, second};

        ScriptEditorDialog dialog(document);
        auto *table = dialog.findChild<QTableWidget *>("eventTable");
        auto *deleteButton =
            dialog.findChild<QPushButton *>("deleteEventButton");
        auto *moveUpButton =
            dialog.findChild<QPushButton *>("moveEventUpButton");
        QVERIFY(table);
        QVERIFY(deleteButton);
        QVERIFY(moveUpButton);

        table->selectRow(1);
        QTest::mouseClick(moveUpButton, Qt::LeftButton);
        QCOMPARE(dialog.events().at(0).type, EventType::KEY_RELEASE);

        table->selectRow(0);
        QTest::mouseClick(deleteButton, Qt::LeftButton);
        QCOMPARE(dialog.events().size(), 1);
        QCOMPARE(dialog.events().first().type, EventType::KEY_PRESS);
    }

    void scriptEditorEditsFieldsAndUndo()
    {
        ScriptDocument document;
        document.name = QStringLiteral("editor-fields");
        EventData first;
        first.type = EventType::KEY_PRESS;
        first.keyCode = 65;
        first.timestamp = 100;
        EventData second;
        second.type = EventType::KEY_PRESS;
        second.keyCode = 66;
        second.timestamp = 300;
        document.events = {first, second};

        ScriptEditorDialog dialog(document);
        auto *table = dialog.findChild<QTableWidget *>("eventTable");
        auto *undoButton =
            dialog.findChild<QPushButton *>("undoEventEditButton");
        auto *redoButton =
            dialog.findChild<QPushButton *>("redoEventEditButton");
        auto *waitButton =
            dialog.findChild<QPushButton *>("insertWaitButton");
        QVERIFY(table);
        QVERIFY(undoButton);
        QVERIFY(redoButton);
        QVERIFY(waitButton);

        table->setItem(1, 2, new QTableWidgetItem(QStringLiteral("500 ms")));
        QTRY_COMPARE(dialog.events().at(1).timestamp, quint64(600));
        QCOMPARE(dialog.events().at(0).timestamp, quint64(100));

        table->setItem(1, 3, new QTableWidgetItem(QStringLiteral("VK 90")));
        QTRY_COMPARE(dialog.events().at(1).keyCode, 90);

        QTest::mouseClick(undoButton, Qt::LeftButton);
        QCOMPARE(dialog.events().at(1).keyCode, 66);
        QCOMPARE(dialog.events().at(1).timestamp, quint64(600));

        QTest::mouseClick(redoButton, Qt::LeftButton);
        QCOMPARE(dialog.events().at(1).keyCode, 90);

        table->selectRow(1);
        QTest::mouseClick(waitButton, Qt::LeftButton);
        QCOMPARE(dialog.events().at(1).timestamp, quint64(1600));

        QTest::mouseClick(undoButton, Qt::LeftButton);
        QCOMPARE(dialog.events().at(1).timestamp, quint64(600));
    }

    void extendedStepsRoundTripJsonAndDatabase()
    {
        ScriptDocument document;
        document.name = QStringLiteral("extended-steps");
        EventData text;
        text.type = EventType::TEXT;
        text.text = QStringLiteral("你好\nATSRP");
        text.timestamp = 100;
        text.description = QStringLiteral("文本输入");
        EventData key;
        key.type = EventType::KEY_TAP;
        key.keyCode = VK_RETURN;
        key.timestamp = 200;
        key.description = QStringLiteral("回车");
        EventData comment;
        comment.type = EventType::COMMENT;
        comment.text = QStringLiteral("这里是说明");
        comment.timestamp = 300;
        comment.description = QStringLiteral("这里是说明");
        EventData wait;
        wait.type = EventType::WAIT;
        wait.durationMs = 750;
        wait.timestamp = 400;
        wait.description = QStringLiteral("等待");
        document.events = {text, key, comment, wait};
        QVERIFY2(document.isValid(), "extended steps should be valid");
        QVERIFY(EventAnchor::requiresCheck(EventType::TEXT));
        QVERIFY(EventAnchor::requiresCheck(EventType::KEY_TAP));
        QVERIFY(!EventAnchor::requiresCheck(EventType::COMMENT));

        auto directory = TestPaths::makeTempDir(QStringLiteral("steps"));
        QVERIFY(directory->isValid());
        const QString path =
            directory->filePath(QStringLiteral("steps.json"));
        QString error;
        QVERIFY2(ScriptFileService::save(document, path, &error),
                 qPrintable(error));
        ScriptDocument restored;
        QVERIFY2(ScriptFileService::load(path, &restored, &error),
                 qPrintable(error));
        QCOMPARE(restored.events.size(), 4);
        QCOMPARE(restored.events.at(0).type, EventType::TEXT);
        QCOMPARE(restored.events.at(0).text, QStringLiteral("你好\nATSRP"));
        QCOMPARE(restored.events.at(1).type, EventType::KEY_TAP);
        QCOMPARE(restored.events.at(1).keyCode, int(VK_RETURN));
        QCOMPARE(restored.events.at(2).type, EventType::COMMENT);
        QCOMPARE(restored.events.at(2).text, QStringLiteral("这里是说明"));
        QCOMPARE(restored.events.at(3).type, EventType::WAIT);
        QCOMPARE(restored.events.at(3).durationMs, 750);

        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());
        QVERIFY(manager.createScript(
            document.name, document.events));
        const int id = manager.getAllScripts().first().first;
        const QList<EventData> events = manager.getScriptEvents(id);
        QCOMPARE(events.size(), 4);
        QCOMPARE(events.at(0).text, QStringLiteral("你好\nATSRP"));
        QCOMPARE(events.at(1).type, EventType::KEY_TAP);
        QCOMPARE(events.at(1).keyCode, int(VK_RETURN));
        QCOMPARE(events.at(2).type, EventType::COMMENT);
        QCOMPARE(events.at(3).type, EventType::WAIT);
        QCOMPARE(events.at(3).durationMs, 750);

        ScriptDocument invalid = document;
        invalid.events[0].text.clear();
        QVERIFY(!invalid.isValid());
        invalid = document;
        invalid.events[1].keyCode = 0;
        QVERIFY(!invalid.isValid());
        invalid = document;
        invalid.events[3].durationMs = 0;
        QVERIFY(!invalid.isValid());
    }

    void relativeCoordinatesRoundTripAndResolve()
    {
        EventData event;
        event.type = EventType::MOUSE_LEFT_PRESS;
        event.position = QPoint(500, 400);
        event.relativeToWindow = true;
        event.windowOffset = QPoint(25, 35);
        event.timestamp = 1000;
        event.description = QStringLiteral("relative click");

        QCOMPARE(PlaybackSafety::resolveEventPosition(
                     event, QRect(100, 200, 800, 600)),
                 QPoint(125, 235));
        QVERIFY(PlaybackSafety::usesRelativeCoordinates({event}));
        event.relativeToWindow = false;
        QCOMPARE(PlaybackSafety::resolveEventPosition(
                     event, QRect(100, 200, 800, 600)),
                 QPoint(500, 400));

        event.relativeToWindow = true;
        ScriptDocument document;
        document.name = QStringLiteral("relative");
        document.events = {event};
        const QJsonObject json = scriptDocumentToJson(document);
        ScriptDocument parsed;
        QString error;
        QVERIFY2(scriptDocumentFromJson(json, &parsed, &error),
                 qPrintable(error));
        QVERIFY(parsed.events.first().relativeToWindow);
        QCOMPARE(parsed.events.first().windowOffset, QPoint(25, 35));

        auto directory = TestPaths::makeTempDir(QStringLiteral("relative"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());
        QVERIFY(manager.createScript(document.name, document.events));
        const int id = manager.getAllScripts().first().first;
        const QList<EventData> events = manager.getScriptEvents(id);
        QCOMPARE(events.size(), 1);
        QVERIFY(events.first().relativeToWindow);
        QCOMPARE(events.first().windowOffset, QPoint(25, 35));

        ScriptEditorDialog dialog(document);
        auto *table = dialog.findChild<QTableWidget *>("eventTable");
        QVERIFY(table);
        table->setItem(0, 3, new QTableWidgetItem(QStringLiteral("(30, 40)")));
        QTRY_COMPARE(dialog.events().first().windowOffset, QPoint(30, 40));
        QCOMPARE(dialog.events().first().position, QPoint(500, 400));
    }

    void scriptEditorInsertsTextKeyComment()
    {
        ScriptDocument document;
        document.name = QStringLiteral("insert-steps");
        EventData source;
        source.type = EventType::MOUSE_MOVE;
        source.position = QPoint(10, 20);
        source.timestamp = 1000;
        source.windowProcess = QStringLiteral("Notepad");
        source.windowClass = QStringLiteral("Notepad");
        source.windowHandle = 12345;
        document.events = {source};

        ScriptEditorDialog dialog(document);
        auto *table = dialog.findChild<QTableWidget *>("eventTable");
        auto *undoButton =
            dialog.findChild<QPushButton *>("undoEventEditButton");
        QVERIFY(table);
        QVERIFY(undoButton);

        EventData text;
        text.type = EventType::TEXT;
        text.text = QStringLiteral("输入内容");
        text.description = QStringLiteral("文本输入");
        dialog.insertStep(text, 1);
        QCOMPARE(dialog.events().size(), 2);
        QCOMPARE(dialog.events().at(1).type, EventType::TEXT);
        QCOMPARE(dialog.events().at(1).text, QStringLiteral("输入内容"));
        QCOMPARE(dialog.events().at(1).windowProcess,
                 QStringLiteral("Notepad"));
        QVERIFY(dialog.events().at(1).timestamp
                > dialog.events().at(0).timestamp);

        table->setItem(
            1, 3,
            new QTableWidgetItem(QStringLiteral("第一行⏎第二行")));
        QTRY_COMPARE(dialog.events().at(1).text,
                     QStringLiteral("第一行\n第二行"));

        EventData key;
        key.type = EventType::KEY_TAP;
        key.keyCode = VK_RETURN;
        key.description = QStringLiteral("回车");
        dialog.insertStep(key, 2);
        QCOMPARE(dialog.events().size(), 3);
        QCOMPARE(dialog.events().at(2).type, EventType::KEY_TAP);
        QCOMPARE(dialog.events().at(2).keyCode, int(VK_RETURN));

        EventData comment;
        comment.type = EventType::COMMENT;
        comment.text = QStringLiteral("注释内容");
        comment.description = QStringLiteral("注释内容");
        dialog.insertStep(comment, 3);
        QCOMPARE(dialog.events().size(), 4);
        QCOMPARE(dialog.events().at(3).type, EventType::COMMENT);

        EventData wait;
        wait.type = EventType::WAIT;
        wait.durationMs = 600;
        wait.description = QStringLiteral("等待");
        dialog.insertStep(wait, 4);
        QCOMPARE(dialog.events().size(), 5);
        QCOMPARE(dialog.events().at(4).type, EventType::WAIT);
        QCOMPARE(dialog.events().at(4).durationMs, 600);

        QTest::mouseClick(undoButton, Qt::LeftButton);
        QCOMPARE(dialog.events().size(), 4);
    }

    void commentStepIsANoOp()
    {
        EventDriver driver;
        EventData comment;
        comment.type = EventType::COMMENT;
        comment.text = QStringLiteral("说明");
        QVERIFY(driver.playEvent(comment));
    }

    void scriptScheduleRoundTripsAndValidates()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("schedule"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());
        QVERIFY(manager.hasScheduleColumns());
        QVERIFY(manager.createScript(
            QStringLiteral("daily"), {makeMouseMove(100)}));
        const int id = manager.getAllScripts().first().first;

        QVERIFY(manager.setScriptSchedule(
            id, true, QStringLiteral("09:30")));
        ScriptManager::ScriptRecord record = manager.getScriptRecord(id);
        QVERIFY(record.scheduled);
        QCOMPARE(record.scheduleTime, QStringLiteral("09:30"));

        QVERIFY(!manager.setScriptSchedule(
            id, true, QStringLiteral("25:00")));
        QVERIFY(manager.getScriptRecord(id).scheduled);
        QCOMPARE(manager.getScriptRecord(id).scheduleTime,
                 QStringLiteral("09:30"));

        QVERIFY(manager.setScriptSchedule(id, false, QString()));
        QVERIFY(!manager.getScriptRecord(id).scheduled);
        QVERIFY(manager.getScriptRecord(id).scheduleTime.isEmpty());
    }

    void taskSchedulerBuildsDailyArguments()
    {
        QCOMPARE(TaskScheduler::taskName(7),
                 QStringLiteral("ATSRP_Tool_Scheduled_7"));
        const QStringList args = TaskScheduler::createDailyArguments(
            7, QStringLiteral("09:30"), QStringLiteral("C:\\ATSRP\\ATSRP_Tool.exe"));
        QVERIFY(args.contains(QStringLiteral("/Create")));
        QVERIFY(args.contains(QStringLiteral("/IT")));
        QVERIFY(args.contains(QStringLiteral("/SC")));
        QVERIFY(args.contains(QStringLiteral("DAILY")));
        QVERIFY(args.contains(QStringLiteral("09:30")));
        const int actionIndex = args.indexOf(QStringLiteral("/TR"));
        QVERIFY(actionIndex >= 0);
        QVERIFY(args.at(actionIndex + 1).contains(
            QStringLiteral("--run 7 --scheduled")));
        const QStringList remove = TaskScheduler::deleteArguments(7);
        QVERIFY(remove.contains(QStringLiteral("/Delete")));
        QVERIFY(remove.contains(TaskScheduler::taskName(7)));
    }

    void headlessRejectsUnapprovedAndDesktopScripts()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("not-approved"), {makeMouseMove(100)}));
        const int id = manager->getAllScripts().first().first;
        QCOMPARE(HeadlessRunner::runScheduled(id),
                 int(HeadlessRunner::NotApproved));

        QVERIFY(manager->setScriptSchedule(
            id, true, QStringLiteral("09:30")));
        QCOMPARE(HeadlessRunner::runScheduled(id),
                 int(HeadlessRunner::Unsafe));
    }

    void scriptFileRoundTripsVersionedJson()
    {
        auto directory = TestPaths::makeTempDir();
        QVERIFY(directory->isValid());
        const QString path = directory->filePath(QStringLiteral("script.json"));

        ScriptDocument document;
        document.name = QStringLiteral("file-round-trip");
        EventData event;
        event.type = EventType::MOUSE_WHEEL;
        event.position = QPoint(-20, 40);
        event.wheelDelta = -2;
        event.timestamp = 98765;
        event.description = QStringLiteral("wheel");
        document.events = {event};

        QString error;
        QVERIFY2(ScriptFileService::save(document, path, &error),
                 qPrintable(error));
        ScriptDocument restored;
        QVERIFY2(ScriptFileService::load(path, &restored, &error),
                 qPrintable(error));
        QCOMPARE(restored.name, QStringLiteral("file-round-trip"));
        QCOMPARE(restored.events.size(), 1);
        QCOMPARE(restored.events.first().type, EventType::MOUSE_WHEEL);
        QCOMPARE(restored.events.first().position, QPoint(-20, 40));
        QCOMPARE(restored.events.first().wheelDelta, -2);
        QCOMPARE(restored.events.first().timestamp, quint64(98765));
    }

    void scriptFileRejectsUnknownEventType()
    {
        auto directory = TestPaths::makeTempDir();
        QVERIFY(directory->isValid());
        const QString path = directory->filePath(QStringLiteral("invalid.json"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"format":"atsrp-script","version":1,"name":"bad","events":[{"type":"UNKNOWN"}]})");
        file.close();

        ScriptDocument document;
        QString error;
        QVERIFY(!ScriptFileService::load(path, &document, &error));
        QVERIFY(!error.isEmpty());
    }

    void importedScriptReceivesUniqueName()
    {
        const QString unique = ScriptFileService::uniqueName(
            QStringLiteral("demo"),
            {QStringLiteral("demo"), QStringLiteral("demo (2)")});
        QCOMPARE(unique, QStringLiteral("demo (3)"));
    }

    void serviceImportsAndExportsScriptFiles()
    {
        auto directory = TestPaths::makeTempDir();
        QVERIFY(directory->isValid());
        const QString sourcePath =
            directory->filePath(QStringLiteral("source.json"));
        const QString exportPath =
            directory->filePath(QStringLiteral("export.json"));

        ScriptDocument source;
        source.name = QStringLiteral("service-file-test");
        EventData event;
        event.type = EventType::KEY_PRESS;
        event.keyCode = 70;
        event.timestamp = 42;
        source.events = {event};
        QVERIFY(ScriptFileService::save(source, sourcePath));

        CoreService service;
        QString error;
        QVERIFY2(service.importScriptFile(sourcePath, &error),
                 qPrintable(error));
        const auto scripts = service.getScriptList();
        QVERIFY(!scripts.isEmpty());
        const auto imported = std::find_if(
            scripts.cbegin(), scripts.cend(),
            [](const QPair<int, QString> &script) {
                return script.second.startsWith(
                    QStringLiteral("service-file-test"));
            });
        QVERIFY(imported != scripts.cend());
        QVERIFY2(service.exportScriptFile(
                     imported->first, exportPath, &error),
                 qPrintable(error));

        ScriptDocument restored;
        QVERIFY2(ScriptFileService::load(exportPath, &restored, &error),
                 qPrintable(error));
        QCOMPARE(restored.events.size(), 1);
        QCOMPARE(restored.events.first().keyCode, 70);
    }

    void playbackDelayUsesTimeBeforeCurrentEvent()
    {
        QList<EventData> events(3);
        events[0].timestamp = 1000;
        events[1].timestamp = 1120;
        events[2].timestamp = 1300;

        QCOMPARE(playbackDelayMs(events, 0), quint64(0));
        QCOMPARE(playbackDelayMs(events, 1), quint64(120));
        QCOMPARE(playbackDelayMs(events, 2), quint64(180));
    }

    void playbackDelayIsBoundedAndToleratesOutOfOrderTimestamps()
    {
        QList<EventData> events(2);
        events[0].timestamp = 4000;
        events[1].timestamp = 9000;
        QCOMPARE(playbackDelayMs(events, 1), quint64(5000));

        events[1].timestamp = 3000;
        QCOMPARE(playbackDelayMs(events, 1), quint64(0));
    }

    void playbackDelayAppliesSpeedAndExtraDelay()
    {
        QList<EventData> events(2);
        events[0].timestamp = 1000;
        events[1].timestamp = 1200;
        PlaybackOptions options;
        options.speed = 2.0;
        options.extraDelayMs = 50;

        QCOMPARE(playbackDelayMs(events, 0, options), quint64(0));
        QCOMPARE(playbackDelayMs(events, 1, options), quint64(150));
    }

    void stopInterruptsRemainingPlaybackDelay()
    {
        QThread thread;
        PlaybackWorker worker;
        EventDriver eventDriver;
        worker.moveToThread(&thread);
        thread.start();

        QList<EventData> events{
            makeMouseMove(1000),
            makeMouseMove(2500)};

        QSignalSpy progressSpy(&worker, &PlaybackWorker::playbackProgress);
        QSignalSpy finishedSpy(&worker, &PlaybackWorker::playbackFinished);
        worker.setPlaybackState(PlaybackState::Playing);
        QVERIFY(QMetaObject::invokeMethod(
            &worker,
            [&worker, &eventDriver, &events] {
                worker.playEvents(events, &eventDriver);
            },
            Qt::QueuedConnection));

        QElapsedTimer firstEventTimer;
        firstEventTimer.start();
        while (progressSpy.count() < 2 && firstEventTimer.elapsed() < 1000) {
            QTest::qWait(10);
        }
        const bool firstEventPlayed = progressSpy.count() >= 2;
        if (!firstEventPlayed) {
            worker.setPlaybackState(PlaybackState::Stopped);
            finishedSpy.wait(2500);
            thread.quit();
            thread.wait(3000);
        }
        QVERIFY2(firstEventPlayed, "First playback event was not executed");

        worker.setPlaybackState(PlaybackState::Paused);
        QTest::qWait(50);
        worker.setPlaybackState(PlaybackState::Stopped);
        const bool stoppedPromptly = finishedSpy.wait(400);

        if (!finishedSpy.count()) {
            finishedSpy.wait(2500);
        }
        thread.quit();
        QVERIFY(thread.wait(3000));
        QVERIFY2(stoppedPromptly,
                 "Playback did not stop promptly while waiting between events");
    }

    void playbackRepeatsConfiguredNumberOfTimes()
    {
        QThread thread;
        PlaybackWorker worker;
        EventDriver eventDriver;
        worker.moveToThread(&thread);
        thread.start();

        QList<EventData> events{makeMouseMove(1000)};
        PlaybackOptions options;
        options.loopCount = 3;
        options.speed = 4.0;
        worker.setPlaybackOptions(options);
        worker.setPlaybackState(PlaybackState::Playing);

        QSignalSpy progressSpy(&worker, &PlaybackWorker::playbackProgress);
        QSignalSpy finishedSpy(&worker, &PlaybackWorker::playbackFinished);
        QVERIFY(QMetaObject::invokeMethod(
            &worker,
            [&worker, &eventDriver, &events] {
                worker.playEvents(events, &eventDriver);
            },
            Qt::QueuedConnection));
        const bool finished = finishedSpy.wait(2000);
        thread.quit();
        QVERIFY(thread.wait(1000));
        QVERIFY(finished);

        QVERIFY(!progressSpy.isEmpty());
        const QList<QVariant> finalProgress = progressSpy.last();
        QCOMPARE(finalProgress.at(0).toInt(), 3);
        QCOMPARE(finalProgress.at(1).toInt(), 3);
    }

    void userStopDoesNotReportPlaybackCompletion()
    {
        CoreService service;
        auto *scriptManager = service.findChild<ScriptManager *>();
        QVERIFY(scriptManager);

        QList<EventData> events{
            makeMouseMove(1000),
            makeMouseMove(3000)};
        QVERIFY(scriptManager->createScript(QStringLiteral("stop-test"), events));

        const auto scripts = scriptManager->getAllScripts();
        const auto target = std::find_if(
            scripts.cbegin(), scripts.cend(),
            [](const QPair<int, QString> &script) {
                return script.second == QStringLiteral("stop-test");
            });
        QVERIFY(target != scripts.cend());
        QSignalSpy logSpy(&service, &CoreService::logMessage);
        service.startPlayback(target->first);
        QTest::qWait(100);
        service.stopPlayback();
        QTest::qWait(250);

        for (const QList<QVariant> &entry : logSpy) {
            QVERIFY(!entry.at(0).toString().contains(
                QStringLiteral("回放完成")));
        }
    }

    void eventDataHasDeterministicDefaults()
    {
        EventData event;
        QCOMPARE(event.type, EventType::MOUSE_MOVE);
        QCOMPARE(event.keyCode, 0);
        QCOMPARE(event.wheelDelta, 0);
        QCOMPARE(event.timestamp, quint64(0));
        QVERIFY(event.position.isNull());
        QVERIFY(event.description.isEmpty());
    }

    void testDataDirectoryIsIsolated()
    {
        const QString dataDir =
            QString::fromLocal8Bit(qgetenv("ATSRP_DATA_DIR"));
        QCOMPARE(QDir(dataDir).absolutePath(),
                 QDir(TestPaths::dataDir()).absolutePath());
        QVERIFY(QSettings().fileName().startsWith(
            QDir(TestPaths::dataDir()).absolutePath()));

        ScriptManager manager;
        QVERIFY2(manager.isDatabaseReady(),
                 qPrintable(manager.lastError()));
        QVERIFY(QFileInfo(QDir(dataDir).filePath(
            QStringLiteral("scripts.db"))).exists());
    }

    void wheelDeltaSurvivesDatabaseRoundTrip()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("db"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());

        EventData wheel;
        wheel.type = EventType::MOUSE_WHEEL;
        wheel.position = QPoint(10, 20);
        wheel.wheelDelta = -3;
        wheel.timestamp = 1234;
        QVERIFY(manager.createScript(QStringLiteral("wheel"), {wheel}));

        const auto restored = manager.getScriptEvents(
            manager.getAllScripts().first().first);
        QCOMPARE(restored.size(), 1);
        QCOMPARE(restored.first().wheelDelta, -3);
    }

    void scriptListOrdersSameSecondScriptsNewestFirst()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("order"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());

        QVERIFY(manager.createScript(QStringLiteral("first"),
                                     {makeMouseMove(1)}));
        QVERIFY(manager.createScript(QStringLiteral("second"),
                                     {makeMouseMove(2)}));
        QVERIFY(manager.createScript(QStringLiteral("third"),
                                     {makeMouseMove(3)}));

        const auto scripts = manager.getAllScripts();
        QCOMPARE(scripts.size(), 3);
        QCOMPARE(scripts.at(0).second, QStringLiteral("third"));
        QCOMPARE(scripts.at(1).second, QStringLiteral("second"));
        QCOMPARE(scripts.at(2).second, QStringLiteral("first"));
    }

    void updatingScriptWithSameNameSucceeds()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("same-name"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());
        QVERIFY(manager.createScript(
            QStringLiteral("same-name"), {makeMouseMove(1)}));
        const int id = manager.getAllScripts().first().first;
        QVERIFY(manager.updateScript(
            id, QStringLiteral("same-name"), {makeMouseMove(2)}));
        QCOMPARE(manager.getScriptEvents(id).first().timestamp, quint64(2));
    }

    void updateAndDeleteRejectUnknownScriptIds()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("missing-id"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());

        QVERIFY(!manager.updateScript(
            424242, QStringLiteral("ghost"), {makeMouseMove(1)}));
        QVERIFY(manager.lastError().contains(QStringLiteral("不存在")));
        QVERIFY(!manager.deleteScript(424242));
        QVERIFY(manager.lastError().contains(QStringLiteral("不存在")));
    }

    void unknownEventTypeIsRejectedByPlayback()
    {
        EventDriver driver;
        EventData event;
        event.type = static_cast<EventType>(999);
        QVERIFY(!driver.playEvent(event));
    }

    void trailingHotkeySequenceIsStripped()
    {
        EventData control;
        control.type = EventType::KEY_PRESS;
        control.keyCode = VK_CONTROL;
        control.timestamp = 1000;
        EventData alt;
        alt.type = EventType::KEY_PRESS;
        alt.keyCode = VK_MENU;
        alt.timestamp = 1010;
        EventData f9;
        f9.type = EventType::KEY_PRESS;
        f9.keyCode = VK_F9;
        f9.timestamp = 1020;

        const auto stripped = InputFilters::stripTrailingHotkeySequence(
            {makeMouseMove(900), control, alt, f9});
        QCOMPARE(stripped.size(), 1);
        QCOMPARE(stripped.first().type, EventType::MOUSE_MOVE);

        EventData letter;
        letter.type = EventType::KEY_PRESS;
        letter.keyCode = 65;
        letter.timestamp = 1100;
        QCOMPARE(InputFilters::stripTrailingHotkeySequence(
                     {makeMouseMove(900), letter}).size(),
                 2);

        EventData oldF9;
        oldF9.type = EventType::KEY_PRESS;
        oldF9.keyCode = VK_F9;
        oldF9.timestamp = 1000;
        QCOMPARE(InputFilters::stripTrailingHotkeySequence(
                     {oldF9, makeMouseMove(5000)}).size(),
                 2);
    }

    void leadingModifierReleasesAreStripped()
    {
        EventData control;
        control.type = EventType::KEY_RELEASE;
        control.keyCode = VK_LCONTROL;
        control.timestamp = 1030;
        EventData menu;
        menu.type = EventType::KEY_RELEASE;
        menu.keyCode = VK_LMENU;
        menu.timestamp = 1045;
        EventData letter;
        letter.type = EventType::KEY_PRESS;
        letter.keyCode = 72;
        letter.timestamp = 1200;

        const auto filtered = InputFilters::stripLeadingModifierReleases(
            {makeMouseMove(1000), control, menu, letter}, 1000);
        QCOMPARE(filtered.size(), 2);
        QCOMPARE(filtered.at(0).type, EventType::MOUSE_MOVE);
        QCOMPARE(filtered.at(1).type, EventType::KEY_PRESS);

        EventData lateRelease;
        lateRelease.type = EventType::KEY_RELEASE;
        lateRelease.keyCode = VK_LCONTROL;
        lateRelease.timestamp = 2000;
        QCOMPARE(InputFilters::stripLeadingModifierReleases(
                     {control, lateRelease}, 1000).size(),
                 1);
        QCOMPARE(InputFilters::stripLeadingModifierReleases(
                     {control}, 0).size(),
                 1);
    }

    void moveLoggingIsThrottled()
    {
        QVERIFY(!InputFilters::shouldLogCapturedEvent(
            EventType::MOUSE_MOVE, 1));
        QVERIFY(InputFilters::shouldLogCapturedEvent(
            EventType::MOUSE_MOVE, 25));
        QVERIFY(InputFilters::shouldLogCapturedEvent(
            EventType::KEY_PRESS, 1));
    }

    void startPlaybackCompletesThroughWorkerThread()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("worker-e2e"), {makeMouseMove(1000)}));
        const int id = manager->getAllScripts().first().first;

        bool completed = false;
        QObject::connect(&service, &CoreService::logMessage,
                         [&completed](const QString &message) {
                             if (message.contains(QStringLiteral("回放完成"))) {
                                 completed = true;
                             }
                         });
        service.startPlayback(id);
        QTRY_VERIFY_WITH_TIMEOUT(completed, 2000);
        QCOMPARE(service.getPlaybackState(), PlaybackState::Stopped);

        QVERIFY(!service.lastRunReportPath().isEmpty());
        QFile reportFile(service.lastRunReportPath());
        QVERIFY(reportFile.open(QIODevice::ReadOnly));
        const QJsonDocument report =
            QJsonDocument::fromJson(reportFile.readAll());
        QVERIFY(report.isObject());
        QCOMPARE(report.object().value(QStringLiteral("result")).toString(),
                 QStringLiteral("ok"));
        QCOMPARE(report.object().value(QStringLiteral("scriptId")).toInt(),
                 id);
        QCOMPARE(report.object().value(QStringLiteral("steps"))
                     .toArray().size(), 1);
        QCOMPARE(report.object().value(QStringLiteral("steps"))
                     .toArray().first().toObject()
                     .value(QStringLiteral("type")).toString(),
                 QStringLiteral("MOUSE_MOVE"));
    }

    void stopThenRestartIgnoresStaleFinish()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("restart"),
            {makeMouseMove(1000), makeMouseMove(5000)}));
        const int id = manager->getAllScripts().first().first;

        QSignalSpy logSpy(&service, &CoreService::logMessage);
        service.startPlayback(id);
        QTRY_COMPARE(service.getPlaybackState(), PlaybackState::Playing);
        QTest::qWait(80);
        service.stopPlayback();
        QTRY_COMPARE(service.getPlaybackState(), PlaybackState::Stopped);

        logSpy.clear();
        service.startPlayback(id);
        QTRY_COMPARE(service.getPlaybackState(), PlaybackState::Playing);
        QTest::qWait(400);
        QCOMPARE(service.getPlaybackState(), PlaybackState::Playing);
        for (const QList<QVariant> &entry : logSpy) {
            QVERIFY(!entry.at(0).toString().contains(
                QStringLiteral("回放完成")));
        }
        service.stopPlayback();
        QTRY_COMPARE(service.getPlaybackState(), PlaybackState::Stopped);
    }

    void hotkeyPlaybackWithoutSelectionNavigatesToScripts()
    {
        MainWindow window;
        window.show();
        auto *activityButton =
            window.findChild<QToolButton *>("activityPageButton");
        auto *stack = window.findChild<QStackedWidget *>("mainPageStack");
        auto *banner = window.findChild<QWidget *>("inlineMessageBanner");
        auto *bannerLabel =
            window.findChild<QLabel *>("messageBannerLabel");
        QVERIFY(activityButton);
        QVERIFY(stack);
        QVERIFY(banner);
        QVERIFY(bannerLabel);

        QTest::mouseClick(activityButton, Qt::LeftButton);
        QCOMPARE(stack->currentIndex(), 2);
        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackHotkey", Qt::DirectConnection));
        QCOMPARE(stack->currentIndex(), 1);
        QVERIFY(banner->isVisibleTo(&window));
        QVERIFY(bannerLabel->text().contains(QStringLiteral("选择")));
    }

    void hotkeyRecordAttemptsFromAnyPage()
    {
        MainWindow window;
        window.show();
        auto *activityButton =
            window.findChild<QToolButton *>("activityPageButton");
        auto *core = window.findChild<CoreService *>();
        QVERIFY(activityButton);
        QVERIFY(core);
        QTest::mouseClick(activityButton, Qt::LeftButton);

        QSignalSpy logSpy(core, &CoreService::logMessage);
        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordHotkey", Qt::DirectConnection));
        QTRY_VERIFY(!logSpy.isEmpty());
        QVERIFY(logSpy.first().at(0).toString().contains(
            QStringLiteral("录制")));
        if (core->isRecording()) {
            QVERIFY(QMetaObject::invokeMethod(
                &window, "onRecordHotkey", Qt::DirectConnection));
        }
        QVERIFY(!core->isRecording());
    }

    void scriptActionsAreDisabledWhileOperating()
    {
        MainWindow window;
        window.show();
        auto *core = window.findChild<CoreService *>();
        QVERIFY(core);
        auto *manager = core->findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("action-guard"), {makeMouseMove(100)}));
        QMetaObject::invokeMethod(
            &window, "onScriptListUpdated", Qt::DirectConnection);

        auto *rename = window.findChild<QPushButton *>("renameScriptButton");
        auto *deleteButton =
            window.findChild<QPushButton *>("deleteScriptButton");
        auto *edit = window.findChild<QPushButton *>("editScriptButton");
        auto *exportButton =
            window.findChild<QPushButton *>("exportScriptButton");
        auto *import = window.findChild<QPushButton *>("importScriptButton");
        auto *detailPlay =
            window.findChild<QPushButton *>("detailPlayButton");
        QVERIFY(rename);
        QVERIFY(deleteButton);
        QVERIFY(edit);
        QVERIFY(exportButton);
        QVERIFY(import);
        QVERIFY(detailPlay);
        QVERIFY(rename->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordingStarted", Qt::DirectConnection));
        QVERIFY(!rename->isEnabled());
        QVERIFY(!deleteButton->isEnabled());
        QVERIFY(!edit->isEnabled());
        QVERIFY(!exportButton->isEnabled());
        QVERIFY(!import->isEnabled());
        QVERIFY(!detailPlay->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onRecordingStopped", Qt::DirectConnection));
        QVERIFY(rename->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackStarted", Qt::DirectConnection));
        QVERIFY(!rename->isEnabled());
        QVERIFY(!deleteButton->isEnabled());
        QVERIFY(!detailPlay->isEnabled());

        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackStopped", Qt::DirectConnection));
        QVERIFY(rename->isEnabled());
        QVERIFY(detailPlay->isEnabled());
    }

    void compactNavigationKeepsAccessibleNames()
    {
        MainWindow window;
        window.resize(880, 600);
        window.show();
        QTRY_COMPARE(window.width(), 880);

        auto *home = window.findChild<QToolButton *>("homePageButton");
        auto *scripts = window.findChild<QToolButton *>("scriptsPageButton");
        auto *activity =
            window.findChild<QToolButton *>("activityPageButton");
        QVERIFY(home);
        QVERIFY(scripts);
        QVERIFY(activity);
        QCOMPARE(home->toolButtonStyle(), Qt::ToolButtonIconOnly);
        QCOMPARE(scripts->toolButtonStyle(), Qt::ToolButtonIconOnly);
        QCOMPARE(activity->toolButtonStyle(), Qt::ToolButtonIconOnly);
        QVERIFY(!home->toolTip().isEmpty());
        QVERIFY(!home->accessibleName().isEmpty());
        QVERIFY(!scripts->toolTip().isEmpty());
        QVERIFY(!scripts->accessibleName().isEmpty());
    }

    void shortcutHintNamesRealHotkeys()
    {
        MainWindow window;
        window.show();
        auto *hint = window.findChild<QLabel *>("shortcutHintLabel");
        QVERIFY(hint);
        QVERIFY(hint->text().contains(QStringLiteral("Ctrl+Alt+F9")));
        QVERIFY(hint->text().contains(QStringLiteral("Ctrl+Alt+F10")));
    }

    void statusTextIsVisibleOnActivityPage()
    {
        MainWindow window;
        window.show();
        auto *activityButton =
            window.findChild<QToolButton *>("activityPageButton");
        auto *status = window.findChild<QLabel *>("operatingStatusLabel");
        QVERIFY(activityButton);
        QVERIFY(status);
        QTest::mouseClick(activityButton, Qt::LeftButton);
        QVERIFY(QMetaObject::invokeMethod(
            &window, "onPlaybackPaused", Qt::DirectConnection));
        QCOMPARE(status->text(), QStringLiteral("回放已暂停"));
        QVERIFY(status->isVisibleTo(&window));
    }

    void onlyOneEventDriverCapturesAtATime()
    {
        EventDriver first;
        QVERIFY(first.startCapture());
        EventDriver second;
        QSignalSpy errorSpy(&second, &EventDriver::errorOccurred);
        QVERIFY(!second.startCapture());
        QVERIFY(!errorSpy.isEmpty());
        QVERIFY(first.isCapturing());
        first.stopCapture();
        QVERIFY(!first.isCapturing());
    }

    void recordingPipelineSavesCapturedEvents()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        auto *driver = service.findChild<EventDriver *>();
        QVERIFY(manager);
        QVERIFY(driver);
        service.startRecording();
        QVERIFY2(service.isRecording(),
                 "global input hooks could not be installed");

        driver->eventCaptured(makeMouseMove(1000));
        EventData letter;
        letter.type = EventType::KEY_PRESS;
        letter.keyCode = 65;
        letter.timestamp = 1100;
        driver->eventCaptured(letter);

        EventData control;
        control.type = EventType::KEY_PRESS;
        control.keyCode = VK_CONTROL;
        control.timestamp = 2000;
        driver->eventCaptured(control);
        EventData menu;
        menu.type = EventType::KEY_PRESS;
        menu.keyCode = VK_MENU;
        menu.timestamp = 2010;
        driver->eventCaptured(menu);

        service.stopRecording();
        QVERIFY(!service.isRecording());
        QCOMPARE(manager->getAllScripts().size(), 1);
        const auto events = manager->getScriptEvents(
            manager->getAllScripts().first().first);
        QCOMPARE(events.size(), 2);
        QCOMPARE(events.at(0).type, EventType::MOUSE_MOVE);
        QCOMPARE(events.at(1).type, EventType::KEY_PRESS);
        QCOMPARE(events.at(1).keyCode, 65);
        for (const EventData &event : events) {
            QVERIFY(event.keyCode != VK_CONTROL);
            QVERIFY(event.keyCode != VK_MENU);
        }
    }

    void metadataRoundTripsJsonAndDatabase()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("metadata"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());

        const ScriptMetadata metadata =
            makeMetadata(QStringLiteral("msedge"),
                         QStringLiteral("Chrome_WidgetWin_1"));
        EventData event = makeAnchoredKey(
            QStringLiteral("msedge"),
            QStringLiteral("Chrome_WidgetWin_1"), 12345);
        QVERIFY(manager.createScript(
            QStringLiteral("edge"), {event}, metadata));

        const int id = manager.getAllScripts().first().first;
        const ScriptMetadata restored = manager.getScriptMetadata(id);
        QCOMPARE(restored.targetProcess, QStringLiteral("msedge"));
        QCOMPARE(restored.targetClass,
                 QStringLiteral("Chrome_WidgetWin_1"));
        const auto events = manager.getScriptEvents(id);
        QCOMPARE(events.size(), 1);
        QCOMPARE(events.first().windowProcess, QStringLiteral("msedge"));
        QCOMPARE(events.first().windowHandle, quintptr(12345));

        ScriptDocument document;
        document.name = QStringLiteral("edge");
        document.events = events;
        document.metadata = restored;
        const QJsonObject json = scriptDocumentToJson(document);
        QVERIFY(json.contains("metadata"));
        ScriptDocument parsed;
        QString error;
        QVERIFY2(scriptDocumentFromJson(json, &parsed, &error),
                 qPrintable(error));
        QCOMPARE(parsed.metadata.targetProcess, QStringLiteral("msedge"));
        QCOMPARE(parsed.events.first().windowProcess,
                 QStringLiteral("msedge"));
    }

    void legacyDatabaseMigratesAndBacksUp()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("legacy-db"));
        QVERIFY(directory->isValid());
        const QString path =
            directory->filePath(QStringLiteral("scripts.db"));
        const QString connection = QStringLiteral("legacy-migration");
        {
            QSqlDatabase database =
                QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                          connection);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(
                "CREATE TABLE scripts ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "name TEXT NOT NULL, "
                "events_json TEXT NOT NULL, "
                "created_time DATETIME DEFAULT CURRENT_TIMESTAMP, "
                "updated_time DATETIME DEFAULT CURRENT_TIMESTAMP)"));
            QVERIFY(query.exec(
                "INSERT INTO scripts(name, events_json) VALUES("
                "'legacy', '[{\"type\":8,\"x\":1,\"y\":2,\"keyCode\":65,"
                "\"wheelDelta\":0,\"timestamp\":\"1000\","
                "\"description\":\"legacy\"}]')"));
            database.close();
        }
        QSqlDatabase::removeDatabase(connection);

        ScriptManager manager(path);
        QVERIFY2(manager.isDatabaseReady(),
                 qPrintable(manager.lastError()));
        QCOMPARE(manager.migrationState(),
                 ScriptManager::MigrationState::Ok);
        QVERIFY(manager.hasMetadataColumn());
        QVERIFY(manager.hasTagsColumn());
        QVERIFY(manager.hasHotkeyColumn());
        QVERIFY(manager.hasScheduleColumns());
        QVERIFY(!manager.backupPath().isEmpty());
        QVERIFY(QFileInfo::exists(manager.backupPath()));
        QCOMPARE(manager.getAllScripts().size(), 1);
        const auto events =
            manager.getScriptEvents(manager.getAllScripts().first().first);
        QCOMPARE(events.size(), 1);
        QCOMPARE(events.first().keyCode, 65);
        QVERIFY(manager.getScriptMetadata(
            manager.getAllScripts().first().first).targetProcess.isEmpty());
    }

    void v2DatabaseAddsTagsWithoutLosingMetadata()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("v2-db"));
        QVERIFY(directory->isValid());
        const QString path =
            directory->filePath(QStringLiteral("scripts.db"));
        const QString connection = QStringLiteral("v2-migration");
        {
            QSqlDatabase database =
                QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                          connection);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(
                "CREATE TABLE scripts ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "name TEXT NOT NULL, "
                "events_json TEXT NOT NULL, "
                "metadata_json TEXT, "
                "created_time DATETIME DEFAULT CURRENT_TIMESTAMP, "
                "updated_time DATETIME DEFAULT CURRENT_TIMESTAMP)"));
            QVERIFY(query.exec(
                "INSERT INTO scripts(name, events_json, metadata_json) "
                "VALUES('v2', '[{\"type\":\"KEY_PRESS\",\"keyCode\":65,"
                "\"wheelDelta\":0,\"timestamp\":\"1000\","
                "\"description\":\"v2\"}]', "
                "'{\"targetProcess\":\"msedge\",\"windowScoped\":true}')"));
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version=2")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connection);

        ScriptManager manager(path);
        QVERIFY2(manager.isDatabaseReady(),
                 qPrintable(manager.lastError()));
        QVERIFY(manager.hasMetadataColumn());
        QVERIFY(manager.hasTagsColumn());
        QVERIFY(manager.hasHotkeyColumn());
        QVERIFY(manager.hasScheduleColumns());
        QVERIFY(!manager.backupPath().isEmpty());
        const int id = manager.getAllScripts().first().first;
        QCOMPARE(manager.getScriptMetadata(id).targetProcess,
                 QStringLiteral("msedge"));
        QVERIFY(manager.getScriptRecord(id).tags.isEmpty());
    }

    void v3DatabaseAddsScheduleWithoutLosingScripts()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("v3-db"));
        QVERIFY(directory->isValid());
        const QString path =
            directory->filePath(QStringLiteral("scripts.db"));
        const QString connection = QStringLiteral("v3-migration");
        {
            QSqlDatabase database =
                QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                          connection);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(
                "CREATE TABLE scripts ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "name TEXT NOT NULL, "
                "events_json TEXT NOT NULL, "
                "metadata_json TEXT, "
                "tags TEXT NOT NULL DEFAULT '', "
                "hotkey TEXT NOT NULL DEFAULT '', "
                "created_time DATETIME DEFAULT CURRENT_TIMESTAMP, "
                "updated_time DATETIME DEFAULT CURRENT_TIMESTAMP)"));
            QVERIFY(query.exec(
                "INSERT INTO scripts(name, events_json, metadata_json, tags) "
                "VALUES('v3', '[{\"type\":\"KEY_PRESS\",\"keyCode\":65,"
                "\"wheelDelta\":0,\"timestamp\":\"1000\","
                "\"description\":\"v3\"}]', "
                "'{\"targetProcess\":\"msedge\",\"windowScoped\":true}', "
                "'[\"work\"]')"));
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version=3")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connection);

        ScriptManager manager(path);
        QVERIFY2(manager.isDatabaseReady(),
                 qPrintable(manager.lastError()));
        QVERIFY(manager.hasScheduleColumns());
        QVERIFY(!manager.backupPath().isEmpty());
        const int id = manager.getAllScripts().first().first;
        QCOMPARE(manager.getScriptRecord(id).name, QStringLiteral("v3"));
        QCOMPARE(manager.getScriptRecord(id).tags,
                 QStringList({QStringLiteral("work")}));
        QVERIFY(!manager.getScriptRecord(id).scheduled);
        QCOMPARE(manager.getScriptMetadata(id).targetProcess,
                 QStringLiteral("msedge"));
    }

    void secureDeleteIsEnabled()
    {
        auto directory = TestPaths::makeTempDir(QStringLiteral("secure"));
        QVERIFY(directory->isValid());
        ScriptManager manager(
            directory->filePath(QStringLiteral("scripts.db")));
        QVERIFY(manager.isDatabaseReady());
        QVERIFY(manager.isSecureDeleteEnabled());
    }

    void evaluateBlocksMissingTargetAndShellClicks()
    {
        ScriptDocument document;
        document.name = QStringLiteral("edge");
        document.metadata = makeMetadata(QStringLiteral("msedge"));
        document.events = {makeAnchoredKey(QStringLiteral("msedge"))};

        PlaybackEnvironment missing;
        missing.foregroundProcess = QStringLiteral("explorer");
        missing.screenSignature = QStringLiteral("screen-a");
        PlaybackAssessment assessment =
            PlaybackSafety::evaluate(document, missing);
        QVERIFY(assessment.hasBlocking());
        QVERIFY(assessment.hasNonOverridableBlock());

        EventData shell = makeAnchoredKey(QStringLiteral("explorer"),
                                         QStringLiteral("Progman"));
        document.metadata = makeMetadata({}, {}, 0, false);
        document.events = {shell};
        PlaybackEnvironment shellEnvironment;
        shellEnvironment.foregroundProcess = QStringLiteral("explorer");
        assessment = PlaybackSafety::evaluate(document, shellEnvironment);
        QVERIFY(assessment.hasBlocking());
        QVERIFY(assessment.hasNonOverridableBlock());
    }

    void evaluateAllowsAnchoredDesktopScriptWithConfirmation()
    {
        ScriptDocument document;
        document.name = QStringLiteral("desktop");
        document.metadata = makeMetadata({}, {}, 0, false);
        document.events = {makeAnchoredKey(QStringLiteral("msedge"))};
        PlaybackEnvironment environment =
            makeEnvironment(QStringLiteral("explorer"));
        const PlaybackAssessment assessment =
            PlaybackSafety::evaluate(document, environment);
        QVERIFY(!assessment.hasBlocking());
        QVERIFY(!assessment.needsTypedOverride());
    }

    void legacyScriptNeedsTypedOverride()
    {
        ScriptDocument document;
        document.name = QStringLiteral("legacy");
        document.events = {makeMouseMove(1000)};
        PlaybackEnvironment environment =
            makeEnvironment(QStringLiteral("explorer"));
        const PlaybackAssessment assessment =
            PlaybackSafety::evaluate(document, environment);
        QVERIFY(assessment.hasBlocking());
        QVERIFY(assessment.needsTypedOverride());
        QVERIFY(!assessment.hasNonOverridableBlock());
    }

    void targetMismatchFailsInjectionStart()
    {
        const ScriptMetadata metadata =
            makeMetadata(QStringLiteral("msedge"));
        PlaybackEnvironment environment =
            makeEnvironment(QStringLiteral("msedge"));
        QString error;
        QVERIFY2(PlaybackSafety::verifyInjectionStart(
                     metadata, environment, &error),
                 qPrintable(error));
        environment.foregroundProcess = QStringLiteral("explorer");
        QVERIFY(!PlaybackSafety::verifyInjectionStart(
            metadata, environment, &error));
        QVERIFY(!error.isEmpty());
    }

    void ambiguousTargetBlocks()
    {
        ScriptDocument document;
        document.name = QStringLiteral("edge");
        document.metadata = makeMetadata(QStringLiteral("msedge"));
        document.events = {makeAnchoredKey(QStringLiteral("msedge"))};
        PlaybackEnvironment environment =
            makeEnvironment(QStringLiteral("msedge"));
        WindowInfo second = environment.windows.first();
        second.handle += 1;
        environment.windows.append(second);
        const PlaybackAssessment assessment =
            PlaybackSafety::evaluate(document, environment);
        QVERIFY(assessment.hasBlocking());
        QVERIFY(assessment.hasNonOverridableBlock());
    }

    void eventAnchorVerificationRejectsWrongWindow()
    {
        EventData event = makeAnchoredKey(
            QStringLiteral("msedge"),
            QStringLiteral("Chrome_WidgetWin_1"), 100);
        EventAnchor::CurrentWindow current;
        current.process = QStringLiteral("msedge");
        current.windowClass = QStringLiteral("Chrome_WidgetWin_1");
        current.handle = 100;
        QVERIFY(EventAnchor::verify(event, current, true));
        current.handle = 200;
        QVERIFY(!EventAnchor::verify(event, current, true));
        QVERIFY(EventAnchor::verify(event, current, false));
        current.process = QStringLiteral("explorer");
        QVERIFY(!EventAnchor::verify(event, current, false));

        EventData legacy;
        legacy.type = EventType::KEY_PRESS;
        QVERIFY(EventAnchor::verify(legacy, current, false));
    }

    void guardDialogPassConfirmBlockAndLegacyOverride()
    {
        ScriptDocument document;
        document.name = QStringLiteral("guard-test");
        document.events = {makeMouseMove(1000)};
        document.metadata = makeMetadata(QStringLiteral("msedge"));

        {
            PlaybackAssessment assessment;
            assessment.checks.append(PlaybackCheck{
                QStringLiteral("pass"), PlaybackCheckLevel::Pass,
                QStringLiteral("ok"), {}, false});
            PlaybackGuardDialog dialog(document, assessment);
            dialog.setCountdownSeconds(0);
            QVERIFY(dialog.startButton()->isEnabled());
            dialog.startButton()->click();
            QCOMPARE(dialog.result(), int(QDialog::Accepted));
        }

        {
            PlaybackAssessment assessment;
            assessment.checks.append(PlaybackCheck{
                QStringLiteral("confirm"), PlaybackCheckLevel::Confirm,
                QStringLiteral("confirm"), {}, false});
            PlaybackGuardDialog dialog(document, assessment);
            auto *check = dialog.findChild<QCheckBox *>(
                QStringLiteral("guardConfirmCheckBox"));
            QVERIFY(check);
            QVERIFY(!dialog.startButton()->isEnabled());
            check->setChecked(true);
            QVERIFY(dialog.startButton()->isEnabled());
        }

        {
            PlaybackAssessment assessment;
            assessment.checks.append(PlaybackCheck{
                QStringLiteral("block"), PlaybackCheckLevel::Block,
                QStringLiteral("blocked"), {}, false});
            PlaybackGuardDialog dialog(document, assessment);
            QVERIFY(!dialog.startButton()->isEnabled());
            QVERIFY(!dialog.findChild<QLineEdit *>(
                QStringLiteral("guardScriptNameEdit")));
        }

        {
            PlaybackAssessment assessment;
            assessment.checks.append(PlaybackCheck{
                QStringLiteral("legacy"), PlaybackCheckLevel::Block,
                QStringLiteral("legacy"), {}, true});
            PlaybackGuardDialog dialog(document, assessment);
            auto *nameEdit = dialog.findChild<QLineEdit *>(
                QStringLiteral("guardScriptNameEdit"));
            QVERIFY(nameEdit);
            QVERIFY(!dialog.startButton()->isEnabled());
            nameEdit->setText(document.name);
            QVERIFY(dialog.startButton()->isEnabled());
            dialog.setBlockedCountdownSeconds(0);
            dialog.startButton()->click();
            QCOMPARE(dialog.result(), int(QDialog::Accepted));
        }
    }

    void auditLogSanitizesControlCharacters()
    {
        const QByteArray previous = qgetenv("ATSRP_DATA_DIR");
        auto directory = TestPaths::makeTempDir(QStringLiteral("audit"));
        QVERIFY(directory->isValid());
        qputenv("ATSRP_DATA_DIR", directory->path().toLocal8Bit());
        QVERIFY(AuditLog::append(
            QStringLiteral("test.action"),
            QStringLiteral("line1\nline2\rline3")));
        QFile auditFile(AuditLog::filePath());
        QVERIFY(auditFile.open(QIODevice::ReadOnly));
        const QByteArray content = auditFile.readAll();
        QVERIFY(!content.isEmpty());
        QVERIFY(!content.contains("\nline2"));
        QVERIFY(content.contains("line2 line3"));
        qputenv("ATSRP_DATA_DIR", previous);
    }

    void diagnosticsRedactsHomePath()
    {
        DiagnosticsInput input;
        input.appVersion = QStringLiteral("1.5.0");
        input.dataDirectory =
            QDir::homePath() + QStringLiteral("/AppData/Roaming/ATSRP");
        input.databasePath = input.dataDirectory
            + QStringLiteral("/scripts.db");
        input.databaseReady = true;
        input.scriptCount = 3;
        const QString report = Diagnostics::buildReport(input);
        QVERIFY(report.contains(QStringLiteral("%USERPROFILE%")));
        QVERIFY(!report.contains(QDir::homePath()));
        QVERIFY(report.contains(QStringLiteral("version=1.5.0")));
    }

    void scriptDetailShowsRecordedTarget()
    {
        MainWindow window;
        window.show();
        auto *core = window.findChild<CoreService *>();
        QVERIFY(core);
        auto *manager = core->findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("edge-detail"), {makeMouseMove(100)},
            makeMetadata(QStringLiteral("msedge"))));
        QMetaObject::invokeMethod(
            &window, "onScriptListUpdated", Qt::DirectConnection);
        auto *meta =
            window.findChild<QLabel *>("scriptDetailMetaLabel");
        QVERIFY(meta);
        QVERIFY(meta->text().contains(QStringLiteral("msedge")));
    }

    void guardedPlaybackRejectsWrongForeground()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        const ScriptMetadata metadata =
            makeMetadata(QStringLiteral("definitely-not-atsrp"));
        QVERIFY(manager->createScript(
            QStringLiteral("guarded"),
            {makeAnchoredKey(QStringLiteral("definitely-not-atsrp"))},
            metadata));
        const ScriptDocument document = service.getScriptDocument(
            manager->getAllScripts().first().first);
        QSignalSpy stoppedSpy(
            &service, &CoreService::playbackStopped);
        service.startPlayback(document, true);
        QTRY_COMPARE(service.getPlaybackState(),
                     PlaybackState::Stopped);
        QTRY_VERIFY(!stoppedSpy.isEmpty());
    }

    void workerRejectsWrongEventAnchor()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        QVERIFY(manager->createScript(
            QStringLiteral("anchor"),
            {makeAnchoredKey(QStringLiteral("definitely-not-atsrp"))},
            makeMetadata({}, {}, 0, false)));
        const ScriptDocument document = service.getScriptDocument(
            manager->getAllScripts().first().first);
        QSignalSpy stoppedSpy(
            &service, &CoreService::playbackStopped);
        service.startPlayback(document, false);
        QTRY_COMPARE(service.getPlaybackState(),
                     PlaybackState::Stopped);
        QTRY_VERIFY(!stoppedSpy.isEmpty());
    }

    void matchingEventAnchorPlaysAndFinishes()
    {
        CoreService service;
        auto *manager = service.findChild<ScriptManager *>();
        QVERIFY(manager);
        EventData key;
        key.type = EventType::KEY_PRESS;
        key.keyCode = 0;
        key.timestamp = 1000;
        key.windowProcess = QFileInfo(
            QCoreApplication::applicationFilePath()).completeBaseName();
        key.windowClass =
            WindowHelpers::windowClassName(
                WindowHelpers::foregroundRootWindow());
        key.windowHandle = WindowHelpers::foregroundRootWindow();
        QVERIFY(manager->createScript(
            QStringLiteral("anchor-ok"), {key},
            makeMetadata({}, {}, 0, false)));
        const ScriptDocument document = service.getScriptDocument(
            manager->getAllScripts().first().first);
        QSignalSpy stoppedSpy(
            &service, &CoreService::playbackStopped);
        service.startPlayback(document, false);
        QTRY_COMPARE(service.getPlaybackState(),
                     PlaybackState::Stopped);
        QTRY_VERIFY(!stoppedSpy.isEmpty());
    }

    void shutdownWhilePausedDoesNotHang()
    {
        QProcess process;
        process.start(QCoreApplication::applicationFilePath(),
                      {QStringLiteral("--paused-shutdown")});
        QVERIFY(process.waitForStarted(1000));
        if (!process.waitForFinished(3000)) {
            process.kill();
            process.waitForFinished(1000);
            QFAIL("Process did not exit after destroying a paused service");
        }
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 0);
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    TestPaths::prepareEnvironment();
    if (app.arguments().contains(QStringLiteral("--light"))) {
        AppTheme::apply(app, false);
    } else {
        AppTheme::apply(app);
    }

    if (app.arguments().contains(QStringLiteral("--paused-shutdown"))) {
        CoreService service;
        auto *scriptManager = service.findChild<ScriptManager *>();
        if (!scriptManager) {
            return 2;
        }

        QList<EventData> events{
            makeMouseMove(1000),
            makeMouseMove(6000)};
        if (!scriptManager->createScript(QStringLiteral("pause-shutdown"),
                                         events)) {
            return 3;
        }

        int scriptId = -1;
        for (const auto &script : scriptManager->getAllScripts()) {
            if (script.second == QStringLiteral("pause-shutdown")) {
                scriptId = script.first;
                break;
            }
        }
        if (scriptId < 0) {
            return 4;
        }

        service.startPlayback(scriptId);
        QTest::qWait(100);
        service.pausePlayback();
        QTest::qWait(50);
        return 0;
    }

    if (app.arguments().contains(QStringLiteral("--guard-screenshot"))) {
        const int index = app.arguments().indexOf(
            QStringLiteral("--guard-screenshot"));
        if (index + 1 >= app.arguments().size()) return 5;
        ScriptDocument document;
        document.name = QStringLiteral("Edge 搜索演示");
        document.metadata = makeMetadata(QStringLiteral("msedge"));
        EventData key = makeAnchoredKey(QStringLiteral("msedge"));
        document.events = {key, makeMouseMove(1200)};
        PlaybackAssessment assessment;
        assessment.checks.append(PlaybackCheck{
            QStringLiteral("scope"), PlaybackCheckLevel::Warn,
            QStringLiteral("全部桌面录制，无法锁定单一窗口"),
            QStringLiteral("回放会逐事件检查录制时的窗口进程。"), false});
        assessment.checks.append(PlaybackCheck{
            QStringLiteral("anchors"), PlaybackCheckLevel::Pass,
            QStringLiteral("2 个按键/点击有窗口锚点"),
            QStringLiteral("每次按键或点击注入前都会校验窗口。"), false});
        if (app.arguments().contains(QStringLiteral("--guard-block"))) {
            assessment.checks.append(PlaybackCheck{
                QStringLiteral("target-missing"),
                PlaybackCheckLevel::Block,
                QStringLiteral("没有找到目标窗口"),
                QStringLiteral("请先启动 msedge，取消后重新点击回放。"),
                false});
        } else {
            assessment.checks.append(PlaybackCheck{
                QStringLiteral("confirm"), PlaybackCheckLevel::Confirm,
                QStringLiteral("目标窗口位置或大小已变化"),
                QStringLiteral("请确认当前窗口与录制时一致。"), false});
        }
        PlaybackGuardDialog dialog(document, assessment);
        dialog.show();
        QTest::qWait(150);
        return dialog.grab().save(app.arguments().at(index + 1)) ? 0 : 6;
    }

    if (app.arguments().contains(QStringLiteral("--editor-screenshot"))) {
        const int index = app.arguments().indexOf(
            QStringLiteral("--editor-screenshot"));
        if (index + 1 >= app.arguments().size()) return 5;
        ScriptDocument document;
        document.name = QStringLiteral("编辑示例");
        EventData move;
        move.type = EventType::MOUSE_MOVE;
        move.position = QPoint(100, 200);
        move.timestamp = 1000;
        move.description = QStringLiteral("移动到搜索框");
        EventData click;
        click.type = EventType::MOUSE_LEFT_PRESS;
        click.position = QPoint(100, 200);
        click.timestamp = 1300;
        click.description = QStringLiteral("点击");
        EventData key;
        key.type = EventType::KEY_PRESS;
        key.keyCode = 65;
        key.timestamp = 1800;
        key.description = QStringLiteral("输入 A");
        EventData text;
        text.type = EventType::TEXT;
        text.text = QStringLiteral("搜索关键词");
        text.timestamp = 2100;
        text.description = QStringLiteral("文本输入");
        EventData comment;
        comment.type = EventType::COMMENT;
        comment.text = QStringLiteral("这里是说明");
        comment.timestamp = 2400;
        comment.description = QStringLiteral("这里是说明");
        document.events = {move, click, key, text, comment};
        ScriptEditorDialog dialog(document);
        dialog.show();
        QTest::qWait(150);
        return dialog.grab().save(app.arguments().at(index + 1)) ? 0 : 6;
    }

    if (app.arguments().contains(QStringLiteral("--screenshot"))) {
        const int index = app.arguments().indexOf(QStringLiteral("--screenshot"));
        if (index + 1 >= app.arguments().size()) return 5;
        const auto valueAfter = [&app](const QString &name,
                                       const QString &fallback = {}) {
            const int optionIndex = app.arguments().indexOf(name);
            if (optionIndex >= 0 && optionIndex + 1 < app.arguments().size()) {
                return app.arguments().at(optionIndex + 1);
            }
            return fallback;
        };

        MainWindow window;
        const QString sizeText =
            valueAfter(QStringLiteral("--size"), QStringLiteral("1000x700"));
        const QStringList dimensions =
            sizeText.split(QLatin1Char('x'), Qt::SkipEmptyParts);
        if (dimensions.size() == 2) {
            window.resize(dimensions.at(0).toInt(), dimensions.at(1).toInt());
        }
        window.show();
        QTest::qWait(80);

        if (app.arguments().contains(QStringLiteral("--seed-scripts"))) {
            auto *scriptManager = window.findChild<ScriptManager *>();
            if (!scriptManager) return 7;

            EventData keyPress;
            keyPress.type = EventType::KEY_PRESS;
            keyPress.keyCode = 65;
            keyPress.timestamp = 100;
            keyPress.description = QStringLiteral("按键 A");

            EventData click;
            click.type = EventType::MOUSE_LEFT_PRESS;
            click.position = QPoint(420, 260);
            click.timestamp = 180;
            click.description = QStringLiteral("点击数据表格");

            const QStringList names{
                QStringLiteral("登录流程演示"),
                QStringLiteral("数据导出 - 2026-11-26 10-42-18"),
                QStringLiteral("超长名称的周期性报表自动化校验与归档流程")
            };
            for (const QString &name : names) {
                if (!scriptManager->scriptNameExists(name)) {
                    scriptManager->createScript(name, {keyPress, click});
                }
            }
            QMetaObject::invokeMethod(
                &window, "onScriptListUpdated", Qt::DirectConnection);
        }

        const QString page = valueAfter(QStringLiteral("--page"));
        if (page == QStringLiteral("scripts")) {
            if (auto *button =
                    window.findChild<QToolButton *>("scriptsPageButton")) {
                QTest::mouseClick(button, Qt::LeftButton);
            }
        } else if (page == QStringLiteral("activity")) {
            if (auto *button =
                    window.findChild<QToolButton *>("activityPageButton")) {
                QTest::mouseClick(button, Qt::LeftButton);
            }
        }

        const QString mode = valueAfter(QStringLiteral("--mode"));
        if (mode == QStringLiteral("playback")) {
            if (auto *button =
                    window.findChild<QToolButton *>("playbackModeButton")) {
                QTest::mouseClick(button, Qt::LeftButton);
            }
        }

        if (app.arguments().contains(QStringLiteral("--advanced"))) {
            if (auto *button =
                    window.findChild<QToolButton *>("advancedOptionsButton")) {
                QTest::mouseClick(button, Qt::LeftButton);
            }
        }

        const QString state = valueAfter(QStringLiteral("--state"));
        if (state == QStringLiteral("recording")) {
            QMetaObject::invokeMethod(
                &window, "onRecordingStarted", Qt::DirectConnection);
        } else if (state == QStringLiteral("paused")) {
            QMetaObject::invokeMethod(
                &window, "onPlaybackPaused", Qt::DirectConnection);
        }

        QTest::qWait(260);
        return window.grab().save(app.arguments().at(index + 1)) ? 0 : 6;
    }

    MainWindowTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_mainwindow.moc"
