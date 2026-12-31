#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <QString>

struct DiagnosticsInput
{
    QString appVersion;
    QString dataDirectory;
    QString databasePath;
    bool databaseReady = false;
    bool readOnly = false;
    bool metadataColumn = false;
    QString migrationState;
    QString backupPath;
    int scriptCount = 0;
    QString hotkeyStatus;
};

namespace Diagnostics {

QString buildReport(const DiagnosticsInput &input);

}

#endif // DIAGNOSTICS_H
