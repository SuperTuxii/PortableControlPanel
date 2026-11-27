#include <QGuiApplication>
#include <QQmlApplicationEngine>
// #include "CachedImageProvider.h"
#include "PanelManager.h"

static bool isHeadless(const int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            return true;
        }
    }
    return false;
}

static int runHeadless(int argc, char *argv[]) {
    const QCoreApplication app(argc, argv);

    qInfo() << "Running Headless...";

    QCoreApplication::setOrganizationName("PortableControlPanel");
    QCoreApplication::setOrganizationDomain("https://github.com/SuperTuxii/PortableControlPanel");
    QCoreApplication::setApplicationName("ControlPanelSoftware");

    PanelManager manager(QCoreApplication::instance());
    manager.tryConnect();

    return QCoreApplication::exec();
}

static int runGui(int argc, char *argv[]) {
    const QGuiApplication app(argc, argv);

    qInfo() << "Running with GUI...";

    QCoreApplication::setOrganizationName("PortableControlPanel");
    QCoreApplication::setOrganizationDomain("https://github.com/SuperTuxii/PortableControlPanel");
    QCoreApplication::setApplicationName("ControlPanelSoftware");

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.addImportPath(":/");
    // engine.addImageProvider("cached", new CachedImageProvider());
    engine.loadFromModule("ControlPanelSoftware", "Main");

    return QCoreApplication::exec();
}

int main(const int argc, char *argv[]) {
    if (isHeadless(argc, argv))
        runHeadless(argc, argv);
    else
        runGui(argc, argv);
}
