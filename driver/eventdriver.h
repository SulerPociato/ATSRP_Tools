#ifndef EVENTDRIVER_H
#define EVENTDRIVER_H

#include <QObject>
#include <QPoint>
#include <QKeySequence>
#include <QThread>
#include <QTimer>

// 包含Windows头文件
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// 事件类型枚举
enum class EventType {
    MOUSE_MOVE,
    MOUSE_LEFT_PRESS,
    MOUSE_LEFT_RELEASE,
    MOUSE_RIGHT_PRESS,
    MOUSE_RIGHT_RELEASE,
    MOUSE_MIDDLE_PRESS,
    MOUSE_MIDDLE_RELEASE,
    MOUSE_WHEEL,
    KEY_PRESS,
    KEY_RELEASE,
    KEY_TAP,
    TEXT,
    COMMENT,
    WAIT
};

// 事件数据结构
struct EventData {
    EventType type = EventType::MOUSE_MOVE;
    QPoint position;
    int keyCode = 0;
    int wheelDelta = 0;
    int durationMs = 0;
    quint64 timestamp = 0;
    QString description;
    QString text;
    // Window anchor captured when the event happened. Empty means a legacy
    // script; playback then relies on the script-level guard only.
    QString windowProcess;
    QString windowClass;
    quintptr windowHandle = 0;
    bool relativeToWindow = false;
    QPoint windowOffset;
};

class EventDriver : public QObject
{
    Q_OBJECT

public:
    explicit EventDriver(QObject *parent = nullptr);
    ~EventDriver();

    // 事件捕获控制
    bool startCapture();
    void stopCapture();
    bool isCapturing() const;
    void setTargetWindow(quintptr handle);

    // 事件回放控制
    bool playEvent(const EventData &event, QString *error = nullptr);
    bool playEventSequence(const QList<EventData> &events);

signals:
    void eventCaptured(const EventData &event);
    void captureStarted();
    void captureStopped();
    void playbackFinished();
    void errorOccurred(const QString &error);

private slots:
    void onCaptureTimer();

private:
    bool m_isCapturing;
    QTimer *m_captureTimer;
    QPoint m_lastMousePos;
    quintptr m_targetWindow;
    HHOOK m_mouseHook;  // 实例钩子句柄
    HHOOK m_keyboardHook;  // 实例钩子句柄
    
    // 静态成员变量声明
    static EventDriver* s_instance;
    static HHOOK s_mouseHook;
    static HHOOK s_keyboardHook;
    
    bool setupGlobalHook();
    void removeGlobalHook();
    bool shouldCapturePoint(const QPoint &position) const;
    static LRESULT CALLBACK mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK keyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam);
};

#endif // EVENTDRIVER_H
