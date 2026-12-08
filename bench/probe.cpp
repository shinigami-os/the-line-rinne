// The probe: a world drawn as a texture in a plain Qt Quick window, stepped at a fixed rate on the GUI thread, to see what
// a wallpaper surface costs: frames per second, the time to sync and render one, and the process's CPU.
// Not the real view (P2 has its own R8 material and a worker thread): here every generation uploads the whole world as an
// 8-bit grey image, which Qt may widen to 4 bytes a cell, so the upload is an upper bound.
//   rinne-probe [--cell 8] [--rate 10] [--seconds 60]
// Prints one line a second and a summary at the end, then quits by itself.
#include "World.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <sys/resource.h>

namespace {

double cpuSeconds()
{
    rusage u {};
    getrusage(RUSAGE_SELF, &u);
    return double(u.ru_utime.tv_sec + u.ru_stime.tv_sec) + double(u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}

class ProbeView : public QQuickItem {
public:
    ProbeView(int cell, int rate)
        : m_cell(cell)
    {
        setFlag(ItemHasContents);
        m_timer.setInterval(1000 / rate);
        QObject::connect(&m_timer, &QTimer::timeout, [this] {
            if (!m_world)
                return;
            QElapsedTimer t;
            t.start();
            m_world->step();
            m_stepNs += t.nsecsElapsed();
            ++m_generations;
            m_fresh = true;
            update();
        });
        m_timer.start();
    }

    int takeGenerations()
    {
        const int g = m_generations;
        m_generations = 0;
        return g;
    }
    qint64 takeStepNs()
    {
        const qint64 n = m_stepNs;
        m_stepNs = 0;
        return n;
    }

protected:
    void geometryChange(const QRectF &now, const QRectF &before) override
    {
        QQuickItem::geometryChange(now, before);
        const int w = int(std::ceil(now.width() / m_cell));
        const int h = int(std::ceil(now.height() / m_cell));
        if (w > 0 && h > 0 && (!m_world || m_world->width() != w || m_world->height() != h)) {
            m_world = std::make_unique<rinne::World>(w, h);
            m_world->setTrail(4);
            m_world->soup(0.3, 7);
            m_fresh = true;
            update();
        }
    }

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        auto *node = static_cast<QSGSimpleTextureNode *>(old);
        if (!m_world)
            return node;
        if (!node) {
            node = new QSGSimpleTextureNode;
            node->setOwnsTexture(true);
            node->setFiltering(QSGTexture::Nearest);
        }
        if (m_fresh) {
            const QImage image(m_world->display(), m_world->width(), m_world->height(), m_world->width(),
                QImage::Format_Grayscale8);
            node->setTexture(window()->createTextureFromImage(image.copy()));
            m_world->clearDirty();
            m_fresh = false;
        }
        node->setRect(0, 0, m_world->width() * m_cell, m_world->height() * m_cell);
        return node;
    }

private:
    int m_cell;
    QTimer m_timer;
    std::unique_ptr<rinne::World> m_world;
    bool m_fresh = false;
    int m_generations = 0;
    qint64 m_stepNs = 0;
};

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    int cell = 8, rate = 10, seconds = 60;
    const QStringList args = app.arguments();
    for (int i = 1; i + 1 < args.size(); i += 2) {
        if (args[i] == "--cell")
            cell = std::max(1, args[i + 1].toInt());
        else if (args[i] == "--rate")
            rate = std::clamp(args[i + 1].toInt(), 1, 60);
        else if (args[i] == "--seconds")
            seconds = std::max(5, args[i + 1].toInt());
    }

    QQuickWindow window;
    window.setTitle("rinne-probe");
    window.setColor(Qt::black);
    auto *view = new ProbeView(cell, rate);
    view->setParentItem(window.contentItem());
    QObject::connect(&window, &QQuickWindow::widthChanged, view, [&] { view->setWidth(window.width()); });
    QObject::connect(&window, &QQuickWindow::heightChanged, view, [&] { view->setHeight(window.height()); });

    // sync + render of one frame, on the GUI thread with the basic loop (the shell's)
    QElapsedTimer frameTimer;
    qint64 frameNs = 0;
    int frames = 0;
    QObject::connect(&window, &QQuickWindow::beforeSynchronizing, &window, [&] { frameTimer.start(); }, Qt::DirectConnection);
    QObject::connect(&window, &QQuickWindow::afterRendering, &window, [&] { frameNs += frameTimer.nsecsElapsed(); }, Qt::DirectConnection);
    QObject::connect(&window, &QQuickWindow::frameSwapped, &window, [&] { ++frames; }, Qt::DirectConnection);

    int totalFrames = 0, totalGenerations = 0, second = 0;
    qint64 totalFrameNs = 0, totalStepNs = 0;
    double cpuStart = 0;
    QElapsedTimer wall;
    QTimer tick;
    tick.setInterval(1000);
    QObject::connect(&tick, &QTimer::timeout, [&] {
        ++second;
        const int g = view->takeGenerations();
        const qint64 stepNs = view->takeStepNs();
        // the first second has the window's first frames and the soup's start: left out of the totals
        if (second == 1) {
            cpuStart = cpuSeconds();
            wall.start();
        } else {
            totalFrames += frames;
            totalGenerations += g;
            totalFrameNs += frameNs;
            totalStepNs += stepNs;
        }
        std::printf("t=%2ds generations=%2d frames=%2d step=%.3f ms frame(sync+render)=%.3f ms\n", second, g, frames,
            g ? double(stepNs) / g / 1e6 : 0.0, frames ? double(frameNs) / frames / 1e6 : 0.0);
        std::fflush(stdout);
        frames = 0;
        frameNs = 0;
        if (second > seconds) {
            const double wallS = wall.elapsed() / 1000.0;
            std::printf("summary: window %dx%d, world %dx%d cells of %d px, %.1f s: %.2f generations/s, %.2f frames/s, "
                        "step %.3f ms, frame %.3f ms, process CPU %.2f %% of one core\n",
                window.width(), window.height(), int(std::ceil(double(window.width()) / cell)),
                int(std::ceil(double(window.height()) / cell)), cell, wallS, totalGenerations / wallS, totalFrames / wallS,
                totalGenerations ? double(totalStepNs) / totalGenerations / 1e6 : 0.0,
                totalFrames ? double(totalFrameNs) / totalFrames / 1e6 : 0.0, (cpuSeconds() - cpuStart) / wallS * 100.0);
            std::fflush(stdout);
            app.quit();
        }
    });
    tick.start();

    window.resize(1280, 720);
    window.show();
    return app.exec();
}
