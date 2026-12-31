#include "scripteditordialog.h"
#include "service/playbacktiming.h"

#include <QDialogButtonBox>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

QString displayEventType(EventType type)
{
    switch (type) {
    case EventType::MOUSE_MOVE: return QStringLiteral("鼠标移动");
    case EventType::MOUSE_LEFT_PRESS: return QStringLiteral("左键按下");
    case EventType::MOUSE_LEFT_RELEASE: return QStringLiteral("左键释放");
    case EventType::MOUSE_RIGHT_PRESS: return QStringLiteral("右键按下");
    case EventType::MOUSE_RIGHT_RELEASE: return QStringLiteral("右键释放");
    case EventType::MOUSE_MIDDLE_PRESS: return QStringLiteral("中键按下");
    case EventType::MOUSE_MIDDLE_RELEASE: return QStringLiteral("中键释放");
    case EventType::MOUSE_WHEEL: return QStringLiteral("滚轮");
    case EventType::KEY_PRESS: return QStringLiteral("按键按下");
    case EventType::KEY_RELEASE: return QStringLiteral("按键释放");
    case EventType::KEY_TAP: return QStringLiteral("按键");
    case EventType::TEXT: return QStringLiteral("文本");
    case EventType::COMMENT: return QStringLiteral("注释");
    case EventType::WAIT: return QStringLiteral("等待");
    }
    return QStringLiteral("未知");
}

QString eventDetails(const EventData &event)
{
    if (event.type == EventType::KEY_PRESS
        || event.type == EventType::KEY_RELEASE
        || event.type == EventType::KEY_TAP) {
        return QStringLiteral("VK %1").arg(event.keyCode);
    }
    if (event.type == EventType::TEXT) {
        QString text = event.text;
        text.replace(QLatin1Char('\n'), QStringLiteral("⏎"));
        text.replace(QLatin1Char('\r'), QString());
        return text;
    }
    if (event.type == EventType::COMMENT) {
        return QString();
    }
    if (event.type == EventType::WAIT) {
        return QStringLiteral("%1 ms").arg(event.durationMs);
    }
    if (event.type == EventType::MOUSE_WHEEL) {
        const QPoint point = event.relativeToWindow
            ? event.windowOffset
            : event.position;
        return QStringLiteral("%1(%2, %3), %4")
            .arg(event.relativeToWindow ? QStringLiteral("相对 ")
                                        : QString())
            .arg(point.x())
            .arg(point.y())
            .arg(event.wheelDelta);
    }
    const QPoint point = event.relativeToWindow
        ? event.windowOffset
        : event.position;
    return QStringLiteral("%1(%2, %3)")
        .arg(event.relativeToWindow ? QStringLiteral("相对 ")
                                    : QString())
        .arg(point.x())
        .arg(point.y());
}

QList<int> numbersIn(const QString &text)
{
    QList<int> values;
    QRegularExpression expression(QStringLiteral("-?\\d+"));
    auto iterator = expression.globalMatch(text);
    while (iterator.hasNext()) {
        values.append(iterator.next().captured(0).toInt());
    }
    return values;
}

int parseVirtualKey(QString text, bool *ok)
{
    text = text.trimmed();
    if (text.startsWith(QStringLiteral("VK "), Qt::CaseInsensitive)) {
        text = text.mid(3).trimmed();
    }
    QHash<QString, int> named{
        {QStringLiteral("enter"), VK_RETURN},
        {QStringLiteral("tab"), VK_TAB},
        {QStringLiteral("esc"), VK_ESCAPE},
        {QStringLiteral("escape"), VK_ESCAPE},
        {QStringLiteral("space"), VK_SPACE},
        {QStringLiteral("backspace"), VK_BACK},
        {QStringLiteral("delete"), VK_DELETE},
        {QStringLiteral("home"), VK_HOME},
        {QStringLiteral("end"), VK_END},
        {QStringLiteral("pageup"), VK_PRIOR},
        {QStringLiteral("pagedown"), VK_NEXT},
        {QStringLiteral("left"), VK_LEFT},
        {QStringLiteral("right"), VK_RIGHT},
        {QStringLiteral("up"), VK_UP},
        {QStringLiteral("down"), VK_DOWN}};
    for (int index = 1; index <= 12; ++index) {
        named.insert(QStringLiteral("f%1").arg(index),
                     VK_F1 + index - 1);
    }
    if (named.contains(text.toLower())) {
        if (ok) *ok = true;
        return named.value(text.toLower());
    }
    if (text.size() == 1 && !text.at(0).isDigit()) {
        const ushort code = text.at(0).toUpper().unicode();
        if (ok) *ok = code > 0 && code <= 255;
        return code;
    }
    bool numberOk = false;
    const int value = text.toInt(&numberOk);
    if (ok) *ok = numberOk && value > 0 && value <= 255;
    return value;
}

}

