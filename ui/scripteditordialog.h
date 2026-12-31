#ifndef SCRIPTEDITORDIALOG_H
#define SCRIPTEDITORDIALOG_H

#include "data/scriptdocument.h"

#include <QDialog>

class QTableWidget;
class QTableWidgetItem;
class QPushButton;

class ScriptEditorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ScriptEditorDialog(const ScriptDocument &document,
                                QWidget *parent = nullptr);

    QList<EventData> events() const;
    void insertStep(const EventData &event, int row = -1);

private slots:
    void deleteSelectedEvent();
    void moveSelectedEventUp();
    void moveSelectedEventDown();
    void insertWait();
    void insertWaitStep();
    void insertTextStep();
    void insertKeyStep();
    void insertCommentStep();
    void undo();
    void redo();
    void onItemChanged(QTableWidgetItem *item);
    void validateAndAccept();

private:
    void refreshTable();
    void pushUndo();
    void updateUndoButtons();
    int selectedRow() const;
    int insertionRow() const;

    ScriptDocument m_document;
    QTableWidget *m_table;
    QPushButton *m_undoButton;
    QPushButton *m_redoButton;
    QList<QList<EventData>> m_undoStack;
    QList<QList<EventData>> m_redoStack;
    bool m_updatingTable = false;
};

#endif // SCRIPTEDITORDIALOG_H
