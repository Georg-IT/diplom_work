#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include "mainwindow.h"
#include <Windows.h>
#include <iostream>
#include <memory>
#include <QtCore/QMetaType>

int main(int argc, char* argv[])
{
 qRegisterMetaType<std::shared_ptr<BathymetryGrid>>();
#ifdef _WIN32
    setlocale(LC_ALL, "Russian");
    system("chcp 65001 > nul");  
    setvbuf(stdout, nullptr, _IOFBF, 4096);
#endif
 qInstallMessageHandler([](QtMsgType type, const QMessageLogContext&, const QString& msg) {
    if (msg.contains("setGeometry") && msg.contains("QInputDialogClassWindow")) return;
        fprintf(stderr, "%s\n", qPrintable(msg));
       });
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    system("chcp 65001 > nul");
    QApplication app(argc, argv);
    MainWindow w;
    w.show();
    return app.exec();
}