ScriptEditorDialog::ScriptEditorDialog(const ScriptDocument &document,
                                       QWidget *parent)
    : QDialog(parent), m_document(document), m_table(new QTableWidget(this))
{
    setWindowTitle(QStringLiteral("编辑脚本: %1").arg(document.name));
    resize(760, 480);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(
        QStringLiteral(
            "双击“间隔 / 参数 / 说明”可编辑；Ctrl+Z 撤销，Ctrl+Shift+Z 重做。"
            "保存后将覆盖原脚本。"), this));

    m_table->setObjectName(QStringLiteral("eventTable"));
    m_table->verticalHeader()->setVisible(false);
    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("#"), QStringLiteral("事件"),
         QStringLiteral("间隔"), QStringLiteral("参数"),
         QStringLiteral("说明")});
    m_table->horizontalHeader()->setDefaultAlignment(
        Qt::AlignLeft | Qt::AlignVCenter);
    m_table->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 40);
    m_table->horizontalHeader()->setSectionResizeMode(
        1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::Fixed);
    m_table->setColumnWidth(2, 90);
    m_table->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::Fixed);
    m_table->setColumnWidth(3, 170);
    m_table->horizontalHeader()->setSectionResizeMode(
        4, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(
        QAbstractItemView::DoubleClicked
        | QAbstractItemView::EditKeyPressed
        | QAbstractItemView::SelectedClicked);
    layout->addWidget(m_table, 1);

    auto *actions = new QHBoxLayout();
    auto *moveUp = new QPushButton(QStringLiteral("上移"), this);
    auto *moveDown = new QPushButton(QStringLiteral("下移"), this);
    auto *deleteButton = new QPushButton(QStringLiteral("删除事件"), this);
    auto *waitButton = new QPushButton(QStringLiteral("等待 +1s"), this);
    auto *waitStepButton = new QPushButton(QStringLiteral("等待步骤"), this);
    m_undoButton = new QPushButton(QStringLiteral("撤销"), this);
    m_redoButton = new QPushButton(QStringLiteral("重做"), this);
    moveUp->setObjectName(QStringLiteral("moveEventUpButton"));
    moveDown->setObjectName(QStringLiteral("moveEventDownButton"));
    deleteButton->setObjectName(QStringLiteral("deleteEventButton"));
    waitButton->setObjectName(QStringLiteral("insertWaitButton"));
    waitStepButton->setObjectName(QStringLiteral("insertWaitStepButton"));
    m_undoButton->setObjectName(QStringLiteral("undoEventEditButton"));
    m_redoButton->setObjectName(QStringLiteral("redoEventEditButton"));
    actions->addWidget(moveUp);
    actions->addWidget(moveDown);
    actions->addWidget(deleteButton);
    actions->addWidget(waitButton);
    actions->addWidget(waitStepButton);
    actions->addStretch();
    layout->addLayout(actions);

    auto *insertActions = new QHBoxLayout();
    auto *textButton = new QPushButton(QStringLiteral("插入文本"), this);
    auto *keyButton = new QPushButton(QStringLiteral("插入按键"), this);
    auto *commentButton = new QPushButton(QStringLiteral("插入注释"), this);
    textButton->setObjectName(QStringLiteral("insertTextButton"));
    keyButton->setObjectName(QStringLiteral("insertKeyButton"));
    commentButton->setObjectName(QStringLiteral("insertCommentButton"));
    insertActions->addWidget(textButton);
    insertActions->addWidget(keyButton);
    insertActions->addWidget(commentButton);
    insertActions->addStretch();
    insertActions->addWidget(m_undoButton);
    insertActions->addWidget(m_redoButton);
    layout->addLayout(insertActions);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Save)->setText(
        QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(
        QStringLiteral("取消"));
    layout->addWidget(buttons);

    connect(moveUp, &QPushButton::clicked,
            this, &ScriptEditorDialog::moveSelectedEventUp);
    connect(moveDown, &QPushButton::clicked,
            this, &ScriptEditorDialog::moveSelectedEventDown);
    connect(deleteButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::deleteSelectedEvent);
    connect(waitButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::insertWait);
    connect(waitStepButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::insertWaitStep);
    connect(textButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::insertTextStep);
    connect(keyButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::insertKeyStep);
    connect(commentButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::insertCommentStep);
    connect(m_undoButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::undo);
    connect(m_redoButton, &QPushButton::clicked,
            this, &ScriptEditorDialog::redo);
    connect(m_table, &QTableWidget::itemChanged,
            this, &ScriptEditorDialog::onItemChanged);
    auto *undoShortcut = new QShortcut(
        QKeySequence::Undo, this);
    auto *redoShortcut = new QShortcut(
        QKeySequence(QStringLiteral("Ctrl+Shift+Z")), this);
    auto *redoShortcut2 = new QShortcut(
        QKeySequence::Redo, this);
    connect(undoShortcut, &QShortcut::activated,
            this, &ScriptEditorDialog::undo);
    connect(redoShortcut, &QShortcut::activated,
            this, &ScriptEditorDialog::redo);
    connect(redoShortcut2, &QShortcut::activated,
            this, &ScriptEditorDialog::redo);
    connect(buttons, &QDialogButtonBox::accepted,
            this, &ScriptEditorDialog::validateAndAccept);
    connect(buttons, &QDialogButtonBox::rejected,
            this, &QDialog::reject);

    refreshTable();
    updateUndoButtons();
}

