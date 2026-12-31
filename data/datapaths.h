#ifndef DATAPATHS_H
#define DATAPATHS_H

#include <QString>

namespace DataPaths {

QString dataDirectory();
QString databasePath();
QString auditLogPath();
QString diagnosticsPath();
QString reportsDirectory();

}

#endif // DATAPATHS_H
