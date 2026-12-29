#pragma once

#include <QHash>
#include <QImage>
#include <QPointF>
#include <QPolygonF>
#include <QSize>
#include <QString>
#include <QVector>

#include "world.h"

class GameEngine;
class QPainter;

// Software perspective renderer for SAHW. It draws the whole scene into any
// QPainter (QQuickPaintedItem or a QImage for --render-preview) using a fixed
// storybook camera, painter-sorted 3D primitives and billboard sprites.
class ScenePainter
{
public:
    ScenePainter();

    void setEngine(const GameEngine *engine);
    const GameEngine *engine() const { return m_engine; }

    void render(QPainter *painter, const QSize &size);

private:
    struct Vec3 {
        double x = 0.0, y = 0.0, z = 0.0;
    };

    struct View {
        Vec3 cam;
        Vec3 fwd;
        Vec3 right;
        Vec3 up;
        double focal = 1.0;     // vertical: 1 / tan(vfov/2)
        double aspect = 16.0 / 9.0;
        double w = 1.0;
        double h = 1.0;
        double horizonY = 0.18; // fraction of height
    };

    enum EntityKind {
        KTree = 0,
        KBush,
        KFence,
        KHouse,
        KBarn,
        KGreenhouse,
        KCompost,
        KDecor,
        KColumn,
        KBowl,
        KPoop,
        KCharacter
    };

    struct Entity {
        double depth = 0.0;
        int kind = KTree;
        int index = -1;
        double x = 0.0, z = 0.0;
    };

    struct BillboardDef {
        QString sprite;
        double x = 0.0, z = 0.0, height = 1.0;
        double shadowRx = 0.5, shadowRz = 0.25;
    };

    struct FencePiece {
        double x0 = 0.0, z0 = 0.0, x1 = 0.0, z1 = 0.0;
        bool postStart = false, postEnd = false;
        bool gatePostStart = false, gatePostEnd = false;
        bool justPost = false;
        double postX = 0.0, postZ = 0.0;
        bool tallPost = false;
    };

    struct CloudDef {
        QString sprite;
        double baseX = 0.0;
        double yFrac = 0.5;
        double widthFrac = 0.08;
        double speed = 0.004;
    };

    void initSceneData();
    const QImage &sprite(const QString &name);

    // View and projection helpers.
    void updateView(const QSize &size);
    bool project(const Vec3 &p, QPointF *out, double *depthOut = nullptr) const;
    QPointF projectUnchecked(double x, double y, double z) const;
    double depthAt(double x, double y, double z) const;
    double ppmAt(double x, double y, double z) const;
    QPolygonF projectPoly(const QVector<Vec3> &pts, bool *ok = nullptr) const;

    // Primitive drawing.
    void fill3(QPainter &p, const QVector<Vec3> &pts, const QBrush &brush,
               const QColor &stroke = QColor(), double strokeWidth = 0.0);
    void line3(QPainter &p, const Vec3 &a, const Vec3 &b, const QPen &pen);
    void drawBox(QPainter &p, double x0, double x1, double y0, double y1,
                 double z0, double z1, const QColor &top, const QColor &front,
                 const QColor &side, int edgeAlpha = 0);
    void drawGroundEllipse(QPainter &p, double cx, double cz, double rx, double rz,
                           double y, const QColor &color, int segs = 20);
    void drawGroundRing(QPainter &p, double cx, double cz, double rIn, double rOut,
                        double y, const QColor &color, int segs = 40);
    void drawBillboard(QPainter &p, const QImage &img, double x, double yBase, double z,
                       double heightM, bool flipX = false, double opacity = 1.0);
    double groundYAt(double x, double z) const;

    // Background and ground layers.
    void drawSky(QPainter &p, double t);
    void drawHills(QPainter &p);
    void drawGround(QPainter &p, double t);
    void drawLawn(QPainter &p);
    void drawFlowerBeds(QPainter &p);
    void drawPath(QPainter &p);
    void drawPorch(QPainter &p);
    void drawGroundDetails(QPainter &p, double t);
    void drawFlowerDot(QPainter &p, double x, double y, double z, double sizeM,
                       const QColor &petal, const QColor &center);
    void drawTuft(QPainter &p, double x, double z, double sizeM);

    // Entities.
    void buildEntities(QVector<Entity> &out) const;
    void drawEntity(QPainter &p, const Entity &e, double t);
    void drawTree(QPainter &p, const BillboardDef &b);
    void drawBush(QPainter &p, const BillboardDef &b);
    void drawFencePiece(QPainter &p, const FencePiece &f);
    void drawPost(QPainter &p, double x, double z, bool tall);
    void drawHouse(QPainter &p, double t);
    void drawWindow(QPainter &p, double cx, double bottomY, double width, double height);
    void drawDoor(QPainter &p);
    void drawPorchCanopy(QPainter &p);
    void drawBarn(QPainter &p, double t);
    void drawGreenhouse(QPainter &p, double t);
    void drawCompost(QPainter &p, double t);
    void drawColumn(QPainter &p, int index);
    void drawDecor(QPainter &p, int index, double t);
    void drawKeyOnProp(QPainter &p, double x, double z, double height, double t);
    void drawBowlEntity(QPainter &p, double t);
    void drawBowlLocal(QPainter &p, bool full);
    void drawPoopEntity(QPainter &p, int index, double t);
    void drawPoopLocal(QPainter &p, double size);
    void drawCharacter(QPainter &p, int id, double t);
    void drawDemandBubble(QPainter &p, double cx, double topY, double scale);
    void drawChevron(QPainter &p, double cx, double topY, double size, const QColor &color);

    const GameEngine *m_engine = nullptr;
    View m_view;
    QHash<QString, QImage> m_sprites;
    QVector<BillboardDef> m_trees;
    QVector<BillboardDef> m_bushes;
    QVector<FencePiece> m_fence;
    QVector<CloudDef> m_clouds;
};