QList<EventData> ScriptEditorDialog::events() const
{
    return m_document.events;
}

void ScriptEditorDialog::deleteSelectedEvent()
{
    const int row = selectedRow();
    if (row < 0) return;
    pushUndo();
    m_document.events.removeAt(row);
    refreshTable();
    if (!m_document.events.isEmpty()) {
        m_table->selectRow(qMin(row, m_document.events.size() - 1));
    }
}

void ScriptEditorDialog::moveSelectedEventUp()
{
    const int row = selectedRow();
    if (row <= 0) return;
    pushUndo();
    m_document.events.swapItemsAt(row, row - 1);
    refreshTable();
    m_table->selectRow(row - 1);
}

void ScriptEditorDialog::moveSelectedEventDown()
{
    const int row = selectedRow();
    if (row < 0 || row >= m_document.events.size() - 1) return;
    pushUndo();
    m_document.events.swapItemsAt(row, row + 1);
    refreshTable();
    m_table->selectRow(row + 1);
}

void ScriptEditorDialog::validateAndAccept()
{
    QString error;
    if (!m_document.isValid(&error)) {
        QMessageBox::warning(this, QStringLiteral("无法保存"), error);
        return;
    }
    accept();
}

void ScriptEditorDialog::insertStep(const EventData &event, int row)
{
    int target = row;
    if (target < 0 || target > m_document.events.size()) {
        target = insertionRow();
    }
    target = qBound(0, target, m_document.events.size());
    EventData step = event;
    if (step.timestamp == 0) {
        if (target > 0) {
            const quint64 previous =
                m_document.events.at(target - 1).timestamp;
            quint64 delta = 500;
            if (target < m_document.events.size()) {
                const quint64 next =
                    m_document.events.at(target).timestamp;
                if (next > previous) {
                    delta = qMin<quint64>(500, (next - previous) / 2);
                }
            }
            step.timestamp = previous + qMax<quint64>(1, delta);
        } else if (!m_document.events.isEmpty()) {
            step.timestamp = m_document.events.first().timestamp;
        }
    }

    if (step.type == EventType::TEXT || step.type == EventType::KEY_TAP) {
        const EventData *source = nullptr;
        if (target > 0) {
            source = &m_document.events.at(target - 1);
        } else if (target < m_document.events.size()) {
            source = &m_document.events.at(target);
        }
        if (source) {
            step.windowProcess = source->windowProcess;
            step.windowClass = source->windowClass;
            step.windowHandle = source->windowHandle;
        }
    }

    pushUndo();
    m_document.events.insert(target, step);
    refreshTable();
    m_table->selectRow(target);
}

