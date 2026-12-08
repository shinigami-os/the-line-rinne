// The probe: the module's own view (TheLine.Rinne, from the build folder) in a plain Qt Quick window, to see what a
// wallpaper surface costs and how the cells look: frames per second, the time to sync and render one, the process's CPU
// (the worker thread included), and keys to switch between looks (Probe.qml lists them).
//   rinne-probe [--cell 8] [--rate 10] [--density 0.3] [--seconds 60]
// Prints one line a second. With --seconds, prints a summary after that long and quits; without, runs until closed.
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>
#include <algorithm>
#include <cstdio>
#include <sys/resource.h>

namespace {

double cpuSeconds()
{
    rusage u {};
    getrusage(RUSAGE_SELF, &u);
    return double(u.ru_utime.tv_sec + u.ru_stime.tv_sec) + double(u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    int cell = 8, rate = 10, seconds = 0;
    double density = 0.3;   // of the soup each new world starts with: 0 leaves it empty, so it never asks for a frame
    const QStringList args = app.arguments();
    for (int i = 1; i + 1 < args.size(); i += 2) {
        if (args[i] == "--cell")
            cell = std::clamp(args[i + 1].toInt(), 4, 32);
        else if (args[i] == "--rate")
            rate = std::clamp(args[i + 1].toInt(), 1, 60);
        else if (args[i] == "--density")
            density = std::clamp(args[i + 1].toDouble(), 0.0, 1.0);
        else if (args[i] == "--seconds")
            seconds = std::max(5, args[i + 1].toInt());
    }

    // an alpha channel, as the shell's surfaces have: without one this GPU gives a 16-bit (565) surface, wrong colours
    QQuickWindow::setDefaultAlphaBuffer(true);
    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath());   // TheLine/Rinne, beside the probe
    engine.setInitialProperties({{"cell", cell}, {"rate", rate}, {"density", density}});
    engine.loadFromModule("RinneProbe", "Probe");
    auto *window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 1;

    // sync + render of one frame, on the GUI thread with the basic loop (the shell's)
    QElapsedTimer frameTimer;
    qint64 frameNs = 0;
    int frames = 0;
    QObject::connect(window, &QQuickWindow::beforeSynchronizing, window, [&] { frameTimer.start(); }, Qt::DirectConnection);
    QObject::connect(window, &QQuickWindow::afterRendering, window, [&] { frameNs += frameTimer.nsecsElapsed(); }, Qt::DirectConnection);
    QObject::connect(window, &QQuickWindow::frameSwapped, window, [&] { ++frames; }, Qt::DirectConnection);

    int totalFrames = 0, totalGenerations = 0, second = 0;
    qint64 totalFrameNs = 0;
    double cpuStart = 0;
    QElapsedTimer wall;
    QTimer tick;
    tick.setInterval(1000);
    QObject::connect(&tick, &QTimer::timeout, [&] {
        ++second;
        const int g = window->property("generations").toInt();
        window->setProperty("generations", 0);
        // the first second has the window's first frames and the soup's start: left out of the totals
        if (second == 1) {
            cpuStart = cpuSeconds();
            wall.start();
        } else {
            totalFrames += frames;
            totalGenerations += g;
            totalFrameNs += frameNs;
        }
        std::printf("t=%2ds generations=%2d frames=%2d frame(sync+render)=%.3f ms\n", second, g, frames,
            frames ? double(frameNs) / frames / 1e6 : 0.0);
        std::fflush(stdout);
        frames = 0;
        frameNs = 0;
        if (seconds && second > seconds) {
            const double wallS = wall.elapsed() / 1000.0;
            std::printf("summary: window %dx%d, cells of %d px, %.1f s: %.2f generations/s, %.2f frames/s, frame %.3f ms, "
                        "process CPU %.2f %% of one core\n",
                window->width(), window->height(), window->property("cell").toInt(), wallS, totalGenerations / wallS,
                totalFrames / wallS, totalFrames ? double(totalFrameNs) / totalFrames / 1e6 : 0.0,
                (cpuSeconds() - cpuStart) / wallS * 100.0);
            std::fflush(stdout);
            app.quit();
        }
    });
    tick.start();
    return app.exec();
}
