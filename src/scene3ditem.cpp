#include "scene3ditem.h"
#include "gameengine.h"

#include <QPainter>

Scene3DItem::Scene3DItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setRenderTarget(QQuickPaintedItem::Image);
    setAntialiasing(true);
    setOpaquePainting(true);
}

void Scene3DItem::setEngine(GameEngine *engine)
{
    if (m_engine == engine)
        return;

    if (m_frameConnection) {
        disconnect(m_frameConnection);
        m_frameConnection = QMetaObject::Connection();
    }

    m_engine = engine;
    m_scenePainter.setEngine(m_engine);

    if (m_engine) {
        m_frameConnection = connect(m_engine, &GameEngine::frameAdvanced,
                                    this, [this]() { update(); });
    }

    emit engineChanged();
    update();
}

void Scene3DItem::paint(QPainter *painter)
{
    if (!painter)
        return;
    QSize target = size().toSize();
    if (target.width() <= 0 || target.height() <= 0)
        return;
    m_scenePainter.render(painter, target);
}
