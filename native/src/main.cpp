#include "MainWindow.h"
#include <QApplication>
#include <QFont>
#include <QtGlobal>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("ARECSON DJ STUDIO");
    QApplication::setOrganizationName("ARECSON");
    QApplication::setApplicationVersion("0.1.0");

    QFont font("Noto Sans", 10);
    app.setFont(font);

    MainWindow window;
#if defined(Q_OS_ANDROID)
    // Use the full available display on phones and tablets.
    window.showMaximized();
#else
    window.show();
#endif
    return app.exec();
}