void ScriptEditorDialog::insertWaitStep()
{
    bool ok = false;
    const int duration = QInputDialog::getInt(
        this, QStringLiteral("插入等待"),
        QStringLiteral("等待时长（毫秒）："),
        1000, 1, 3600000, 100, &ok);
    if (!ok) return;
    EventData event;
    event.type = EventType::WAIT;
    event.durationMs = duration;
    event.description = QStringLiteral("等待 %1 ms").arg(duration);
    insertStep(event);
}

void ScriptEditorDialog::insertTextStep()
{
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(
        this, QStringLiteral("插入文本"),
        QStringLiteral("回放时按原样输入以下文本："),
        QString(), &ok);
    if (!ok || text.trimmed().isEmpty()) return;
    EventData event;
    event.type = EventType::TEXT;
    event.text = text;
    event.description = QStringLiteral("文本输入");
    insertStep(event);
}

void ScriptEditorDialog::insertKeyStep()
{
    bool ok = false;
    const QString text = QInputDialog::getText(
        this, QStringLiteral("插入按键"),
        QStringLiteral("VK 码、单个字符或名称（Enter/Tab/Esc/Space）："),
        QLineEdit::Normal, QStringLiteral("Enter"), &ok);
    if (!ok) return;
    bool keyOk = false;
    const int keyCode = parseVirtualKey(text, &keyOk);
    if (!keyOk) {
        QMessageBox::warning(this, QStringLiteral("按键无效"),
                             QStringLiteral("请输入 1-255 的 VK 码、单个字符或按键名称。"));
        return;
    }
    EventData event;
    event.type = EventType::KEY_TAP;
    event.keyCode = keyCode;
    event.description = QStringLiteral("按键 VK %1").arg(keyCode);
    insertStep(event);
}

void ScriptEditorDialog::insertCommentStep()
{
    bool ok = false;
    const QString text = QInputDialog::getText(
        this, QStringLiteral("插入注释"),
        QStringLiteral("注释不会执行，只用于说明："),
        QLineEdit::Normal, QString(), &ok);
    if (!ok || text.trimmed().isEmpty()) return;
    EventData event;
    event.type = EventType::COMMENT;
    event.text = text;
    event.description = text;
    insertStep(event);
}

void ScriptEditorDialog::insertWait()
{
    const int row = selectedRow();
    if (row < 0) return;
    pushUndo();
    for (int index = row; index < m_document.events.size(); ++index) {
        m_document.events[index].timestamp += 1000;
    }
    refreshTable();
    m_table->selectRow(row);
}

void ScriptEditorDialog::undo()
{
    if (m_undoStack.isEmpty()) return;
    m_redoStack.append(m_document.events);
    m_document.events = m_undoStack.takeLast();
    refreshTable();
}

void ScriptEditorDialog::redo()
{
    if (m_redoStack.isEmpty()) return;
    m_undoStack.append(m_document.events);
    m_document.events = m_redoStack.takeLast();
    refreshTable();
}

