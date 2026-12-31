#ifndef HOTKEYMANAGER_H
#define HOTKEYMANAGER_H

#include <QAbstractNativeEventFilter>
#include <QHash>
#include <QObject>
#include <QString>

class HotkeyManager : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT

public:
    explicit HotkeyManager(QObject *parent = nullptr);
    ~HotkeyManager() override;

    bool registerHotkeys();
    bool isRegistered() const;

    bool registerScriptHotkey(int scriptId, const QString &sequence,
                              QString *error = nullptr);
    void unregisterScriptHotkey(int scriptId);
    void clearScriptHotkeys();
    int registeredScriptHotkeyCount() const;

    void setHotkeysEnabled(bool enabled);
    bool hotkeysEnabled() const;

    static bool validateSequence(const QString &sequence,
                                 QString *error = nullptr);

    bool nativeEventFilter(const QByteArray &eventType,
                           void *message,
                           qintptr *result) override;

signals:
    void recordToggleRequested();
    void playbackToggleRequested();
    void scriptHotkeyRequested(int scriptId);
    void errorOccurred(const QString &message);

private:
    static bool parseSequence(const QString &sequence,
                              unsigned int *modifiers,
                              unsigned int *virtualKey,
                              QString *error);

    bool m_registered = false;
    bool m_enabled = true;
    int m_nextScriptHotkeyId = 0xA600;
    QHash<int, int> m_scriptHotkeyIds;
    QHash<int, int> m_hotkeyScriptIds;
};

#endif // HOTKEYMANAGER_H
