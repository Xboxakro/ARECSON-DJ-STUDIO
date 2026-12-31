#include "MainWindow.h"
#include <QApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("ARECSON DJ STUDIO PRO");
    QApplication::setOrganizationName("ARECSON");
    QApplication::setApplicationVersion("0.1.0");

    QFont font("Noto Sans", 10);
    app.setFont(font);

    MainWindow window;
    window.show();
    return app.exec();
}