void ScriptEditorDialog::onItemChanged(QTableWidgetItem *item)
{
    if (m_updatingTable || !item) return;
    const int row = item->row();
    if (row < 0 || row >= m_document.events.size()) return;
    if (item->column() < 2) return;

    const EventData previous = m_document.events.at(row);
    EventData updated = previous;
    QString error;

    if (item->column() == 2) {
        QString text = item->text();
        text.remove(QStringLiteral("ms"), Qt::CaseInsensitive);
        bool ok = false;
        const int delay = text.trimmed().toInt(&ok);
        if (!ok || delay < 0 || delay > 3600000) {
            error = QStringLiteral("间隔必须是 0 到 3600000 之间的毫秒数");
        } else if (row > 0) {
            updated.timestamp = m_document.events.at(row - 1).timestamp
                + quint64(delay);
        }
    } else if (item->column() == 3) {
        if (updated.type == EventType::TEXT) {
            QString text = item->text();
            text.replace(QStringLiteral("⏎"), QStringLiteral("\n"));
            if (text.trimmed().isEmpty()) {
                error = QStringLiteral("文本步骤不能为空");
            } else if (text.size() > 10000) {
                error = QStringLiteral("单个文本步骤不能超过 10000 字符");
            } else {
                updated.text = text;
            }
        } else if (updated.type == EventType::WAIT) {
            QString text = item->text();
            text.remove(QStringLiteral("ms"), Qt::CaseInsensitive);
            bool ok = false;
            const int duration = text.trimmed().toInt(&ok);
            if (!ok || duration <= 0 || duration > 3600000) {
                error = QStringLiteral("等待必须是 1-3600000 毫秒");
            } else {
                updated.durationMs = duration;
            }
        } else if (updated.type == EventType::COMMENT) {
            // Comments have no parameters; edit the description column.
        } else {
            const QList<int> values = numbersIn(item->text());
            if (updated.type == EventType::KEY_PRESS
                || updated.type == EventType::KEY_RELEASE
                || updated.type == EventType::KEY_TAP) {
                if (values.isEmpty() || values.first() < 0
                    || values.first() > 255) {
                    error = QStringLiteral("按键参数应为 VK 0-255");
                } else {
                    updated.keyCode = values.first();
                }
            } else if (updated.type == EventType::MOUSE_WHEEL) {
                if (values.size() < 3) {
                    error = QStringLiteral("滚轮参数应为 x, y, 滚动量");
                } else {
                    const QPoint point(values.at(0), values.at(1));
                    if (updated.relativeToWindow) {
                        updated.windowOffset = point;
                    } else {
                        updated.position = point;
                    }
                    updated.wheelDelta = values.at(2);
                }
            } else {
                if (values.size() < 2) {
                    error = QStringLiteral("坐标参数应为 x, y");
                } else {
                    const QPoint point(values.at(0), values.at(1));
                    if (updated.relativeToWindow) {
                        updated.windowOffset = point;
                    } else {
                        updated.position = point;
                    }
                }
            }
        }
    } else {
        updated.description = item->text();
        if (updated.type == EventType::COMMENT) {
            if (item->text().trimmed().isEmpty()) {
                error = QStringLiteral("注释不能为空");
            } else {
                updated.text = item->text();
            }
        }
    }

    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("参数无效"), error);
        refreshTable();
        return;
    }

    pushUndo();
    m_document.events[row] = updated;
    refreshTable();
    m_table->selectRow(row);
}

void ScriptEditorDialog::refreshTable()
{
    const int currentRow = selectedRow();
    m_updatingTable = true;
    const QSignalBlocker blocker(m_table);
    m_table->setRowCount(m_document.events.size());
    for (int row = 0; row < m_document.events.size(); ++row) {
        const EventData &event = m_document.events.at(row);
        auto *indexItem = new QTableWidgetItem(QString::number(row + 1));
        auto *typeItem = new QTableWidgetItem(displayEventType(event.type));
        auto *delayItem = new QTableWidgetItem(
            QStringLiteral("%1 ms").arg(playbackDelayMs(
                m_document.events, row)));
        auto *parametersItem = new QTableWidgetItem(eventDetails(event));
        auto *descriptionItem = new QTableWidgetItem(event.description);
        indexItem->setFlags(
            indexItem->flags() & ~Qt::ItemIsEditable);
        typeItem->setFlags(typeItem->flags() & ~Qt::ItemIsEditable);
        m_table->setItem(row, 0, indexItem);
        m_table->setItem(row, 1, typeItem);
        m_table->setItem(row, 2, delayItem);
        m_table->setItem(row, 3, parametersItem);
        m_table->setItem(row, 4, descriptionItem);
    }
    m_updatingTable = false;
    if (currentRow >= 0 && currentRow < m_table->rowCount()) {
        m_table->selectRow(currentRow);
    }
    updateUndoButtons();
}

void ScriptEditorDialog::pushUndo()
{
    m_undoStack.append(m_document.events);
    m_redoStack.clear();
}

void ScriptEditorDialog::updateUndoButtons()
{
    if (m_undoButton) m_undoButton->setEnabled(!m_undoStack.isEmpty());
    if (m_redoButton) m_redoButton->setEnabled(!m_redoStack.isEmpty());
}

int ScriptEditorDialog::selectedRow() const
{
    return m_table->currentRow();
}

int ScriptEditorDialog::insertionRow() const
{
    const int row = selectedRow();
    return row >= 0 ? row : m_document.events.size();
}
