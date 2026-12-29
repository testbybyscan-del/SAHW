#pragma once

#include <QPointF>
#include <QVector>

// Shared world layout and static prop list. Both the simulation
// (GameEngine) and the custom 3D renderer (ScenePainter) use these values.
namespace Sahw {

constexpr double PlotHalf = 8.0;
constexpr double PlayMin = -7.55;
constexpr double PlayMax = 7.55;

struct RectXZ {
    double x0;
    double x1;
    double z0;
    double z1;

    bool contains(const QPointF &p, double margin = 0.0) const
    {
        return p.x() >= x0 - margin && p.x() <= x1 + margin
               && p.y() >= z0 - margin && p.y() <= z1 + margin;
    }
};

// Main house (front facade faces the camera, z = -0.2).
constexpr double HouseX0 = 1.7;
constexpr double HouseX1 = 7.3;
constexpr double HouseZFront = -0.2;
constexpr double HouseZBack = -4.2;
constexpr double HouseBaseTop = 0.45;
constexpr double HouseEaveY = 3.05;
constexpr double HouseRidgeY = 4.85;
constexpr double HouseDoorX = 4.5;
constexpr double HouseWindowLeftX = 2.85;
constexpr double HouseWindowRightX = 6.15;

inline const RectXZ HouseRect{HouseX0, HouseX1, HouseZBack, HouseZFront};
inline const RectXZ BarnRect{-6.6, -2.8, -5.3, -2.4};
inline const RectXZ GreenhouseRect{-6.9, -3.3, 2.25, 5.05};
inline const RectXZ CompostRect{-7.6, -6.4, -0.35, 0.75};

inline const QPointF CompostCenter{-7.0, 0.2};
inline const QPointF BowlHome{HouseDoorX, 0.55};
inline const QPointF HousewifeStart{HouseDoorX, 1.95};
inline const QPointF DogStart{2.2, 3.7};
inline const QPointF CatStart{6.25, 3.1};

inline const QPointF BarnCenter{-4.7, -3.85};
inline const QPointF GreenhouseCenter{-5.1, 3.65};
inline const QPointF HouseCenter{4.5, -2.2};

constexpr double KeyTouchRadius = 0.92;
constexpr double CompostUseRadius = 1.25;
constexpr double BowlRespawnDelay = 4.0;
constexpr int MaxPoops = 12;

enum DecorType {
    DecorCrate = 0,
    DecorFlowerPot = 1,
    DecorLantern = 2,
    DecorWateringCan = 3
};

struct DecorProp {
    double x;
    double z;
    int type;
};

// Props standing by the porch and along the house wall. One of them hides
// the role key. The list is deliberately part of the fixed scene: the same
// props are drawn on every run, only the hidden key position is random.
inline const QVector<DecorProp> &decorProps()
{
    static const QVector<DecorProp> props{
        {1.05, -1.35, DecorCrate},
        {1.05, -2.85, DecorFlowerPot},
        {2.15, 1.05, DecorFlowerPot},
        {6.90, 1.05, DecorLantern},
        {5.78, 1.12, DecorWateringCan},
        {7.15, 2.65, DecorCrate},
    };
    return props;
}

inline int decorPropCount()
{
    return decorProps().size();
}

inline bool isInsidePlayArea(const QPointF &p, double radius)
{
    return p.x() >= PlayMin + radius * 0.0 && p.x() <= PlayMax
           && p.y() >= -PlotHalf + 0.45 && p.y() <= PlotHalf - 0.45;
}

inline bool hitsRect(const QPointF &p, double radius, const RectXZ &r)
{
    return r.contains(p, radius);
}

inline bool hitsObstacle(const QPointF &p, double radius)
{
    return hitsRect(p, radius, HouseRect)
           || hitsRect(p, radius, BarnRect)
           || hitsRect(p, radius, GreenhouseRect)
           || hitsRect(p, radius, CompostRect);
}

inline bool isBlockedForCharacter(const QPointF &p, double radius)
{
    if (p.x() < PlayMin || p.x() > PlayMax)
        return true;
    if (p.y() < -PlotHalf + 0.6 || p.y() > PlotHalf - 0.55)
        return true;
    return hitsObstacle(p, radius);
}

inline bool isBlockedForItem(const QPointF &p, double margin = 0.22)
{
    if (p.x() < PlayMin + 0.2 || p.x() > PlayMax - 0.2)
        return true;
    if (p.y() < -PlotHalf + 0.8 || p.y() > PlotHalf - 0.8)
        return true;
    return hitsObstacle(p, margin);
}

inline bool onPorch(const QPointF &p)
{
    return p.x() >= 3.3 && p.x() <= 5.7 && p.y() <= 1.0 && p.y() >= -0.25;
}

} // namespace Sahw
