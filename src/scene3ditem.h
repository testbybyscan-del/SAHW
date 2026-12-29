#pragma once

#include <QQuickPaintedItem>

#include "scenepainter.h"

class GameEngine;

// QML item that paints the scene with ScenePainter. It repaints whenever the
// engine advances a frame.
class Scene3DItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(GameEngine *engine READ engine WRITE setEngine NOTIFY engineChanged)

public:
    explicit Scene3DItem(QQuickItem *parent = nullptr);

    GameEngine *engine() const { return m_engine; }
    void setEngine(GameEngine *engine);

    void paint(QPainter *painter) override;

signals:
    void engineChanged();

private:
    GameEngine *m_engine = nullptr;
    QMetaObject::Connection m_frameConnection;
    ScenePainter m_scenePainter;
};
