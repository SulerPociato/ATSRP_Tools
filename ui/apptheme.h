#ifndef APPTHEME_H
#define APPTHEME_H

class QApplication;

namespace AppTheme {

void apply(QApplication &application);
void apply(QApplication &application, bool dark);

}

#endif // APPTHEME_H
