#include "scenepainter.h"
#include "gameengine.h"

#include <QBrush>
#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>
#include <QSet>
#include <QTransform>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kCamX = -1.05;
constexpr double kCamY = 7.49;
constexpr double kCamZ = 17.15;
constexpr double kTgtX = 0.26;
constexpr double kTgtY = 1.75;
constexpr double kTgtZ = -0.9;
constexpr double kBaseFovDeg = 52.8;
constexpr double kBaseAspect = 16.0 / 9.0;
constexpr double kMaxFovDeg = 86.0;
constexpr double kPi = 3.14159265358979323846;

constexpr double kPorchX0 = 3.3;
constexpr double kPorchX1 = 5.7;
constexpr double kPorchZ0 = -0.2;
constexpr double kPorchZ1 = 1.0;
constexpr double kPorchTop = 0.12;
constexpr double kStepX0 = 3.85;
constexpr double kStepX1 = 5.15;
constexpr double kStepZ1 = 1.32;
constexpr double kStepTop = 0.06;

const double kColX[2] = {3.42, 5.58};
constexpr double kColZ = 0.88;

double frac(double v)
{
    return v - std::floor(v);
}

QColor rgba(int r, int g, int b, int a = 255)
{
    return QColor(r, g, b, a);
}

QPen pxPen(const QColor &c, double widthPx)
{
    QPen pen(c);
    pen.setWidthF(widthPx);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    return pen;
}

QFont uiFont(double pixelSize, bool bold = true)
{
    QFont f(QStringLiteral("DejaVu Sans"));
    f.setBold(bold);
    f.setPixelSize(std::max(8, int(std::lround(pixelSize))));
    return f;
}

} // namespace

// ===========================================================================
// Construction and static scene layout
// ===========================================================================

ScenePainter::ScenePainter()
{
    initSceneData();
}

void ScenePainter::setEngine(const GameEngine *engine)
{
    m_engine = engine;
}

void ScenePainter::initSceneData()
{
    // Trees outside the plot (x, z, height).
    m_trees = {
        {QStringLiteral("tree"), -10.9, -5.3, 4.7, 1.35, 0.6},
        {QStringLiteral("tree"), -10.3, 3.0, 4.1, 1.2, 0.55},
        {QStringLiteral("tree"), 10.9, -4.8, 4.9, 1.4, 0.6},
        {QStringLiteral("tree"), 10.5, 4.0, 4.2, 1.25, 0.55},
        {QStringLiteral("tree"), 0.5, -11.8, 5.1, 1.5, 0.65},
        {QStringLiteral("tree"), -2.2, -12.4, 4.4, 1.3, 0.55},
        {QStringLiteral("tree"), 12.8, -9.6, 4.6, 1.3, 0.6},
        {QStringLiteral("tree"), -12.6, 8.4, 4.4, 1.3, 0.55},
        {QStringLiteral("tree_pine"), -9.9, -9.6, 5.4, 1.2, 0.55},
        {QStringLiteral("tree_pine"), 9.8, -9.4, 5.2, 1.2, 0.55},
    };

    // Bushes along the outside of the fence.
    m_bushes = {
        {QStringLiteral("bush1"), -9.25, 6.0, 1.25, 1.15, 0.35},
        {QStringLiteral("bush1"), 9.3, 5.5, 1.35, 1.2, 0.35},
        {QStringLiteral("bush1"), -9.3, -2.4, 1.1, 1.05, 0.32},
        {QStringLiteral("bush1"), 9.3, -1.9, 1.2, 1.1, 0.32},
        {QStringLiteral("bush2"), -9.15, 0.9, 0.95, 0.55, 0.22},
        {QStringLiteral("bush2"), 9.2, 1.6, 1.05, 0.58, 0.24},
        {QStringLiteral("bush3"), -9.05, 4.0, 1.15, 0.6, 0.24},
        {QStringLiteral("bush3"), 9.25, 3.2, 1.2, 0.62, 0.25},
    };

    m_clouds = {
        {QStringLiteral("cloud1"), 0.02, 0.52, 0.085, 0.0022},
        {QStringLiteral("cloud2"), 0.36, 0.46, 0.095, 0.0016},
        {QStringLiteral("cloud1"), 0.66, 0.62, 0.070, 0.0028},
        {QStringLiteral("cloud2"), 0.92, 0.44, 0.062, 0.0019},
        {QStringLiteral("cloud1"), 1.24, 0.58, 0.090, 0.0024},
    };

    // --- Fence builder -----------------------------------------------------
    auto addRun = [this](double x0, double z0, double x1, double z1) {
        const double len = std::hypot(x1 - x0, z1 - z0);
        if (len < 0.05)
            return;
        const int n = std::max(1, int(std::ceil(len / 2.0)));
        for (int i = 0; i < n; ++i) {
            FencePiece fp;
            const double t0 = double(i) / n;
            const double t1 = double(i + 1) / n;
            fp.x0 = x0 + (x1 - x0) * t0;
            fp.z0 = z0 + (z1 - z0) * t0;
            fp.x1 = x0 + (x1 - x0) * t1;
            fp.z1 = z0 + (z1 - z0) * t1;
            fp.postStart = (i == 0);
            fp.postEnd = (i == n - 1);
            m_fence.append(fp);
        }
    };

    const double P = Sahw::PlotHalf; // 8.0
    // Front fence with an open gate (x 3.6..5.4).
    addRun(-P, P, 3.6, P);
    addRun(5.4, P, P, P);
    // Left, back and right sides.
    addRun(-P, P, -P, -P);
    addRun(-P, -P, P, -P);
    addRun(P, -P, P, P);

    // Gate posts (taller, individually depth-sorted).
    {
        FencePiece gp;
        gp.justPost = true;
        gp.tallPost = true;
        gp.postX = 3.6;
        gp.postZ = P;
        gp.x0 = gp.x1 = 3.6;
        gp.z0 = gp.z1 = P;
        m_fence.append(gp);
        gp.postX = 5.4;
        gp.x0 = gp.x1 = 5.4;
        gp.z0 = gp.z1 = P;
        m_fence.append(gp);
    }
}

const QImage &ScenePainter::sprite(const QString &name)
{
    auto it = m_sprites.find(name);
    if (it != m_sprites.end())
        return it.value();
    QImage img(QStringLiteral(":/assets/sprites/%1.png").arg(name));
    if (!img.isNull())
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    return *m_sprites.insert(name, img);
}

// ===========================================================================
// View and projection
// ===========================================================================

void ScenePainter::updateView(const QSize &size)
{
    View &v = m_view;
    v.w = std::max(1, size.width());
    v.h = std::max(1, size.height());
    v.aspect = v.w / v.h;
    v.cam = {kCamX, kCamY, kCamZ};

    double fx = kTgtX - kCamX;
    double fy = kTgtY - kCamY;
    double fz = kTgtZ - kCamZ;
    double l = std::sqrt(fx * fx + fy * fy + fz * fz);
    fx /= l;
    fy /= l;
    fz /= l;
    v.fwd = {fx, fy, fz};

    // right = normalize(cross(fwd, (0,1,0))) = normalize((-fz, 0, fx))
    double rx = -fz;
    double rz = fx;
    l = std::sqrt(rx * rx + rz * rz);
    rx /= l;
    rz /= l;
    v.right = {rx, 0.0, rz};

    // up = cross(right, fwd)
    v.up = {-rz * fy, rz * fx - rx * fz, rx * fy};

    // Vertical FOV: 52.8 deg at 16:9 and wider. On narrower screens widen the
    // vertical FOV to preserve horizontal coverage (capped at 86 deg).
    double tanHalf = std::tan(kBaseFovDeg * kPi / 360.0);
    if (v.aspect < kBaseAspect) {
        tanHalf = tanHalf * kBaseAspect / v.aspect;
        const double cap = std::tan(kMaxFovDeg * kPi / 360.0);
        if (tanHalf > cap)
            tanHalf = cap;
    }
    v.focal = 1.0 / tanHalf;

    // Screen row (fraction of height) of the horizon.
    double hx = fx, hz = fz;
    l = std::sqrt(hx * hx + hz * hz);
    hx /= l;
    hz /= l;
    const double dotUp = hx * v.up.x + hz * v.up.z;
    const double dotFwd = hx * v.fwd.x + hz * v.fwd.z;
    const double ndcY = -(dotUp / dotFwd) * v.focal;
    v.horizonY = 0.5 + ndcY * 0.5;
}

bool ScenePainter::project(const Vec3 &p, QPointF *out, double *depthOut) const
{
    const View &v = m_view;
    const double dx = p.x - v.cam.x;
    const double dy = p.y - v.cam.y;
    const double dz = p.z - v.cam.z;
    const double cz = dx * v.fwd.x + dy * v.fwd.y + dz * v.fwd.z;
    if (cz < 0.08)
        return false;
    const double cx = dx * v.right.x + dy * v.right.y + dz * v.right.z;
    const double cy = dx * v.up.x + dy * v.up.y + dz * v.up.z;
    const double ndcX = (cx / cz) * v.focal / v.aspect;
    const double ndcY = (cy / cz) * v.focal;
    if (out) {
        out->setX((0.5 + ndcX * 0.5) * v.w);
        out->setY((0.5 - ndcY * 0.5) * v.h);
    }
    if (depthOut)
        *depthOut = cz;
    return true;
}

QPointF ScenePainter::projectUnchecked(double x, double y, double z) const
{
    QPointF out;
    project({x, y, z}, &out);
    return out;
}

double ScenePainter::depthAt(double x, double y, double z) const
{
    const View &v = m_view;
    return (x - v.cam.x) * v.fwd.x + (y - v.cam.y) * v.fwd.y + (z - v.cam.z) * v.fwd.z;
}

double ScenePainter::ppmAt(double x, double y, double z) const
{
    const double cz = depthAt(x, y, z);
    if (cz < 0.1)
        return 1.0;
    return m_view.h * m_view.focal / (2.0 * cz);
}

QPolygonF ScenePainter::projectPoly(const QVector<Vec3> &pts, bool *ok) const
{
    QPolygonF poly;
    poly.reserve(pts.size());
    bool all = true;
    for (const Vec3 &v : pts) {
        QPointF s;
        if (!project(v, &s)) {
            all = false;
            break;
        }
        poly << s;
    }
    if (ok)
        *ok = all;
    return poly;
}

double ScenePainter::groundYAt(double x, double z) const
{
    if (x >= kPorchX0 && x <= kPorchX1 && z >= kPorchZ0 && z <= kPorchZ1)
        return kPorchTop;
    if (x >= kStepX0 && x <= kStepX1 && z > kPorchZ1 && z <= kStepZ1)
        return kStepTop;
    return 0.0;
}

// ===========================================================================
// Primitive drawing
// ===========================================================================

void ScenePainter::fill3(QPainter &p, const QVector<Vec3> &pts, const QBrush &brush,
                         const QColor &stroke, double strokeWidth)
{
    bool ok = false;
    const QPolygonF poly = projectPoly(pts, &ok);
    if (!ok || poly.size() < 3)
        return;
    if (stroke.isValid() && stroke.alpha() > 0) {
        p.setPen(pxPen(stroke, strokeWidth));
        p.setBrush(brush);
        p.drawPolygon(poly);
    } else {
        p.setPen(Qt::NoPen);
        p.setBrush(brush);
        p.drawPolygon(poly);
    }
}

void ScenePainter::line3(QPainter &p, const Vec3 &a, const Vec3 &b, const QPen &pen)
{
    QPointF sa, sb;
    if (!project(a, &sa) || !project(b, &sb))
        return;
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawLine(sa, sb);
}

void ScenePainter::drawBox(QPainter &p, double x0, double x1, double y0, double y1,
                           double z0, double z1, const QColor &top, const QColor &front,
                           const QColor &side, int edgeAlpha)
{
    const QColor edge = edgeAlpha > 0 ? QColor(40, 28, 18, edgeAlpha) : QColor();
    const double cx = m_view.cam.x;
    // Visible side face (camera sits at x = -1.05 for the whole scene).
    if (cx < x0) {
        fill3(p, {{x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}}, side, edge, 1.0);
    } else if (cx > x1) {
        fill3(p, {{x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}}, side, edge, 1.0);
    }
    if (m_view.cam.y > y1) {
        fill3(p, {{x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}}, top, edge, 1.0);
    }
    fill3(p, {{x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}}, front, edge, 1.0);
}

void ScenePainter::drawGroundEllipse(QPainter &p, double cx, double cz, double rx, double rz,
                                     double y, const QColor &color, int segs)
{
    QPolygonF poly;
    poly.reserve(segs);
    for (int i = 0; i < segs; ++i) {
        const double a = 2.0 * kPi * i / segs;
        QPointF s;
        if (!project({cx + rx * std::cos(a), y, cz + rz * std::sin(a)}, &s))
            return;
        poly << s;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawPolygon(poly);
}

void ScenePainter::drawGroundRing(QPainter &p, double cx, double cz, double rIn, double rOut,
                                  double y, const QColor &color, int segs)
{
    QPolygonF outer, inner;
    outer.reserve(segs);
    inner.reserve(segs);
    for (int i = 0; i < segs; ++i) {
        const double a = 2.0 * kPi * i / segs;
        QPointF s1, s2;
        if (!project({cx + rOut * std::cos(a), y, cz + rOut * std::sin(a)}, &s1))
            return;
        if (!project({cx + rIn * std::cos(a), y, cz + rIn * std::sin(a)}, &s2))
            return;
        outer << s1;
        inner << s2;
    }
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    path.addPolygon(outer);
    path.closeSubpath();
    path.addPolygon(inner);
    path.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::NoBrush);
    p.fillPath(path, color);
}

void ScenePainter::drawBillboard(QPainter &p, const QImage &img, double x, double yBase, double z,
                                 double heightM, bool flipX, double opacity)
{
    if (img.isNull() || opacity <= 0.0)
        return;
    QPointF foot, head;
    if (!project({x, yBase, z}, &foot) || !project({x, yBase + heightM, z}, &head))
        return;
    const double heightPx = foot.y() - head.y();
    if (heightPx < 1.0)
        return;
    const double ppm = ppmAt(x, yBase, z);
    const double widthPx = heightM * double(img.width()) / double(img.height()) * ppm;

    p.save();
    p.setOpacity(opacity);
    const QRectF target(foot.x() - widthPx * 0.5, foot.y() - heightPx, widthPx, heightPx);
    if (flipX) {
        p.translate(foot.x(), 0.0);
        p.scale(-1.0, 1.0);
        p.drawImage(QRectF(-widthPx * 0.5, foot.y() - heightPx, widthPx, heightPx), img);
    } else {
        p.drawImage(target, img);
    }
    p.restore();
}

// ===========================================================================
// Sky, hills and ground
// ===========================================================================

void ScenePainter::render(QPainter *painter, const QSize &size)
{
    if (!painter || size.width() <= 0 || size.height() <= 0)
        return;
    QPainter &p = *painter;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    updateView(size);
    const double t = m_engine ? m_engine->time() : 0.0;

    p.fillRect(QRect(0, 0, size.width(), size.height()), QColor(120, 184, 226));

    drawSky(p, t);
    drawHills(p);
    drawGround(p, t);

    QVector<Entity> entities;
    buildEntities(entities);
    std::sort(entities.begin(), entities.end(), [](const Entity &a, const Entity &b) {
        if (a.depth != b.depth)
            return a.depth > b.depth; // far to near
        return a.kind > b.kind;
    });
    for (const Entity &e : entities)
        drawEntity(p, e, t);

    p.restore();
}

void ScenePainter::drawSky(QPainter &p, double t)
{
    const double W = m_view.w;
    const double H = m_view.h;
    const double hyPx = m_view.horizonY * H;

    QLinearGradient g(0.0, 0.0, 0.0, hyPx + 2.0);
    g.setColorAt(0.0, QColor(72, 146, 212));
    g.setColorAt(0.50, QColor(120, 186, 233));
    g.setColorAt(0.82, QColor(178, 219, 243));
    g.setColorAt(1.0, QColor(228, 242, 238));
    p.fillRect(QRectF(0.0, 0.0, W, hyPx + 2.0), g);

    // Soft sun with a warm halo in the upper left.
    const QPointF sun(0.135 * W, 0.050 * H);
    const double glowR = std::max(W, H) * 0.17;
    QRadialGradient sg(sun, glowR);
    sg.setColorAt(0.0, QColor(255, 252, 228, 215));
    sg.setColorAt(0.14, QColor(255, 245, 198, 130));
    sg.setColorAt(0.45, QColor(255, 240, 188, 40));
    sg.setColorAt(1.0, QColor(255, 240, 188, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(sg);
    p.drawEllipse(sun, glowR, glowR);
    p.setBrush(QColor(255, 251, 230));
    p.drawEllipse(sun, 0.030 * H, 0.030 * H);

    // Drifting CC0 clouds (wrap horizontally).
    for (const CloudDef &c : m_clouds) {
        const QImage &img = sprite(c.sprite);
        if (img.isNull())
            continue;
        double xf = std::fmod(c.baseX + t * c.speed + 2.0, 1.56);
        if (xf < 0.0)
            xf += 1.56;
        const double x = (xf - 0.28) * W;
        const double cw = c.widthFrac * W;
        const double ch = cw * double(img.height()) / double(img.width());
        const double cy = hyPx * c.yFrac;
        double top = cy - ch * 0.5;
        if (top + ch > hyPx * 0.985)
            top = hyPx * 0.985 - ch;
        if (top < -ch * 0.25)
            top = -ch * 0.25;
        p.save();
        p.setOpacity(0.92);
        p.drawImage(QRectF(x - cw * 0.5, top, cw, ch), img);
        p.restore();
    }
}

void ScenePainter::drawHills(QPainter &p)
{
    const double W = m_view.w;
    const double H = m_view.h;
    const double hyPx = m_view.horizonY * H;

    auto layer = [&](double amp, double base, const QColor &topCol, const QColor &botCol,
                     double phase) {
        QPainterPath path;
        path.moveTo(0.0, hyPx + 8.0);
        for (double x = 0.0; x <= W + 8.0; x += 8.0) {
            const double u = x / W;
            const double wave = 0.55 * std::sin(u * 5.3 + phase)
                                + 0.30 * std::sin(u * 11.0 + phase * 1.7)
                                + 0.25 * std::sin(u * 2.1 + phase * 0.6);
            path.lineTo(x, hyPx - (base + amp * wave) * H);
        }
        path.lineTo(W + 8.0, hyPx + 8.0);
        path.closeSubpath();
        QLinearGradient g(0.0, hyPx - (base + amp) * H, 0.0, hyPx + 8.0);
        g.setColorAt(0.0, topCol);
        g.setColorAt(1.0, botCol);
        p.fillPath(path, g);
    };

    layer(0.018, 0.022, QColor(176, 213, 178), QColor(198, 227, 194), 0.7);
    layer(0.015, 0.007, QColor(139, 196, 133), QColor(160, 210, 150), 2.4);
}

void ScenePainter::drawGround(QPainter &p, double t)
{
    const double W = m_view.w;
    const double H = m_view.h;
    const double hyPx = m_view.horizonY * H;

    QLinearGradient g(0.0, hyPx, 0.0, H);
    g.setColorAt(0.0, QColor(166, 214, 150));
    g.setColorAt(0.16, QColor(138, 203, 116));
    g.setColorAt(0.55, QColor(112, 186, 91));
    g.setColorAt(1.0, QColor(86, 162, 73));
    p.fillRect(QRectF(0.0, hyPx, W, H - hyPx + 1.0), g);

    // Meadow road outside the gate, continuing towards the camera.
    fill3(p, {{3.55, 0.002, Sahw::PlotHalf}, {5.45, 0.002, Sahw::PlotHalf},
              {6.8, 0.002, 15.0}, {2.2, 0.002, 15.0}},
          QColor(213, 197, 164, 135));

    drawLawn(p);
    drawFlowerBeds(p);
    drawPath(p);
    drawPorch(p);
    drawGroundDetails(p, t);

    // Haze along the horizon to soften the far lawn.
    QLinearGradient haze(0.0, hyPx - 1.0, 0.0, hyPx + 0.055 * H);
    haze.setColorAt(0.0, QColor(226, 244, 234, 110));
    haze.setColorAt(1.0, QColor(226, 244, 234, 0));
    p.fillRect(QRectF(0.0, hyPx - 1.0, W, 0.055 * H + 1.0), haze);
}

void ScenePainter::drawLawn(QPainter &p)
{
    const double P = Sahw::PlotHalf;
    const double lift = 0.004;

    const QPointF pBack = projectUnchecked(-P, lift, -P);
    const QPointF pFront = projectUnchecked(-P, lift, P);
    QLinearGradient lawn(pBack, pFront);
    lawn.setColorAt(0.0, QColor(160, 214, 131));
    lawn.setColorAt(0.35, QColor(133, 198, 110));
    lawn.setColorAt(1.0, QColor(116, 187, 95));

    fill3(p, {{-P, lift, -P}, {P, lift, -P}, {P, lift, P}, {-P, lift, P}}, lawn,
          QColor(70, 120, 58, 80), 1.5);

    // Mowing stripes along x.
    for (int i = 0; i < 8; ++i) {
        const double xa = -P + i * 2.0;
        const double xb = xa + 2.0;
        const QColor tone = (i % 2 == 0) ? QColor(255, 255, 230, 16) : QColor(20, 70, 20, 18);
        fill3(p, {{xa, lift + 0.002, -P}, {xb, lift + 0.002, -P},
                  {xb, lift + 0.002, P}, {xa, lift + 0.002, P}}, tone);
    }

    // Gentle inner border along the fence line.
    line3(p, {-P, lift + 0.005, -P}, {P, lift + 0.005, -P}, pxPen(QColor(50, 95, 45, 70), 2.0));
    line3(p, {-P, lift + 0.005, -P}, {-P, lift + 0.005, P}, pxPen(QColor(50, 95, 45, 60), 2.0));
    line3(p, {P, lift + 0.005, -P}, {P, lift + 0.005, P}, pxPen(QColor(50, 95, 45, 60), 2.0));
}

void ScenePainter::drawFlowerDot(QPainter &p, double x, double y, double z, double sizeM,
                                 const QColor &petal, const QColor &center)
{
    QPointF s;
    if (!project({x, y, z}, &s))
        return;
    double r = sizeM * ppmAt(x, y, z);
    r = std::clamp(r, 1.4, 14.0);
    p.setPen(Qt::NoPen);
    p.setBrush(petal);
    for (int k = 0; k < 5; ++k) {
        const double a = 2.0 * kPi * k / 5.0 + 0.3;
        p.drawEllipse(QPointF(s.x() + std::cos(a) * r * 0.60, s.y() + std::sin(a) * r * 0.60),
                      r * 0.52, r * 0.52);
    }
    p.setBrush(center);
    p.drawEllipse(s, r * 0.36, r * 0.36);
}

void ScenePainter::drawFlowerBeds(QPainter &p)
{
    struct Bed {
        double x0, x1, z0, z1;
    };
    const Bed beds[2] = {{1.85, 3.12, -0.08, 0.76}, {5.88, 7.15, -0.08, 0.76}};
    const QColor petals[5] = {QColor(255, 107, 107), QColor(255, 212, 77),
                              QColor(255, 143, 177), QColor(255, 157, 77),
                              QColor(181, 140, 255)};

    for (int b = 0; b < 2; ++b) {
        const Bed &bed = beds[b];
        const double y = 0.012;
        fill3(p, {{bed.x0, y, bed.z0}, {bed.x1, y, bed.z0}, {bed.x1, y, bed.z1}, {bed.x0, y, bed.z1}},
              QColor(108, 77, 52), QColor(76, 53, 35, 180), 1.5);
        for (int k = 0; k < 2; ++k) {
            const double zz = bed.z0 + (bed.z1 - bed.z0) * (k == 0 ? 0.36 : 0.70);
            line3(p, {bed.x0 + 0.06, y + 0.004, zz}, {bed.x1 - 0.06, y + 0.004, zz},
                  pxPen(QColor(70, 46, 30, 95), 1.2));
        }
        for (int i = 0; i < 18; ++i) {
            const double fx = bed.x0 + 0.10
                              + frac(i * 0.6180339 + b * 0.27) * (bed.x1 - bed.x0 - 0.20);
            const double fz = bed.z0 + 0.10
                              + frac(i * 0.3819660 + b * 0.41) * (bed.z1 - bed.z0 - 0.22);
            const double hh = 0.07 + 0.10 * frac(i * 0.754877);
            const double sz = 0.085 + 0.055 * frac(i * 0.569840);
            // leaf clump
            const QPointF base = projectUnchecked(fx, 0.06, fz);
            const double ppm = ppmAt(fx, 0.05, fz);
            const double lr = std::clamp(0.095 * ppm, 2.0, 22.0);
            p.setPen(Qt::NoPen);
            p.setBrush((i + b) % 2 == 0 ? QColor(58, 132, 62, 225) : QColor(76, 152, 72, 225));
            p.drawEllipse(QPointF(base.x() - lr * 0.5, base.y() - lr * 0.25), lr, lr * 0.62);
            p.drawEllipse(QPointF(base.x() + lr * 0.55, base.y() - lr * 0.2), lr * 0.85, lr * 0.55);
            drawFlowerDot(p, fx, 0.09 + hh, fz, sz, petals[(i + b * 2) % 5],
                          QColor(255, 222, 96));
        }
    }
}

void ScenePainter::drawPath(QPainter &p)
{
    for (int i = 0; i < 12; ++i) {
        const double z = 1.64 + i * 0.55;
        const double x = 4.5 + ((i % 2 == 0) ? 0.12 : -0.12) + 0.05 * std::sin(i * 1.7);
        const double rx = 0.44 - 0.025 * std::sin(i * 2.3);
        const double rz = 0.255;
        const double y = 0.010 + (i % 3) * 0.0007;
        QPolygonF poly;
        for (int k = 0; k < 16; ++k) {
            const double a = 2.0 * kPi * k / 16;
            poly << projectUnchecked(x + rx * std::cos(a), y, z + rz * std::sin(a));
        }
        p.setPen(pxPen(QColor(108, 94, 76, 150), 1.2));
        p.setBrush((i % 2 == 0) ? QColor(207, 196, 176) : QColor(197, 185, 165));
        p.drawPolygon(poly);
        // soft highlight
        QPolygonF hi;
        for (int k = 0; k < 12; ++k) {
            const double a = 2.0 * kPi * k / 12;
            hi << projectUnchecked(x - 0.05 + rx * 0.6 * std::cos(a), y + 0.002,
                                   z - 0.02 + rz * 0.55 * std::sin(a));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(236, 228, 210, 120));
        p.drawPolygon(hi);
    }
}

void ScenePainter::drawPorch(QPainter &p)
{
    // Slab.
    drawBox(p, kPorchX0, kPorchX1, 0.0, kPorchTop, kPorchZ0, kPorchZ1,
            QColor(202, 154, 102), QColor(170, 122, 74), QColor(144, 101, 58), 45);
    // Step.
    drawBox(p, kStepX0, kStepX1, 0.0, kStepTop, kPorchZ1, kStepZ1,
            QColor(188, 140, 88), QColor(158, 112, 68), QColor(134, 92, 52), 45);

    // Plank seams on the slab.
    for (int k = 1; k < 6; ++k) {
        const double x = kPorchX0 + k * 0.4;
        line3(p, {x, kPorchTop + 0.002, kPorchZ0 + 0.02}, {x, kPorchTop + 0.002, kPorchZ1 - 0.02},
              pxPen(QColor(92, 60, 32, 80), 1.1));
    }
    line3(p, {kPorchX0 + 0.03, kPorchTop + 0.003, 0.38}, {kPorchX1 - 0.03, kPorchTop + 0.003, 0.38},
          pxPen(QColor(92, 60, 32, 55), 1.0));
    line3(p, {kPorchX0 + 0.03, kPorchTop + 0.003, 0.70}, {kPorchX1 - 0.03, kPorchTop + 0.003, 0.70},
          pxPen(QColor(92, 60, 32, 55), 1.0));

    // Doormat.
    const double my = kPorchTop + 0.004;
    fill3(p, {{4.08, my, 0.12}, {4.92, my, 0.12}, {4.92, my, 0.70}, {4.08, my, 0.70}},
          QColor(166, 74, 60), QColor(118, 46, 38, 200), 1.4);
    for (int k = 1; k <= 2; ++k) {
        const double z = 0.12 + k * 0.193;
        line3(p, {4.14, my + 0.002, z}, {4.86, my + 0.002, z}, pxPen(QColor(255, 214, 190, 95), 1.3));
    }
}

void ScenePainter::drawTuft(QPainter &p, double x, double z, double sizeM)
{
    QPointF base;
    if (!project({x, 0.0, z}, &base))
        return;
    const double ppm = ppmAt(x, 0.0, z);
    const double h = sizeM * ppm;
    if (h < 1.5)
        return;
    p.setBrush(Qt::NoBrush);
    for (int k = -1; k <= 1; ++k) {
        QPainterPath path;
        path.moveTo(base.x() + k * h * 0.18, base.y());
        path.quadTo(base.x() + k * h * 0.42, base.y() - h * 0.55,
                    base.x() + k * h * 0.62, base.y() - h * (k == 0 ? 1.0 : 0.8));
        p.setPen(pxPen(k == 0 ? QColor(64, 138, 60, 180) : QColor(84, 160, 74, 165),
                       std::clamp(h * 0.10, 1.0, 2.4)));
        p.drawPath(path);
    }
}

void ScenePainter::drawGroundDetails(QPainter &p, double t)
{
    const QColor petals[4] = {QColor(255, 255, 255), QColor(255, 224, 110),
                              QColor(255, 158, 180), QColor(255, 190, 110)};
    struct Cluster {
        double x, z;
    };
    static const Cluster clusters[] = {
        {-6.9, 6.8}, {-3.3, 7.1}, {-1.4, 6.2}, {0.9, 7.05}, {7.0, 6.4}, {6.6, 4.2},
        {0.6, 4.9}, {-1.7, 3.1}, {-1.2, 0.9}, {0.5, 2.2}, {2.0, 5.6}, {6.9, -0.8},
        {-2.2, -1.2}, {0.4, -2.3}, {2.3, -6.4}, {7.0, -6.5},
    };
    for (int c = 0; c < int(sizeof(clusters) / sizeof(clusters[0])); ++c) {
        for (int i = 0; i < 4; ++i) {
            const double a = i * 1.7 + c * 0.9;
            const double dx = 0.16 * std::cos(a) * (0.6 + 0.5 * frac(c * 0.37 + i * 0.21));
            const double dz = 0.13 * std::sin(a) * (0.6 + 0.5 * frac(c * 0.53 + i * 0.17));
            drawFlowerDot(p, clusters[c].x + dx, 0.055, clusters[c].z + dz,
                          0.065 + 0.03 * frac(c * 0.31 + i * 0.47), petals[(c + i) % 4],
                          QColor(255, 205, 70));
        }
    }

    struct TuftDef {
        double x, z, s;
    };
    static const TuftDef tufts[] = {
        {-7.3, 7.3, 0.22}, {-5.2, 7.35, 0.18}, {-2.2, 7.2, 0.2}, {-0.4, 7.35, 0.17},
        {1.3, 7.25, 0.2}, {2.9, 7.35, 0.18}, {6.6, 7.3, 0.22}, {7.4, 5.7, 0.2},
        {7.35, 2.1, 0.19}, {7.3, 0.1, 0.18}, {7.35, -3.2, 0.21}, {7.2, -5.6, 0.2},
        {-7.35, 4.9, 0.2}, {-7.3, 2.0, 0.18}, {-7.3, 1.15, 0.16}, {-7.3, -1.9, 0.2},
        {-7.2, -5.7, 0.21}, {-5.6, -7.2, 0.2}, {2.7, -7.25, 0.2}, {5.2, -7.3, 0.22},
        {-1.1, 0.5, 0.17}, {1.3, 2.6, 0.17}, {-2.9, 2.1, 0.19}, {6.9, 3.3, 0.16},
    };
    for (const TuftDef &tf : tufts)
        drawTuft(p, tf.x, tf.z, tf.s);

    // Compost target pulse while any character carries a poop.
    if (m_engine) {
        bool carrying = false;
        for (int id = 0; id < 3; ++id) {
            if (m_engine->character(GameEngine::CharacterId(id)).carrying == GameEngine::CarryKind::Poop)
                carrying = true;
        }
        if (carrying) {
            const double pulse = 0.5 + 0.5 * std::sin(t * 5.0);
            const double rOut = 1.16 + 0.05 * pulse;
            drawGroundRing(p, Sahw::CompostCenter.x(), Sahw::CompostCenter.y(), 1.02, rOut, 0.02,
                           QColor(255, 214, 90, int(120 + 90 * pulse)));
            drawGroundRing(p, Sahw::CompostCenter.x(), Sahw::CompostCenter.y(), rOut + 0.05,
                           rOut + 0.10, 0.02, QColor(255, 244, 200, int(60 + 50 * pulse)));
        }
    }
}

// ===========================================================================
// Entities
// ===========================================================================

void ScenePainter::buildEntities(QVector<Entity> &out) const
{
    out.clear();
    auto add = [&](int kind, int index, double x, double z) {
        Entity e;
        e.kind = kind;
        e.index = index;
        e.x = x;
        e.z = z;
        e.depth = depthAt(x, 0.0, z);
        out.append(e);
    };

    for (int i = 0; i < m_trees.size(); ++i)
        add(KTree, i, m_trees[i].x, m_trees[i].z);
    for (int i = 0; i < m_bushes.size(); ++i)
        add(KBush, i, m_bushes[i].x, m_bushes[i].z);
    for (int i = 0; i < m_fence.size(); ++i) {
        const FencePiece &f = m_fence[i];
        if (f.justPost)
            add(KFence, i, f.postX, f.postZ);
        else
            add(KFence, i, (f.x0 + f.x1) * 0.5, (f.z0 + f.z1) * 0.5);
    }

    add(KHouse, -1, Sahw::HouseCenter.x(), Sahw::HouseCenter.y());
    add(KBarn, -1, Sahw::BarnCenter.x(), Sahw::BarnCenter.y());
    add(KGreenhouse, -1, Sahw::GreenhouseCenter.x(), Sahw::GreenhouseCenter.y());
    add(KCompost, -1, Sahw::CompostCenter.x(), Sahw::CompostCenter.y());

    add(KColumn, 0, kColX[0], kColZ);
    add(KColumn, 1, kColX[1], kColZ);

    const auto &props = Sahw::decorProps();
    for (int i = 0; i < props.size(); ++i)
        add(KDecor, i, props[i].x, props[i].z);

    if (!m_engine)
        return;

    const auto &bowl = m_engine->bowl();
    if (bowl.available)
        add(KBowl, -1, bowl.pos.x(), bowl.pos.y());

    const auto &poops = m_engine->poops();
    for (int i = 0; i < poops.size(); ++i)
        add(KPoop, i, poops[i].pos.x(), poops[i].pos.y());

    for (int id = 0; id < 3; ++id) {
        const auto &c = m_engine->character(GameEngine::CharacterId(id));
        add(KCharacter, id, c.pos.x(), c.pos.y());
    }
}

void ScenePainter::drawEntity(QPainter &p, const Entity &e, double t)
{
    switch (e.kind) {
    case KTree:
        drawTree(p, m_trees[e.index]);
        break;
    case KBush:
        drawBush(p, m_bushes[e.index]);
        break;
    case KFence:
        drawFencePiece(p, m_fence[e.index]);
        break;
    case KHouse:
        drawHouse(p, t);
        break;
    case KBarn:
        drawBarn(p, t);
        break;
    case KGreenhouse:
        drawGreenhouse(p, t);
        break;
    case KCompost:
        drawCompost(p, t);
        break;
    case KDecor:
        drawDecor(p, e.index, t);
        break;
    case KColumn:
        drawColumn(p, e.index);
        break;
    case KBowl:
        drawBowlEntity(p, t);
        break;
    case KPoop:
        drawPoopEntity(p, e.index, t);
        break;
    case KCharacter:
        drawCharacter(p, e.index, t);
        break;
    default:
        break;
    }
}

void ScenePainter::drawTree(QPainter &p, const BillboardDef &b)
{
    const QImage &img = sprite(b.sprite);
    if (img.isNull())
        return;
    drawGroundEllipse(p, b.x, b.z, b.shadowRx, b.shadowRz, 0.006, QColor(22, 46, 20, 62), 18);
    drawBillboard(p, img, b.x, 0.0, b.z, b.height);
}

void ScenePainter::drawBush(QPainter &p, const BillboardDef &b)
{
    const QImage &img = sprite(b.sprite);
    if (img.isNull())
        return;
    drawGroundEllipse(p, b.x, b.z, b.shadowRx, b.shadowRz, 0.006, QColor(22, 46, 20, 58), 18);
    drawBillboard(p, img, b.x, 0.0, b.z, b.height);
}

void ScenePainter::drawPost(QPainter &p, double x, double z, bool tall)
{
    QPointF base, top;
    if (!project({x, 0.0, z}, &base) || !project({x, tall ? 1.42 : 1.12, z}, &top))
        return;
    const double ppm = ppmAt(x, 0.0, z);
    double w = (tall ? 0.23 : 0.17) * ppm;
    w = std::max(2.5, w);
    const double hPx = base.y() - top.y();
    drawGroundEllipse(p, x, z, 0.14, 0.06, 0.008, QColor(22, 42, 20, 70), 10);
    const QRectF body(base.x() - w * 0.5, top.y(), w, hPx);
    p.setPen(pxPen(QColor(110, 98, 78, 120), 1.0));
    p.setBrush(QColor(247, 242, 230));
    p.drawRoundedRect(body, w * 0.14, w * 0.14);
    // shade on the right half
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(206, 196, 176, 150));
    p.drawRect(QRectF(base.x() + w * 0.16, top.y() + 1.0, w * 0.30, hPx - 2.0));
    // cap
    QPolygonF cap;
    cap << QPointF(base.x() - w * 0.66, top.y() + 1.0)
        << QPointF(base.x() + w * 0.66, top.y() + 1.0)
        << QPointF(base.x(), top.y() - w * 0.55);
    p.setPen(pxPen(QColor(110, 98, 78, 120), 1.0));
    p.setBrush(QColor(251, 247, 236));
    p.drawPolygon(cap);
    if (tall) {
        // A small decorative band under the cap on gate posts.
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(214, 190, 130, 210));
        p.drawRect(QRectF(base.x() - w * 0.5, top.y() + w * 0.55, w, std::max(2.0, w * 0.22)));
    }
}

void ScenePainter::drawFencePiece(QPainter &p, const FencePiece &f)
{
    if (f.justPost) {
        drawPost(p, f.postX, f.postZ, f.tallPost);
        return;
    }

    const double dx = f.x1 - f.x0;
    const double dz = f.z1 - f.z0;
    const double len = std::hypot(dx, dz);
    if (len < 0.01)
        return;
    const bool alongX = std::fabs(dx) >= std::fabs(dz);

    // Two horizontal rails behind the pickets.
    for (double ry : {0.33, 0.77}) {
        line3(p, {f.x0, ry, f.z0}, {f.x1, ry, f.z1}, pxPen(QColor(202, 193, 174), 4.5));
        line3(p, {f.x0, ry + 0.012, f.z0}, {f.x1, ry + 0.012, f.z1}, pxPen(QColor(246, 241, 230), 1.6));
    }

    // Weathered ground line under the fence.
    line3(p, {f.x0, 0.012, f.z0}, {f.x1, 0.012, f.z1}, pxPen(QColor(30, 60, 28, 55), 2.4));

    const int n = std::max(2, int(std::lround(len / 0.33)));
    for (int i = 0; i < n; ++i) {
        const double s = (double(i) + 0.5) / n;
        const double cx = f.x0 + dx * s;
        const double cz = f.z0 + dz * s;
        const double half = 0.052;
        const double tall = 0.98 + 0.03 * std::sin(i * 1.9 + cx * 0.7);
        const double tip = tall + 0.11;
        QVector<Vec3> pts;
        if (alongX) {
            pts = {{cx - half, 0.07, cz}, {cx + half, 0.07, cz}, {cx + half, tall, cz},
                   {cx, tip, cz}, {cx - half, tall, cz}};
        } else {
            pts = {{cx, 0.07, cz - half}, {cx, 0.07, cz + half}, {cx, tall, cz + half},
                   {cx, tip, cz + half}, {cx, tall, cz - half}};
        }
        const bool alt = ((i + int(std::floor(f.x0 * 3.0 + f.z0 * 5.0))) % 3) == 0;
        fill3(p, pts, alt ? QColor(241, 235, 222) : QColor(250, 246, 236),
              QColor(108, 96, 76, 105), 1.05);
        if (alongX) {
            line3(p, {cx + half * 0.55, 0.10, cz}, {cx + half * 0.55, tall - 0.04, cz},
                  pxPen(QColor(120, 108, 88, 55), 1.0));
        } else {
            line3(p, {cx, 0.10, cz + half * 0.55}, {cx, tall - 0.04, cz + half * 0.55},
                  pxPen(QColor(120, 108, 88, 55), 1.0));
        }
    }

    if (f.postStart)
        drawPost(p, f.x0, f.z0, f.gatePostStart);
    if (f.postEnd)
        drawPost(p, f.x1, f.z1, f.gatePostEnd);
}

// ---------------------------------------------------------------------------
// House
// ---------------------------------------------------------------------------

void ScenePainter::drawHouse(QPainter &p, double t)
{
    Q_UNUSED(t);
    const double x0 = Sahw::HouseX0, x1 = Sahw::HouseX1;
    const double zf = Sahw::HouseZFront, zb = Sahw::HouseZBack;
    const double baseTop = Sahw::HouseBaseTop, eave = Sahw::HouseEaveY, ridge = Sahw::HouseRidgeY;
    const double zc = (zf + zb) * 0.5;
    const double ox = 0.42, oz = 0.45;
    const double rx0 = x0 - ox, rx1 = x1 + ox;
    const double eaveY = eave - 0.10;
    const double eaveZ = zf + oz;
    const double backEaveZ = zb - oz;
    const double zt = zf + 0.02;

    drawGroundEllipse(p, (x0 + x1) * 0.5, zf - 0.55, (x1 - x0) * 0.56, 1.12, 0.004,
                      QColor(18, 42, 20, 58), 28);

    // Foundation.
    drawBox(p, x0, x1, 0.0, baseTop, zb, zf, QColor(124, 120, 114), QColor(142, 137, 130),
            QColor(110, 106, 100), 42);
    for (int row = 0; row < 2; ++row) {
        const double yy = 0.07 + row * 0.19;
        line3(p, {x0, yy, zf + 0.002}, {x1, yy, zf + 0.002}, pxPen(QColor(68, 64, 60, 95), 1.0));
        for (int k = 0; k < 11; ++k) {
            const double xx = x0 + 0.2 + k * 0.52 + (row % 2 ? 0.26 : 0.0);
            if (xx > x1 - 0.06)
                continue;
            line3(p, {xx, yy, zf + 0.002}, {xx, row == 0 ? 0.20 : baseTop - 0.01, zf + 0.002},
                  pxPen(QColor(68, 64, 60, 80), 1.0));
        }
    }

    // Left side wall (visible from the camera at x = -1.05).
    {
        QLinearGradient g(projectUnchecked(x0, eave, zc), projectUnchecked(x0, baseTop, zc));
        g.setColorAt(0.0, QColor(216, 196, 148));
        g.setColorAt(1.0, QColor(199, 177, 128));
        fill3(p, {{x0, baseTop, zb}, {x0, baseTop, zf}, {x0, eave, zf}, {x0, eave, zb}}, g,
              QColor(96, 76, 46, 90), 1.2);
        for (double yy = baseTop + 0.2; yy < eave - 0.05; yy += 0.2)
            line3(p, {x0, yy, zb}, {x0, yy, zf}, pxPen(QColor(120, 95, 55, 75), 1.0));
    }

    // Front wall.
    {
        QLinearGradient g(projectUnchecked(x0, eave, zf), projectUnchecked(x0, baseTop, zf));
        g.setColorAt(0.0, QColor(248, 233, 196));
        g.setColorAt(1.0, QColor(230, 209, 162));
        fill3(p, {{x0, baseTop, zf}, {x1, baseTop, zf}, {x1, eave, zf}, {x0, eave, zf}}, g,
              QColor(96, 76, 46, 90), 1.2);
        for (double yy = baseTop + 0.2; yy < eave - 0.1; yy += 0.2)
            line3(p, {x0, yy, zf}, {x1, yy, zf}, pxPen(QColor(120, 95, 55, 70), 1.0));
    }

    // White corner boards and frieze.
    fill3(p, {{x0, baseTop, zt}, {x0 + 0.12, baseTop, zt}, {x0 + 0.12, eave - 0.13, zt}, {x0, eave - 0.13, zt}},
          QColor(250, 244, 230), QColor(120, 98, 66, 90), 1.0);
    fill3(p, {{x1 - 0.12, baseTop, zt}, {x1, baseTop, zt}, {x1, eave - 0.13, zt}, {x1 - 0.12, eave - 0.13, zt}},
          QColor(250, 244, 230), QColor(120, 98, 66, 90), 1.0);
    fill3(p, {{x0, eave - 0.14, zt}, {x1, eave - 0.14, zt}, {x1, eave, zt}, {x0, eave, zt}},
          QColor(250, 244, 230), QColor(120, 98, 66, 90), 1.0);

    // Left gable triangle with a round louvred attic vent.
    fill3(p, {{x0, eave, zf}, {x0, eave, zb}, {x0, ridge, zc}}, QColor(207, 187, 141),
          QColor(96, 76, 46, 90), 1.2);
    {
        QPolygonF vent;
        for (int k = 0; k < 20; ++k) {
            const double a = 2.0 * kPi * k / 20.0;
            QPointF s;
            if (project({x0 + 0.012, eave + 0.82 + 0.30 * std::sin(a), zc + 0.30 * std::cos(a)}, &s))
                vent << s;
        }
        p.setPen(pxPen(QColor(110, 84, 50, 190), 2.0));
        p.setBrush(QColor(247, 238, 214));
        p.drawPolygon(vent);
        for (double yy : {-0.11, 0.02, 0.15}) {
            line3(p, {x0 + 0.014, eave + 0.82 + yy, zc - 0.21}, {x0 + 0.014, eave + 0.82 + yy, zc + 0.21},
                  pxPen(QColor(140, 112, 74, 175), 1.6));
        }
    }

    // Front roof slope.
    {
        QLinearGradient g(projectUnchecked(rx0, eaveY, eaveZ), projectUnchecked(rx0, ridge, zc));
        g.setColorAt(0.0, QColor(164, 98, 74));
        g.setColorAt(0.45, QColor(144, 82, 61));
        g.setColorAt(1.0, QColor(126, 67, 51));
        fill3(p, {{rx0, eaveY, eaveZ}, {rx1, eaveY, eaveZ}, {rx1, ridge, zc}, {rx0, ridge, zc}}, g,
              QColor(60, 32, 22, 110), 1.3);
    }
    auto roofPoint = [&](double xx, double tt) -> Vec3 {
        return {xx, eaveY + (ridge - eaveY) * tt, eaveZ + (zc - eaveZ) * tt};
    };
    for (int k = 1; k < 8; ++k) {
        const double tt = k / 8.0;
        line3(p, roofPoint(rx0, tt), roofPoint(rx1, tt), pxPen(QColor(48, 24, 16, 95), 1.1));
    }
    for (int k = 0; k < 8; ++k) {
        const double t0 = k / 8.0 + 0.014;
        const double t1 = (k + 1) / 8.0 - 0.014;
        const double start = rx0 + 0.18 + ((k % 2) ? 0.33 : 0.0);
        for (double xx = start; xx < rx1 - 0.1; xx += 0.66)
            line3(p, roofPoint(xx, t0), roofPoint(xx, t1), pxPen(QColor(48, 24, 16, 62), 1.0));
    }

    // Eave shadow on the wall and cream barge boards.
    line3(p, {x0 + 0.02, eave - 0.035, zt + 0.003}, {x1 - 0.02, eave - 0.035, zt + 0.003},
          pxPen(QColor(60, 38, 22, 100), 4.0));
    const Vec3 lf0{rx0, eaveY, eaveZ}, lf1{rx0, ridge, zc}, lb1{rx0, eaveY, backEaveZ};
    line3(p, {rx0, eaveY + 0.06, eaveZ}, {rx0, ridge + 0.05, zc}, pxPen(QColor(60, 36, 22, 110), 7.0));
    line3(p, lf0, lf1, pxPen(QColor(245, 236, 218), 4.6));
    line3(p, lf1, lb1, pxPen(QColor(245, 236, 218), 4.6));
    line3(p, {rx0, eaveY - 0.045, eaveZ}, {rx1, eaveY - 0.045, eaveZ}, pxPen(QColor(60, 36, 22, 110), 6.5));
    line3(p, {rx0, eaveY - 0.01, eaveZ}, {rx1, eaveY - 0.01, eaveZ}, pxPen(QColor(245, 236, 218), 4.0));
    line3(p, {rx0 - 0.02, ridge + 0.035, zc}, {rx1 + 0.02, ridge + 0.035, zc},
          pxPen(QColor(88, 44, 32), 5.0));

    // Brick chimney rising above the roof.
    {
        const double chx0 = 5.95, chx1 = 6.45, chz0 = -2.65, chz1 = -2.15;
        const double chy0 = 4.72, chy1 = 5.55;
        drawBox(p, chx0, chx1, chy0, chy1, chz0, chz1, QColor(150, 70, 54), QColor(180, 86, 66),
                QColor(142, 62, 48), 45);
        for (double yy = chy0 + 0.13; yy < chy1 - 0.02; yy += 0.17)
            line3(p, {chx0 + 0.01, yy, chz1 + 0.002}, {chx1 - 0.01, yy, chz1 + 0.002},
                  pxPen(QColor(74, 30, 22, 95), 1.0));
        for (int r = 0; r < 4; ++r) {
            for (int k = 0; k < 2; ++k) {
                const double xx = chx0 + (k == 0 ? 0.16 : 0.40) + ((r % 2) ? 0.08 : 0.0);
                const double y0 = chy0 + 0.13 + r * 0.17;
                if (y0 + 0.17 > chy1)
                    continue;
                line3(p, {xx, y0, chz1 + 0.002}, {xx, y0 + 0.17, chz1 + 0.002},
                      pxPen(QColor(74, 30, 22, 80), 1.0));
            }
        }
        drawBox(p, chx0 - 0.07, chx1 + 0.07, chy1, chy1 + 0.14, chz0 - 0.07, chz1 + 0.07,
                QColor(98, 94, 92), QColor(118, 112, 108), QColor(84, 80, 78), 50);
        drawBox(p, chx0 + 0.14, chx1 - 0.14, chy1 + 0.14, chy1 + 0.28, chz0 + 0.13, chz1 - 0.13,
                QColor(74, 68, 66), QColor(92, 86, 84), QColor(64, 58, 56), 45);
    }

    // Opening trim: exactly two windows and one door.
    drawWindow(p, Sahw::HouseWindowLeftX, 1.30, 0.98, 1.06);
    drawWindow(p, Sahw::HouseWindowRightX, 1.30, 0.98, 1.06);
    drawDoor(p);

    // Small wall lantern right of the door.
    {
        const double lx = 5.36, ly = 1.98, lz = zf + 0.04;
        QPointF s;
        if (project({lx, ly, lz}, &s)) {
            const double ppm = ppmAt(lx, ly, lz);
            QRadialGradient gg(s, 0.55 * ppm);
            gg.setColorAt(0.0, QColor(255, 226, 140, 150));
            gg.setColorAt(1.0, QColor(255, 226, 140, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(gg);
            p.drawEllipse(s, 0.55 * ppm, 0.55 * ppm);
        }
        fill3(p, {{lx - 0.07, ly - 0.14, lz}, {lx + 0.07, ly - 0.14, lz}, {lx + 0.07, ly + 0.12, lz}, {lx - 0.07, ly + 0.12, lz}},
              QColor(255, 232, 158), QColor(70, 52, 34, 200), 1.6);
        line3(p, {lx, ly + 0.12, lz}, {lx, ly + 0.19, lz}, pxPen(QColor(60, 50, 40), 2.0));
        line3(p, {lx - 0.11, ly + 0.17, lz}, {lx + 0.11, ly + 0.17, lz}, pxPen(QColor(60, 50, 40), 2.6));
    }

    drawPorchCanopy(p);
}

void ScenePainter::drawWindow(QPainter &p, double cx, double bottomY, double width, double height)
{
    const double z = Sahw::HouseZFront + 0.02;
    const double hw = width * 0.5;
    const double top = bottomY + height;

    // Green shutters.
    for (int side = -1; side <= 1; side += 2) {
        const double sx0 = side < 0 ? cx - hw - 0.07 - 0.33 : cx + hw + 0.07;
        const double sx1 = sx0 + 0.33;
        fill3(p, {{sx0, bottomY - 0.02, z}, {sx1, bottomY - 0.02, z}, {sx1, top + 0.02, z}, {sx0, top + 0.02, z}},
              QColor(64, 106, 88), QColor(40, 70, 58, 220), 1.4);
        fill3(p, {{sx0 + 0.04, bottomY + 0.03, z + 0.002}, {sx1 - 0.04, bottomY + 0.03, z + 0.002},
                  {sx1 - 0.04, top - 0.03, z + 0.002}, {sx0 + 0.04, top - 0.03, z + 0.002}},
              QColor(78, 124, 104), QColor(46, 78, 64, 180), 1.0);
        for (double yy = bottomY + 0.11; yy < top - 0.06; yy += 0.085)
            line3(p, {sx0 + 0.06, yy, z + 0.004}, {sx1 - 0.06, yy, z + 0.004},
                  pxPen(QColor(30, 56, 46, 110), 1.1));
    }

    // White frame.
    fill3(p, {{cx - hw, bottomY, z}, {cx + hw, bottomY, z}, {cx + hw, top, z}, {cx - hw, top, z}},
          QColor(251, 247, 236), QColor(104, 82, 54, 180), 1.5);

    // Glass.
    const double inset = 0.08;
    const double gx0 = cx - hw + inset, gx1 = cx + hw - inset;
    const double gy0 = bottomY + inset, gy1 = top - inset;
    {
        QLinearGradient g(projectUnchecked(cx, gy1, z), projectUnchecked(cx, gy0, z));
        g.setColorAt(0.0, QColor(170, 215, 238));
        g.setColorAt(0.55, QColor(116, 174, 216));
        g.setColorAt(1.0, QColor(82, 138, 190));
        fill3(p, {{gx0, gy0, z + 0.002}, {gx1, gy0, z + 0.002}, {gx1, gy1, z + 0.002}, {gx0, gy1, z + 0.002}},
              g, QColor(70, 100, 130, 140), 1.1);
        const QPolygonF glassPoly = projectPoly({{gx0, gy0, z + 0.003}, {gx1, gy0, z + 0.003},
                                                 {gx1, gy1, z + 0.003}, {gx0, gy1, z + 0.003}});
        if (glassPoly.size() == 4) {
            QPainterPath cp;
            cp.addPolygon(glassPoly);
            cp.closeSubpath();
            p.save();
            p.setClipPath(cp, Qt::IntersectClip);
            const double xa = gx0 + (gx1 - gx0) * 0.12, xb = gx0 + (gx1 - gx0) * 0.42;
            fill3(p, {{xa, gy0, z + 0.004}, {xb, gy0, z + 0.004}, {xb - 0.22, gy1, z + 0.004}, {xa - 0.22, gy1, z + 0.004}},
                  QColor(255, 255, 255, 72));
            fill3(p, {{xa + 0.26, gy0, z + 0.004}, {xa + 0.34, gy0, z + 0.004}, {xa - 0.02, gy1, z + 0.004}, {xa - 0.10, gy1, z + 0.004}},
                  QColor(255, 255, 255, 50));
            p.restore();
        }
    }

    // Muntins (2x2 panes).
    const double bar = 0.045;
    fill3(p, {{cx - bar * 0.5, gy0, z + 0.006}, {cx + bar * 0.5, gy0, z + 0.006},
              {cx + bar * 0.5, gy1, z + 0.006}, {cx - bar * 0.5, gy1, z + 0.006}},
          QColor(250, 246, 236), QColor(110, 88, 60, 120), 1.0);
    const double midY = (gy0 + gy1) * 0.5;
    fill3(p, {{gx0, midY - bar * 0.5, z + 0.007}, {gx1, midY - bar * 0.5, z + 0.007},
              {gx1, midY + bar * 0.5, z + 0.007}, {gx0, midY + bar * 0.5, z + 0.007}},
          QColor(250, 246, 236), QColor(110, 88, 60, 120), 1.0);

    // Sill.
    fill3(p, {{cx - hw - 0.13, bottomY - 0.075, z + 0.01}, {cx + hw + 0.13, bottomY - 0.075, z + 0.01},
              {cx + hw + 0.13, bottomY + 0.01, z + 0.01}, {cx - hw - 0.13, bottomY + 0.01, z + 0.01}},
          QColor(244, 237, 222), QColor(104, 82, 54, 170), 1.2);

    // Flower box under the window.
    const double bx0 = cx - hw - 0.02, bx1 = cx + hw + 0.02;
    const double by0 = bottomY - 0.28, by1 = bottomY - 0.075;
    fill3(p, {{bx0, by0, z + 0.03}, {bx1, by0, z + 0.03}, {bx1, by1, z + 0.03}, {bx0, by1, z + 0.03}},
          QColor(154, 106, 60), QColor(92, 60, 32, 220), 1.4);
    line3(p, {bx0 + 0.02, (by0 + by1) * 0.5, z + 0.032}, {bx1 - 0.02, (by0 + by1) * 0.5, z + 0.032},
          pxPen(QColor(88, 56, 28, 150), 1.2));

    const QColor petals[4] = {QColor(255, 92, 92), QColor(255, 150, 170), QColor(255, 214, 90), QColor(255, 255, 255)};
    for (int k = 0; k < 7; ++k) {
        const double fx = bx0 + 0.09 + k * (bx1 - bx0 - 0.18) / 6.0;
        QPointF s;
        if (project({fx, by1 + 0.03, z + 0.06}, &s)) {
            const double r = std::clamp(0.085 * ppmAt(fx, by1, z + 0.06), 2.0, 20.0);
            p.setPen(Qt::NoPen);
            p.setBrush(k % 2 ? QColor(66, 142, 68) : QColor(84, 160, 78));
            p.drawEllipse(QPointF(s.x() - r * 0.35, s.y() - r * 0.15), r, r * 0.72);
            p.drawEllipse(QPointF(s.x() + r * 0.45, s.y() - r * 0.05), r * 0.9, r * 0.65);
        }
        drawFlowerDot(p, fx + 0.035 * std::sin(k * 2.1), by1 + 0.10 + 0.045 * frac(k * 0.37), z + 0.075,
                      0.095 + 0.02 * frac(k * 0.61), petals[(k * 3 + int(cx * 10)) % 4],
                      QColor(255, 222, 96));
    }
}

void ScenePainter::drawDoor(QPainter &p)
{
    const double cx = Sahw::HouseDoorX;
    const double z = Sahw::HouseZFront + 0.02;
    const double bottom = Sahw::HouseBaseTop, top = 2.52;
    const double w = 0.98, hw = w * 0.5;

    // White frame.
    fill3(p, {{cx - hw - 0.10, bottom, z}, {cx + hw + 0.10, bottom, z}, {cx + hw + 0.10, top + 0.10, z}, {cx - hw - 0.10, top + 0.10, z}},
          QColor(250, 245, 232), QColor(104, 82, 54, 190), 1.5);

    // Wooden leaf.
    QLinearGradient g(projectUnchecked(cx, top, z + 0.004), projectUnchecked(cx, bottom, z + 0.004));
    g.setColorAt(0.0, QColor(156, 100, 52));
    g.setColorAt(1.0, QColor(122, 76, 38));
    fill3(p, {{cx - hw, bottom, z + 0.004}, {cx + hw, bottom, z + 0.004}, {cx + hw, top, z + 0.004}, {cx - hw, top, z + 0.004}},
          g, QColor(62, 36, 16, 230), 1.5);

    const double pad = 0.11, gap = 0.075;
    const double colW = (w - 2.0 * pad - gap) * 0.5;
    const double colX[2] = {cx - hw + pad, cx - hw + pad + colW + gap};
    const double zz = z + 0.006;
    const double zz2 = z + 0.007;

    for (int c = 0; c < 2; ++c) {
        const double xa = colX[c], xb = colX[c] + colW;
        // Two recessed wooden panels.
        const double rows[2][2] = {{bottom + 0.14, bottom + 0.72}, {bottom + 0.82, bottom + 1.60}};
        for (int r = 0; r < 2; ++r) {
            fill3(p, {{xa, rows[r][0], zz}, {xb, rows[r][0], zz}, {xb, rows[r][1], zz}, {xa, rows[r][1], zz}},
                  QColor(134, 84, 42), QColor(60, 34, 14, 210), 1.5);
            fill3(p, {{xa + 0.022, rows[r][0] + 0.022, zz2}, {xb - 0.022, rows[r][0] + 0.022, zz2},
                      {xb - 0.022, rows[r][1] - 0.022, zz2}, {xa + 0.022, rows[r][1] - 0.022, zz2}},
                  QColor(150, 98, 50), QColor(255, 220, 170, 45), 1.0);
        }
        // Glazed top lights.
        const double gy0 = bottom + 1.70, gy1 = top - 0.14;
        QLinearGradient gg(projectUnchecked(cx, gy1, zz), projectUnchecked(cx, gy0, zz));
        gg.setColorAt(0.0, QColor(170, 214, 238));
        gg.setColorAt(1.0, QColor(102, 158, 204));
        fill3(p, {{xa, gy0, zz}, {xb, gy0, zz}, {xb, gy1, zz}, {xa, gy1, zz}}, gg,
              QColor(250, 245, 232), 2.4);
    }

    // Brass kick plate.
    fill3(p, {{cx - hw + 0.03, bottom + 0.01, zz}, {cx + hw - 0.03, bottom + 0.01, zz},
              {cx + hw - 0.03, bottom + 0.11, zz}, {cx - hw + 0.03, bottom + 0.11, zz}},
          QColor(196, 154, 84, 190), QColor(110, 80, 30, 150), 1.0);

    // Knob.
    {
        const double kx = cx + hw - 0.115, ky = bottom + 1.02, kz = z + 0.016;
        QPointF s;
        if (project({kx, ky, kz}, &s)) {
            const double r = std::max(2.6, 0.048 * ppmAt(kx, ky, kz));
            p.setPen(pxPen(QColor(112, 78, 24), 1.4));
            p.setBrush(QColor(228, 178, 78));
            p.drawEllipse(s, r, r);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 240, 200, 190));
            p.drawEllipse(QPointF(s.x() - r * 0.3, s.y() - r * 0.3), r * 0.30, r * 0.30);
        }
    }
}

void ScenePainter::drawPorchCanopy(QPainter &p)
{
    const double xc = Sahw::HouseDoorX;
    const double ax = 3.15, bx = 5.85, ay = 2.52, ry = 2.90;
    const double fz = 1.12, bz = -0.15;

    // Left roof slope (camera sits left of the house).
    {
        QLinearGradient g(projectUnchecked(ax, ay, fz), projectUnchecked(xc, ry, fz));
        g.setColorAt(0.0, QColor(164, 98, 74));
        g.setColorAt(1.0, QColor(130, 70, 53));
        fill3(p, {{ax, ay, fz}, {xc, ry, fz}, {xc, ry, bz}, {ax, ay, bz}}, g, QColor(60, 32, 22, 110), 1.2);
    }
    for (int k = 1; k < 4; ++k) {
        const double tt = k / 4.0;
        line3(p, {ax + (xc - ax) * tt, ay + (ry - ay) * tt, bz + 0.03},
              {ax + (xc - ax) * tt, ay + (ry - ay) * tt, fz - 0.03}, pxPen(QColor(48, 24, 16, 85), 1.0));
    }

    // Front gable.
    fill3(p, {{ax, ay, fz}, {bx, ay, fz}, {xc, ry, fz}}, QColor(244, 232, 204), QColor(100, 78, 48, 140), 1.2);
    {
        QPointF s;
        if (project({xc, ay + 0.17, fz + 0.004}, &s)) {
            const double r = std::max(2.0, 0.095 * ppmAt(xc, ay + 0.17, fz));
            p.setPen(pxPen(QColor(96, 62, 40, 200), 1.4));
            p.setBrush(QColor(126, 76, 54));
            p.drawEllipse(s, r, r);
        }
    }

    // Trim: rake boards and fascia.
    line3(p, {ax, ay + 0.04, fz + 0.004}, {xc, ry + 0.04, fz + 0.004}, pxPen(QColor(60, 36, 22, 110), 6.5));
    line3(p, {ax, ay, fz + 0.004}, {xc, ry, fz + 0.004}, pxPen(QColor(245, 236, 218), 4.2));
    line3(p, {xc, ry, fz + 0.004}, {bx, ay, fz + 0.004}, pxPen(QColor(245, 236, 218), 4.2));
    line3(p, {ax - 0.05, ay - 0.03, fz + 0.004}, {bx + 0.05, ay - 0.03, fz + 0.004}, pxPen(QColor(245, 236, 218), 4.4));
    line3(p, {ax - 0.05, ay - 0.065, fz + 0.004}, {bx + 0.05, ay - 0.065, fz + 0.004}, pxPen(QColor(60, 36, 22, 90), 2.0));
    // Ridge line.
    line3(p, {xc, ry + 0.03, bz}, {xc, ry + 0.03, fz}, pxPen(QColor(90, 46, 34), 4.0));
}

void ScenePainter::drawColumn(QPainter &p, int index)
{
    const double x = kColX[index];
    const double z = kColZ;
    const double y0 = kPorchTop;
    // Plinth, shaft and capital.
    drawBox(p, x - 0.105, x + 0.105, y0, y0 + 0.16, z - 0.105, z + 0.105,
            QColor(246, 240, 226), QColor(238, 231, 214), QColor(206, 197, 178), 60);
    drawBox(p, x - 0.068, x + 0.068, y0 + 0.16, 2.36, z - 0.068, z + 0.068,
            QColor(250, 245, 234), QColor(248, 242, 230), QColor(216, 208, 190), 60);
    drawBox(p, x - 0.115, x + 0.115, 2.36, 2.52, z - 0.115, z + 0.115,
            QColor(250, 245, 234), QColor(236, 229, 212), QColor(204, 195, 176), 60);
    // Subtle vertical flute shadow on the shaft.
    line3(p, {x + 0.03, y0 + 0.22, z + 0.07}, {x + 0.03, 2.32, z + 0.07}, pxPen(QColor(150, 138, 112, 90), 1.6));
}

// ---------------------------------------------------------------------------
// Barn
// ---------------------------------------------------------------------------

void ScenePainter::drawBarn(QPainter &p, double t)
{
    Q_UNUSED(t);
    const double x0 = Sahw::BarnRect.x0, x1 = Sahw::BarnRect.x1;
    const double zb = Sahw::BarnRect.z0, zf = Sahw::BarnRect.z1;
    const double eave = 2.95, peak = 4.05, xc = (x0 + x1) * 0.5;
    const double zpid = zf + 0.018;

    drawGroundEllipse(p, xc, zf - 0.35, 2.3, 0.95, 0.004, QColor(20, 36, 20, 62), 26);

    // Right side wall (the camera sits at x = -1.05, right of the barn).
    {
        QLinearGradient g(projectUnchecked(x1, eave, zf), projectUnchecked(x1, 0, zf));
        g.setColorAt(0.0, QColor(152, 55, 43));
        g.setColorAt(1.0, QColor(124, 41, 33));
        fill3(p, {{x1, 0, zb}, {x1, 0, zf}, {x1, eave, zf}, {x1, eave, zb}}, g, QColor(78, 24, 18, 110), 1.2);
        for (double z = zb + 0.3; z < zf - 0.05; z += 0.3)
            line3(p, {x1 + 0.003, 0.06, z}, {x1 + 0.003, eave - 0.06, z}, pxPen(QColor(70, 20, 16, 80), 1.0));
    }

    // Front wall and gable.
    {
        QLinearGradient g(projectUnchecked(xc, eave, zf), projectUnchecked(xc, 0, zf));
        g.setColorAt(0.0, QColor(190, 70, 54));
        g.setColorAt(1.0, QColor(158, 52, 40));
        fill3(p, {{x0, 0, zf}, {x1, 0, zf}, {x1, eave, zf}, {x0, eave, zf}}, g, QColor(78, 24, 18, 110), 1.2);
        for (double x = x0 + 0.3; x < x1 - 0.05; x += 0.3)
            line3(p, {x, 0.05, zf + 0.003}, {x, eave - 0.05, zf + 0.003}, pxPen(QColor(82, 24, 18, 65), 1.0));
        fill3(p, {{x0, eave, zf}, {x1, eave, zf}, {xc, peak, zf}}, QColor(178, 63, 49), QColor(78, 24, 18, 110), 1.2);
        for (double x = x0 + 0.3; x < x1 - 0.05; x += 0.3) {
            const double gy = eave + std::max(0.0, 1.02 * (1.0 - std::fabs(x - xc) / 1.9));
            if (gy > eave + 0.04)
                line3(p, {x, eave, zf + 0.003}, {x, gy, zf + 0.003}, pxPen(QColor(82, 24, 18, 55), 1.0));
        }
    }

    // White trim: corner boards, eave band and gable rake boards.
    fill3(p, {{x0, 0, zf + 0.012}, {x0 + 0.14, 0, zf + 0.012}, {x0 + 0.14, eave, zf + 0.012}, {x0, eave, zf + 0.012}},
          QColor(246, 239, 224), QColor(100, 70, 54, 150), 1.0);
    fill3(p, {{x1 - 0.14, 0, zf + 0.012}, {x1, 0, zf + 0.012}, {x1, eave, zf + 0.012}, {x1 - 0.14, eave, zf + 0.012}},
          QColor(246, 239, 224), QColor(100, 70, 54, 150), 1.0);
    fill3(p, {{x0, eave - 0.13, zf + 0.013}, {x1, eave - 0.13, zf + 0.013}, {x1, eave + 0.01, zf + 0.013}, {x0, eave + 0.01, zf + 0.013}},
          QColor(246, 239, 224), QColor(100, 70, 54, 150), 1.0);
    line3(p, {x0, eave + 0.03, zf + 0.016}, {xc, peak + 0.03, zf + 0.016}, pxPen(QColor(72, 34, 24, 120), 7.0));
    line3(p, {x0, eave, zf + 0.016}, {xc, peak, zf + 0.016}, pxPen(QColor(247, 240, 226), 5.0));
    line3(p, {xc, peak, zf + 0.016}, {x1, eave, zf + 0.016}, pxPen(QColor(247, 240, 226), 5.0));
    line3(p, {x1, eave, zf + 0.016}, {x1 - 0.14, eave - 0.14, zf + 0.016}, pxPen(QColor(247, 240, 226), 4.0));
    line3(p, {x0, eave, zf + 0.016}, {x0 + 0.14, eave - 0.14, zf + 0.016}, pxPen(QColor(247, 240, 226), 4.0));

    // Big double doors with X bracing.
    const double dhw = 1.02, dTop = 2.14;
    fill3(p, {{xc - dhw - 0.12, 0, zpid}, {xc + dhw + 0.12, 0, zpid}, {xc + dhw + 0.12, dTop + 0.13, zpid}, {xc - dhw - 0.12, dTop + 0.13, zpid}},
          QColor(246, 239, 224), QColor(96, 48, 36, 210), 1.5);
    for (int side = -1; side <= 1; side += 2) {
        const double la = side < 0 ? xc - dhw : xc;
        const double lb = side < 0 ? xc : xc + dhw;
        fill3(p, {{la, 0, zpid + 0.003}, {lb, 0, zpid + 0.003}, {lb, dTop, zpid + 0.003}, {la, dTop, zpid + 0.003}},
              QColor(170, 62, 47), QColor(70, 24, 18, 220), 1.5);
        for (int k = 1; k <= 3; ++k) {
            const double xx = la + (lb - la) * k / 4.0;
            line3(p, {xx, 0.06, zpid + 0.005}, {xx, dTop - 0.05, zpid + 0.005}, pxPen(QColor(84, 26, 18, 85), 1.1));
        }
        const double ix0 = la + 0.11, ix1 = lb - 0.11, iy0 = 0.12, iy1 = dTop - 0.12;
        const QPen brace = pxPen(QColor(247, 240, 226), 4.4);
        line3(p, {ix0, iy0, zpid + 0.006}, {ix0, iy1, zpid + 0.006}, brace);
        line3(p, {ix1, iy0, zpid + 0.006}, {ix1, iy1, zpid + 0.006}, brace);
        line3(p, {ix0, iy0, zpid + 0.006}, {ix1, iy0, zpid + 0.006}, brace);
        line3(p, {ix0, iy1, zpid + 0.006}, {ix1, iy1, zpid + 0.006}, brace);
        line3(p, {ix0, iy0, zpid + 0.007}, {ix1, iy1, zpid + 0.007}, brace);
        line3(p, {ix0, iy1, zpid + 0.008}, {ix1, iy0, zpid + 0.008}, brace);
        const double hx = side < 0 ? la + 0.02 : lb - 0.10;
        for (double hy : {0.35, 1.07, 1.8}) {
            fill3(p, {{hx, hy, zpid + 0.009}, {hx + 0.08, hy, zpid + 0.009}, {hx + 0.08, hy + 0.09, zpid + 0.009}, {hx, hy + 0.09, zpid + 0.009}},
                  QColor(54, 50, 50), QColor(24, 22, 22, 200), 1.0);
        }
        const double kx = side < 0 ? lb - 0.13 : la + 0.13;
        fill3(p, {{kx - 0.035, 0.95, zpid + 0.01}, {kx + 0.035, 0.95, zpid + 0.01}, {kx + 0.035, 1.18, zpid + 0.01}, {kx - 0.035, 1.18, zpid + 0.01}},
              QColor(62, 56, 52), QColor(25, 22, 20, 200), 1.0);
    }
    line3(p, {xc, 0.02, zpid + 0.011}, {xc, dTop - 0.01, zpid + 0.011}, pxPen(QColor(248, 242, 230), 3.2));

    // Hayloft.
    {
        const double hx0 = xc - 0.42, hx1 = xc + 0.42, hy0 = 2.5, hy1 = 3.18;
        const double zh = zpid + 0.002;
        fill3(p, {{hx0, hy0, zh}, {hx1, hy0, zh}, {hx1, hy1, zh}, {hx0, hy1, zh}}, QColor(48, 28, 18), QColor(247, 240, 226), 3.0);
        fill3(p, {{hx0 + 0.05, hy0 + 0.02, zh + 0.002}, {hx1 - 0.05, hy0 + 0.02, zh + 0.002}, {hx1 - 0.17, hy0 + 0.17, zh + 0.002}, {hx0 + 0.12, hy0 + 0.22, zh + 0.002}},
              QColor(226, 182, 74), QColor(150, 110, 36, 160), 1.0);
        for (int k = 0; k < 5; ++k) {
            const double hx = hx0 + 0.13 + k * 0.15;
            line3(p, {hx, hy0 + 0.07, zh + 0.004}, {hx + 0.05, hy0 + 0.24 + 0.03 * (k % 2), zh + 0.004},
                  pxPen(QColor(246, 212, 106), 1.5));
        }
        line3(p, {xc, hy0 + 0.02, zh + 0.006}, {xc, hy1 - 0.02, zh + 0.006}, pxPen(QColor(247, 240, 226), 2.4));
    }

    // Pulley beam, rope and hook.
    line3(p, {xc, 3.40, zf + 0.025}, {xc, 3.54, zf + 0.62}, pxPen(QColor(247, 240, 226), 5.5));
    line3(p, {xc, 3.34, zf + 0.025}, {xc, 3.48, zf + 0.62}, pxPen(QColor(64, 34, 24, 90), 2.2));
    line3(p, {xc, 3.48, zf + 0.58}, {xc, 2.82, zf + 0.58}, pxPen(QColor(196, 172, 124), 1.8));
    line3(p, {xc, 2.82, zf + 0.58}, {xc - 0.06, 2.74, zf + 0.58}, pxPen(QColor(70, 66, 64), 2.2));
    line3(p, {xc - 0.06, 2.74, zf + 0.58}, {xc + 0.02, 2.69, zf + 0.58}, pxPen(QColor(70, 66, 64), 2.2));

    // Roof (right slope visible from the camera).
    const double rxR = x1 + 0.24, rxL = x0 - 0.24, reY = 2.86;
    const double rzF = zf + 0.24, rzB = zb - 0.24;
    {
        QLinearGradient g(projectUnchecked(xc, peak + 0.02, rzF), projectUnchecked(rxR, reY, rzF));
        g.setColorAt(0.0, QColor(116, 64, 48));
        g.setColorAt(1.0, QColor(148, 84, 64));
        fill3(p, {{xc, peak + 0.02, rzF}, {rxR, reY, rzF}, {rxR, reY, rzB}, {xc, peak + 0.02, rzB}}, g,
              QColor(52, 28, 20, 120), 1.3);
    }
    for (int k = 1; k < 6; ++k) {
        const double tt = k / 6.0;
        const double xx = xc + (rxR - xc) * tt;
        const double yy = peak + 0.02 + (reY - peak - 0.02) * tt;
        line3(p, {xx, yy, rzF}, {xx, yy, rzB}, pxPen(QColor(38, 20, 14, 90), 1.1));
    }
    line3(p, {rxL, reY, rzF}, {xc, peak + 0.02, rzF}, pxPen(QColor(60, 36, 22, 110), 7.0));
    line3(p, {rxL, reY, rzF}, {xc, peak + 0.02, rzF}, pxPen(QColor(245, 236, 218), 4.6));
    line3(p, {xc, peak + 0.02, rzF}, {rxR, reY, rzF}, pxPen(QColor(245, 236, 218), 4.6));
    line3(p, {xc, peak + 0.055, rzF}, {xc, peak + 0.055, rzB}, pxPen(QColor(96, 52, 38), 4.5));

    // Cupola, weather vane and arrow.
    const double cz = -2.75;
    const double cy0 = peak + 0.03;
    drawBox(p, xc - 0.22, xc + 0.22, cy0, cy0 + 0.42, cz - 0.2, cz + 0.2, QColor(120, 50, 40),
            QColor(247, 240, 226), QColor(216, 206, 186), 55);
    fill3(p, {{xc - 0.12, cy0 + 0.16, cz + 0.202}, {xc + 0.12, cy0 + 0.16, cz + 0.202}, {xc + 0.12, cy0 + 0.30, cz + 0.202}, {xc - 0.12, cy0 + 0.30, cz + 0.202}},
          QColor(74, 48, 38), QColor(120, 80, 60, 160), 1.0);
    const double ry0 = cy0 + 0.42, ry1 = ry0 + 0.30;
    fill3(p, {{xc - 0.31, ry0, cz + 0.27}, {xc + 0.31, ry0, cz + 0.27}, {xc, ry1, cz + 0.27}},
          QColor(120, 62, 48), QColor(60, 30, 20, 120), 1.2);
    fill3(p, {{xc - 0.31, ry0, cz + 0.27}, {xc, ry1, cz + 0.27}, {xc, ry1, cz - 0.27}, {xc - 0.31, ry0, cz - 0.27}},
          QColor(142, 74, 56), QColor(60, 30, 20, 120), 1.2);
    const double vy = ry1 + 0.50;
    line3(p, {xc, ry1, cz}, {xc, vy + 0.10, cz}, pxPen(QColor(54, 50, 54), 3.0));
    line3(p, {xc + 0.36, vy, cz}, {xc - 0.38, vy, cz}, pxPen(QColor(54, 50, 54), 3.2));
    fill3(p, {{xc - 0.46, vy, cz}, {xc - 0.28, vy + 0.085, cz}, {xc - 0.28, vy - 0.085, cz}},
          QColor(54, 50, 54), QColor(30, 28, 30, 160), 1.0);
    fill3(p, {{xc + 0.42, vy, cz}, {xc + 0.28, vy + 0.10, cz}, {xc + 0.34, vy + 0.10, cz}, {xc + 0.34, vy - 0.10, cz}, {xc + 0.28, vy - 0.10, cz}},
          QColor(54, 50, 54), QColor(30, 28, 30, 160), 1.0);
    line3(p, {xc, vy, cz - 0.20}, {xc, vy, cz + 0.20}, pxPen(QColor(54, 50, 54), 2.4));
    {
        QPointF s;
        if (project({xc, vy + 0.10, cz}, &s)) {
            const double r = std::max(2.0, 0.05 * ppmAt(xc, vy, cz));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(214, 170, 74));
            p.drawEllipse(s, r, r);
        }
    }
}

// ---------------------------------------------------------------------------
// Greenhouse
// ---------------------------------------------------------------------------

void ScenePainter::drawGreenhouse(QPainter &p, double t)
{
    Q_UNUSED(t);
    const double x0 = Sahw::GreenhouseRect.x0, x1 = Sahw::GreenhouseRect.x1;
    const double z0 = Sahw::GreenhouseRect.z0, z1 = Sahw::GreenhouseRect.z1;
    const double xc = (x0 + x1) * 0.5;
    const double wallY = 2.0, ridgeY = 2.88;
    const double yF = 0.15;
    const double zf = z1;

    drawGroundEllipse(p, xc, (z0 + z1) * 0.5, 2.25, 1.85, 0.004, QColor(18, 40, 20, 52), 26);

    // Low plinth.
    drawBox(p, x0 - 0.05, x1 + 0.05, 0.0, yF, z0 - 0.05, z1 + 0.05, QColor(102, 86, 68),
            QColor(168, 160, 146), QColor(146, 138, 124), 55);
    for (double xx = x0 + 0.05; xx < x1; xx += 0.42)
        line3(p, {xx, yF * 0.5, z1 + 0.052}, {xx + 0.2, yF * 0.5, z1 + 0.052},
              pxPen(QColor(96, 88, 78, 110), 1.0));

    // Far glass walls.
    fill3(p, {{x0, yF, z0}, {x1, yF, z0}, {x1, wallY, z0}, {x0, wallY, z0}},
          QColor(176, 222, 230, 52), QColor(240, 246, 244, 110), 1.2);
    fill3(p, {{x0, wallY, z0}, {x1, wallY, z0}, {xc, ridgeY, z0}},
          QColor(176, 222, 230, 46), QColor(240, 246, 244, 100), 1.0);
    fill3(p, {{x0, yF, z0}, {x0, yF, z1}, {x0, wallY, z1}, {x0, wallY, z0}},
          QColor(176, 222, 230, 42), QColor(240, 246, 244, 90), 1.0);
    for (double xx : {x0 + 0.9, xc, x1 - 0.9})
        line3(p, {xx, yF, z0}, {xx, wallY, z0}, pxPen(QColor(240, 244, 238, 110), 2.0));
    line3(p, {xc, wallY, z0}, {xc, ridgeY, z0}, pxPen(QColor(240, 244, 238, 110), 2.0));

    // Soil bed and furrows.
    fill3(p, {{x0 + 0.14, yF + 0.006, z0 + 0.16}, {x1 - 0.14, yF + 0.006, z0 + 0.16},
              {x1 - 0.14, yF + 0.006, z1 - 0.16}, {x0 + 0.14, yF + 0.006, z1 - 0.16}},
          QColor(92, 63, 42), QColor(52, 34, 22, 160), 1.2);
    for (double zz : {2.98, 3.64, 4.30})
        line3(p, {x0 + 0.22, yF + 0.009, zz}, {x1 - 0.22, yF + 0.009, zz},
              pxPen(QColor(48, 30, 18, 120), 1.8));

    // Plants inside, visible through the near glass.
    static const char *const plantSprites[4] = {"plants/plant_bush", "plants/plant_flower",
                                                "plants/plant_leaf", "plants/plant_tall"};
    const double rows[4] = {2.72, 3.36, 4.00, 4.64};
    const double cols[4] = {-6.28, -5.56, -4.84, -4.12};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            const int k = r * 4 + c;
            const double px = cols[c] + 0.05 * std::sin(k * 1.7);
            const double pz = rows[r] + 0.03 * std::cos(k * 2.3);
            const double h = 0.56 + 0.18 * frac(k * 0.618);
            const QImage &img = sprite(QString::fromLatin1(plantSprites[(r + c * 2 + (k % 3)) % 4]));
            if (!img.isNull()) {
                drawBillboard(p, img, px, yF + 0.02, pz, h);
            } else {
                const QPointF s = projectUnchecked(px, yF + 0.3, pz);
                const double rr = std::max(3.0, 0.18 * ppmAt(px, yF, pz));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(64, 140, 66));
                p.drawEllipse(s, rr, rr * 0.9);
            }
        }
    }

    // Near (front) glass wall and gable.
    const QVector<Vec3> frontGlass = {{x0, yF, zf}, {x1, yF, zf}, {x1, wallY, zf},
                                      {xc, ridgeY, zf}, {x0, wallY, zf}};
    fill3(p, frontGlass, QColor(194, 229, 235, 70), QColor(246, 246, 240, 150), 1.5);
    const double dx0 = xc - 0.62, dx1 = xc + 0.62;
    fill3(p, {{dx0, yF, zf + 0.01}, {dx1, yF, zf + 0.01}, {dx1, wallY, zf + 0.01}, {dx0, wallY, zf + 0.01}},
          QColor(210, 236, 240, 86), QColor(246, 246, 240, 200), 2.0);

    // Diagonal glass sheen, clipped to the front wall.
    {
        const QPolygonF fg = projectPoly(frontGlass);
        if (fg.size() == 5) {
            QPainterPath cp;
            cp.addPolygon(fg);
            cp.closeSubpath();
            p.save();
            p.setClipPath(cp, Qt::IntersectClip);
            fill3(p, {{x0 + 0.35, yF, zf + 0.004}, {x0 + 0.80, yF, zf + 0.004}, {x0 + 0.15, wallY + 0.3, zf + 0.004}, {x0 - 0.30, wallY + 0.3, zf + 0.004}},
                  QColor(255, 255, 255, 40));
            fill3(p, {{x0 + 0.98, yF, zf + 0.004}, {x0 + 1.13, yF, zf + 0.004}, {x0 + 0.48, wallY + 0.3, zf + 0.004}, {x0 + 0.33, wallY + 0.3, zf + 0.004}},
                  QColor(255, 255, 255, 30));
            p.restore();
        }
    }

    // Frame members on the front wall.
    const QColor frame(244, 243, 235);
    const QColor frameEdge(146, 156, 148, 180);
    auto hbar = [&](double xa, double xb, double y, double z) {
        line3(p, {xa, y, z}, {xb, y, z}, pxPen(frameEdge, 5.2));
        line3(p, {xa, y, z}, {xb, y, z}, pxPen(frame, 3.4));
    };
    auto vbar = [&](double x, double ya, double yb, double z) {
        line3(p, {x, ya, z}, {x, yb, z}, pxPen(frameEdge, 5.2));
        line3(p, {x, ya, z}, {x, yb, z}, pxPen(frame, 3.4));
    };
    hbar(x0, x1, yF, zf + 0.006);
    hbar(x0, x1, wallY, zf + 0.006);
    hbar(x0, x1, 1.08, zf + 0.006);
    vbar(x0, yF, wallY, zf + 0.006);
    vbar(x1, yF, wallY, zf + 0.006);
    vbar(x0 + 0.9, yF, wallY, zf + 0.006);
    vbar(x1 - 0.9, yF, wallY, zf + 0.006);
    vbar(dx0, yF, wallY, zf + 0.012);
    vbar(dx1, yF, wallY, zf + 0.012);
    line3(p, {x0, wallY, zf + 0.006}, {xc, ridgeY, zf + 0.006}, pxPen(frameEdge, 5.2));
    line3(p, {x1, wallY, zf + 0.006}, {xc, ridgeY, zf + 0.006}, pxPen(frameEdge, 5.2));
    line3(p, {x0, wallY, zf + 0.006}, {xc, ridgeY, zf + 0.006}, pxPen(frame, 3.4));
    line3(p, {x1, wallY, zf + 0.006}, {xc, ridgeY, zf + 0.006}, pxPen(frame, 3.4));
    line3(p, {xc, wallY, zf + 0.008}, {xc, ridgeY, zf + 0.008}, pxPen(frame, 2.6));
    line3(p, {xc - 0.45, wallY + 0.30, zf + 0.008}, {xc + 0.45, wallY + 0.30, zf + 0.008}, pxPen(frame, 2.6));
    line3(p, {dx1 - 0.12, 1.05, zf + 0.016}, {dx1 - 0.12, 1.22, zf + 0.016}, pxPen(QColor(70, 66, 62), 3.0));

    // Visible right side wall (x = x1).
    const double xs = x1;
    fill3(p, {{xs, yF, z0}, {xs, yF, z1}, {xs, wallY, z1}, {xs, wallY, z0}},
          QColor(190, 226, 232, 58), QColor(246, 246, 240, 150), 1.5);
    for (double zz : {z0 + 0.93, z0 + 1.87}) {
        line3(p, {xs + 0.004, yF, zz}, {xs + 0.004, wallY, zz}, pxPen(frameEdge, 5.0));
        line3(p, {xs + 0.004, yF, zz}, {xs + 0.004, wallY, zz}, pxPen(frame, 3.2));
    }
    line3(p, {xs + 0.004, 1.08, z0}, {xs + 0.004, 1.08, z1}, pxPen(frameEdge, 5.0));
    line3(p, {xs + 0.004, 1.08, z0}, {xs + 0.004, 1.08, z1}, pxPen(frame, 3.2));
    line3(p, {xs + 0.004, wallY, z0}, {xs + 0.004, wallY, z1}, pxPen(frame, 3.6));
    line3(p, {xs + 0.004, yF, z0}, {xs + 0.004, yF, z1}, pxPen(frame, 3.6));
    for (double zz : {z0, z1})
        line3(p, {xs + 0.004, yF, zz}, {xs + 0.004, wallY, zz}, pxPen(frame, 3.6));

    // Roof: the right slope is visible, with the ridge and the left front edge.
    const double rxR = x1 + 0.14, rxL = x0 - 0.14, reY = wallY - 0.04;
    const double rzF = zf + 0.10, rzB = z0 - 0.08;
    fill3(p, {{xc, ridgeY + 0.02, rzF}, {rxR, reY, rzF}, {rxR, reY, rzB}, {xc, ridgeY + 0.02, rzB}},
          QColor(202, 233, 239, 76), QColor(246, 246, 240, 170), 1.5);
    for (double zz : {rzB, 3.20, 4.12, rzF})
        line3(p, {xc, ridgeY + 0.02, zz}, {rxR, reY, zz}, pxPen(frame, 2.8));
    const double midX = (xc + rxR) * 0.5, midY = (ridgeY + 0.02 + reY) * 0.5;
    line3(p, {midX, midY, rzB}, {midX, midY, rzF}, pxPen(frame, 2.2));
    line3(p, {xc, ridgeY + 0.03, rzB}, {xc, ridgeY + 0.03, rzF}, pxPen(frameEdge, 5.4));
    line3(p, {xc, ridgeY + 0.03, rzB}, {xc, ridgeY + 0.03, rzF}, pxPen(frame, 3.6));
    line3(p, {xc, ridgeY + 0.02, rzF}, {rxL, reY, rzF}, pxPen(frame, 3.6));
    line3(p, {xc, ridgeY + 0.02, rzF}, {xc, ridgeY + 0.20, rzF}, pxPen(QColor(240, 240, 232), 3.5));
    QPointF fin;
    if (project({xc, ridgeY + 0.22, rzF}, &fin)) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(240, 240, 232));
        p.drawEllipse(fin, 3.2, 3.2);
    }
}

// ---------------------------------------------------------------------------
// Compost bin
// ---------------------------------------------------------------------------

void ScenePainter::drawCompost(QPainter &p, double t)
{
    Q_UNUSED(t);
    const double x0 = Sahw::CompostRect.x0, x1 = Sahw::CompostRect.x1;
    const double z0 = Sahw::CompostRect.z0, z1 = Sahw::CompostRect.z1;
    const double cx = (x0 + x1) * 0.5, cz = (z0 + z1) * 0.5;
    drawGroundEllipse(p, cx, cz + 0.12, 0.82, 0.72, 0.004, QColor(20, 40, 20, 55), 20);

    drawBox(p, x0, x1, 0.0, 0.86, z0, z1, QColor(78, 56, 38), QColor(148, 100, 62),
            QColor(110, 73, 43), 65);
    for (double yy : {0.22, 0.44, 0.66}) {
        line3(p, {x0 + 0.02, yy, z1 + 0.004}, {x1 - 0.02, yy, z1 + 0.004},
              pxPen(QColor(46, 28, 15, 175), 2.2));
        line3(p, {x0 + 0.02, yy + 0.026, z1 + 0.004}, {x1 - 0.02, yy + 0.026, z1 + 0.004},
              pxPen(QColor(198, 144, 94, 115), 1.0));
        line3(p, {x1 + 0.004, yy, z0 + 0.03}, {x1 + 0.004, yy, z1 - 0.03},
              pxPen(QColor(38, 22, 10, 150), 2.0));
    }
    for (const QPointF &pr : {QPointF(x0 + 0.045, z1 - 0.045), QPointF(x1 - 0.045, z1 - 0.045),
                              QPointF(x1 - 0.045, z0 + 0.045)}) {
        drawBox(p, pr.x() - 0.05, pr.x() + 0.05, 0.0, 0.97, pr.y() - 0.05, pr.y() + 0.05,
                QColor(116, 80, 48), QColor(158, 110, 68), QColor(122, 82, 48), 55);
    }

    // Soil and kitchen scraps on top.
    fill3(p, {{x0 + 0.07, 0.872, z0 + 0.07}, {x1 - 0.07, 0.872, z0 + 0.07},
              {x1 - 0.07, 0.872, z1 - 0.07}, {x0 + 0.07, 0.872, z1 - 0.07}},
          QColor(74, 52, 34), QColor(44, 28, 16, 170), 1.2);
    const QColor scraps[5] = {QColor(125, 163, 63), QColor(217, 138, 53), QColor(232, 195, 74),
                              QColor(180, 103, 58), QColor(143, 179, 71)};
    for (int k = 0; k < 14; ++k) {
        const double fx = x0 + 0.14 + frac(k * 0.618 + 0.13) * (x1 - x0 - 0.28);
        const double fz = z0 + 0.14 + frac(k * 0.382 + 0.31) * (z1 - z0 - 0.28);
        QPointF s;
        if (!project({fx, 0.885, fz}, &s))
            continue;
        const double r = std::max(1.6, (0.032 + 0.024 * frac(k * 0.71)) * ppmAt(fx, 0.88, fz));
        p.setPen(Qt::NoPen);
        p.setBrush(scraps[k % 5]);
        p.drawEllipse(s, r * 1.5, r * 0.9);
    }

    // A little sprout.
    line3(p, {x1 - 0.22, 0.87, z1 - 0.2}, {x1 - 0.2, 1.06, z1 - 0.2}, pxPen(QColor(70, 140, 62), 2.2));
    {
        QPointF s;
        if (project({x1 - 0.2, 1.07, z1 - 0.2}, &s)) {
            const double r = std::max(2.2, 0.07 * ppmAt(x1 - 0.2, 1.0, z1 - 0.2));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(96, 170, 82));
            p.drawEllipse(QPointF(s.x() - r * 0.8, s.y()), r, r * 0.55);
            p.drawEllipse(QPointF(s.x() + r * 0.8, s.y() - r * 0.2), r, r * 0.55);
        }
    }

    // Floating label chip.
    QPointF top;
    if (project({cx, 1.58, cz}, &top)) {
        const double fs = std::clamp(m_view.h * 0.0145, 11.0, 16.0);
        const QFont font = uiFont(fs, true);
        const QFontMetricsF fm(font);
        const QString label = QStringLiteral("Компост");
        const double tw = fm.horizontalAdvance(label);
        const double th = fm.height();
        const double padX = fs * 0.70, padY = fs * 0.28;
        const QRectF chip(top.x() - tw * 0.5 - padX, top.y() - th - padY * 2.0,
                          tw + padX * 2.0, th + padY * 2.0);
        QPainterPath box;
        box.addRoundedRect(chip, fs * 0.55, fs * 0.55);
        p.setPen(pxPen(QColor(255, 222, 150, 130), 1.2));
        p.setBrush(QColor(48, 34, 22, 190));
        p.drawPath(box);
        QPolygonF tri;
        tri << QPointF(top.x() - fs * 0.30, chip.bottom() - 0.5)
            << QPointF(top.x() + fs * 0.30, chip.bottom() - 0.5)
            << QPointF(top.x(), chip.bottom() + fs * 0.42);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(48, 34, 22, 190));
        p.drawPolygon(tri);
        p.setFont(font);
        p.setPen(QColor(255, 231, 174));
        p.drawText(chip, Qt::AlignCenter, label);
    }
}

// ---------------------------------------------------------------------------
// Decor props and the hidden role key
// ---------------------------------------------------------------------------

void ScenePainter::drawDecor(QPainter &p, int index, double t)
{
    const auto &props = Sahw::decorProps();
    if (index < 0 || index >= props.size())
        return;
    const Sahw::DecorProp &prop = props.at(index);
    const double x = prop.x, z = prop.z;
    const double gy = groundYAt(x, z);
    QPointF anchor, top;
    if (!project({x, gy, z}, &anchor))
        return;
    const double hscale = ppmAt(x, gy, z);
    double vscale = hscale;
    if (project({x, gy + 1.0, z}, &top))
        vscale = anchor.y() - top.y();

    p.save();
    p.translate(anchor);
    p.scale(hscale, -vscale); // local meters, y up

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(18, 38, 18, 55));
    p.drawEllipse(QPointF(0.04, 0.0), 0.42, 0.12);

    switch (prop.type) {
    case Sahw::DecorCrate: {
        const double w = 0.33, h = 0.56;
        p.setBrush(QColor(186, 137, 86));
        p.setPen(QPen(QColor(88, 56, 30), 0.024));
        p.drawRoundedRect(QRectF(-w, 0.02, 2.0 * w, h), 0.025, 0.025);
        p.setBrush(QColor(212, 170, 120));
        p.setPen(QPen(QColor(88, 56, 30), 0.022));
        p.drawRect(QRectF(-w, 0.02 + h, 2.0 * w, 0.07));
        p.setPen(QPen(QColor(96, 62, 34, 190), 0.016));
        p.drawLine(QPointF(-w, 0.02 + h * 0.34), QPointF(w, 0.02 + h * 0.34));
        p.drawLine(QPointF(-w, 0.02 + h * 0.68), QPointF(w, 0.02 + h * 0.68));
        p.setPen(QPen(QColor(218, 174, 120), 0.085, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-w + 0.08, 0.10), QPointF(w - 0.08, 0.02 + h - 0.07));
        p.setPen(QPen(QColor(120, 80, 44, 160), 0.012));
        p.drawLine(QPointF(-w + 0.10, 0.15), QPointF(w - 0.08, 0.02 + h - 0.02));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(70, 52, 36));
        for (const QPointF &n : {QPointF(-w + 0.06, 0.09), QPointF(w - 0.06, 0.09),
                                 QPointF(-w + 0.06, 0.02 + h - 0.06), QPointF(w - 0.06, 0.02 + h - 0.06)})
            p.drawEllipse(n, 0.022, 0.022);
        break;
    }
    case Sahw::DecorFlowerPot: {
        QPainterPath pot;
        pot.moveTo(-0.19, 0.02);
        pot.lineTo(0.19, 0.02);
        pot.lineTo(0.27, 0.34);
        pot.lineTo(-0.27, 0.34);
        pot.closeSubpath();
        QLinearGradient pg(QPointF(-0.25, 0.34), QPointF(0.25, 0.02));
        pg.setColorAt(0.0, QColor(216, 122, 80));
        pg.setColorAt(1.0, QColor(168, 84, 52));
        p.setBrush(pg);
        p.setPen(QPen(QColor(112, 54, 32), 0.024));
        p.drawPath(pot);
        p.setPen(QPen(QColor(246, 174, 128, 150), 0.03, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-0.12, 0.12), QPointF(-0.16, 0.28));
        p.setBrush(QColor(206, 112, 72));
        p.setPen(QPen(QColor(112, 54, 32), 0.024));
        p.drawRoundedRect(QRectF(-0.31, 0.33, 0.62, 0.10), 0.03, 0.03);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(74, 50, 32));
        p.drawEllipse(QPointF(0.0, 0.43), 0.25, 0.035);
        p.setPen(QPen(QColor(52, 122, 56), 0.03, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-0.08, 0.43), QPointF(-0.10, 0.76));
        p.drawLine(QPointF(0.06, 0.43), QPointF(0.10, 0.84));
        p.drawLine(QPointF(0.0, 0.43), QPointF(0.20, 0.66));
        auto leaf = [&](double lx, double ly, double rx, double ry, double angle, const QColor &c) {
            p.save();
            p.translate(lx, ly);
            p.rotate(angle);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawEllipse(QPointF(0.0, 0.0), rx, ry);
            p.restore();
        };
        leaf(-0.15, 0.56, 0.10, 0.055, 35, QColor(66, 144, 68));
        leaf(0.14, 0.58, 0.10, 0.055, -35, QColor(86, 166, 78));
        leaf(-0.02, 0.68, 0.095, 0.05, 80, QColor(66, 144, 68));
        leaf(0.02, 0.54, 0.09, 0.05, -75, QColor(86, 166, 78));
        leaf(0.25, 0.64, 0.085, 0.05, -10, QColor(80, 158, 74));
        auto bloom = [&](double bx, double by, double r, const QColor &c) {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            for (int k = 0; k < 5; ++k) {
                const double a = 2.0 * kPi * k / 5.0 + 0.35;
                p.drawEllipse(QPointF(bx + std::cos(a) * r * 0.62, by + std::sin(a) * r * 0.62), r * 0.5, r * 0.5);
            }
            p.setBrush(QColor(255, 220, 92));
            p.drawEllipse(QPointF(bx, by), r * 0.36, r * 0.36);
        };
        bloom(-0.10, 0.79, 0.085, QColor(255, 104, 108));
        bloom(0.10, 0.87, 0.08, QColor(255, 208, 74));
        bloom(0.21, 0.67, 0.07, QColor(255, 148, 180));
        break;
    }
    case Sahw::DecorLantern: {
        QRadialGradient halo(QPointF(0.0, 1.13), 0.62);
        halo.setColorAt(0.0, QColor(255, 220, 120, 125));
        halo.setColorAt(0.5, QColor(255, 210, 100, 48));
        halo.setColorAt(1.0, QColor(255, 210, 100, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(halo);
        p.drawEllipse(QPointF(0.0, 1.13), 0.62, 0.62);
        p.setBrush(QColor(62, 60, 70));
        p.setPen(QPen(QColor(34, 32, 40), 0.022));
        QPainterPath base;
        base.moveTo(-0.15, 0.0);
        base.lineTo(0.15, 0.0);
        base.lineTo(0.10, 0.12);
        base.lineTo(-0.10, 0.12);
        base.closeSubpath();
        p.drawPath(base);
        p.setPen(QPen(QColor(58, 56, 66), 0.055, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0.0, 0.12), QPointF(0.0, 0.93));
        p.setPen(QPen(QColor(120, 118, 130, 150), 0.014));
        p.drawLine(QPointF(-0.014, 0.16), QPointF(-0.014, 0.90));
        QLinearGradient lg(QPointF(0.0, 1.32), QPointF(0.0, 0.94));
        lg.setColorAt(0.0, QColor(255, 244, 178));
        lg.setColorAt(0.55, QColor(255, 208, 96));
        lg.setColorAt(1.0, QColor(236, 158, 58));
        p.setBrush(lg);
        p.setPen(QPen(QColor(46, 44, 52), 0.032));
        p.drawRoundedRect(QRectF(-0.15, 0.94, 0.30, 0.38), 0.025, 0.025);
        p.setPen(QPen(QColor(46, 44, 52), 0.022));
        p.drawLine(QPointF(0.0, 0.95), QPointF(0.0, 1.31));
        p.drawLine(QPointF(-0.15, 1.13), QPointF(0.15, 1.13));
        p.setBrush(QColor(52, 50, 60));
        p.setPen(QPen(QColor(30, 28, 36), 0.022));
        QPainterPath cap;
        cap.moveTo(-0.21, 1.32);
        cap.lineTo(0.21, 1.32);
        cap.lineTo(0.09, 1.45);
        cap.lineTo(-0.09, 1.45);
        cap.closeSubpath();
        p.drawPath(cap);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(44, 42, 50), 0.028));
        p.drawEllipse(QPointF(0.0, 1.50), 0.055, 0.055);
        break;
    }
    case Sahw::DecorWateringCan:
    default: {
        // Handle loop.
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(44, 112, 118), 0.055, Qt::SolidLine, Qt::RoundCap));
        QPainterPath handle;
        handle.moveTo(-0.18, 0.32);
        handle.cubicTo(-0.34, 0.58, -0.02, 0.62, -0.02, 0.34);
        p.drawPath(handle);
        // Spout.
        QPainterPath spout;
        spout.moveTo(0.14, 0.22);
        spout.lineTo(0.46, 0.43);
        spout.lineTo(0.50, 0.38);
        spout.lineTo(0.18, 0.13);
        spout.closeSubpath();
        QLinearGradient sg(QPointF(0.15, 0.30), QPointF(0.48, 0.42));
        sg.setColorAt(0.0, QColor(74, 160, 164));
        sg.setColorAt(1.0, QColor(52, 124, 130));
        p.setBrush(sg);
        p.setPen(QPen(QColor(30, 82, 88), 0.024));
        p.drawPath(spout);
        // Rose head.
        p.save();
        p.translate(0.50, 0.415);
        p.rotate(-58);
        p.setBrush(QColor(198, 226, 220));
        p.setPen(QPen(QColor(40, 92, 96), 0.024));
        p.drawRoundedRect(QRectF(-0.03, -0.075, 0.075, 0.15), 0.02, 0.02);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(70, 110, 110));
        for (int c = 0; c < 3; ++c)
            p.drawEllipse(QPointF(0.038, -0.04 + c * 0.04), 0.012, 0.012);
        p.restore();
        // Body.
        QLinearGradient bg(QPointF(-0.22, 0.36), QPointF(0.20, 0.02));
        bg.setColorAt(0.0, QColor(92, 176, 180));
        bg.setColorAt(1.0, QColor(48, 118, 124));
        p.setBrush(bg);
        p.setPen(QPen(QColor(28, 78, 84), 0.026));
        p.drawRoundedRect(QRectF(-0.25, 0.03, 0.42, 0.34), 0.07, 0.07);
        p.setPen(QPen(QColor(30, 86, 92, 150), 0.018));
        p.drawLine(QPointF(-0.24, 0.13), QPointF(0.16, 0.13));
        p.drawLine(QPointF(-0.24, 0.26), QPointF(0.16, 0.26));
        p.setPen(QPen(QColor(214, 242, 242, 135), 0.03, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-0.17, 0.30), QPointF(-0.17, 0.20));
        break;
    }
    }
    p.restore();

    // Revealed golden key hovering above its host prop.
    double keyBase = 1.30;
    switch (prop.type) {
    case Sahw::DecorCrate: keyBase = 1.30; break;
    case Sahw::DecorFlowerPot: keyBase = 1.48; break;
    case Sahw::DecorLantern: keyBase = 2.05; break;
    default: keyBase = 1.08; break;
    }
    if (m_engine && m_engine->keyFound() && m_engine->keyPropIndex() == index)
        drawKeyOnProp(p, x, z, gy + keyBase, t);
    else if (m_engine && !m_engine->keyFound()) {
        // While hidden, nothing marks the host prop visually.
    }
}

void ScenePainter::drawKeyOnProp(QPainter &p, double x, double z, double height, double t)
{
    QPointF anchor;
    if (!project({x, height, z}, &anchor))
        return;
    const double ppm = ppmAt(x, height, z);
    const double bob = std::sin(t * 2.6) * 0.035 * ppm;
    const double cx = anchor.x();
    const double cy = anchor.y() - bob;
    const double s = std::min(ppm * 0.56, m_view.w * 0.045);
    const double phase = std::cos(t * 2.1);
    const double sx = std::max(0.30, std::fabs(phase));

    // Warm glow.
    QRadialGradient g(QPointF(cx, cy), s * 1.55);
    g.setColorAt(0.0, QColor(255, 236, 150, 160));
    g.setColorAt(0.45, QColor(255, 214, 90, 72));
    g.setColorAt(1.0, QColor(255, 214, 90, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(QPointF(cx, cy), s * 1.55, s * 1.55);

    // Twinkling four-point sparkles.
    auto sparkle = [&](const QPointF &c, double r, const QColor &col) {
        QPainterPath star;
        star.moveTo(c.x(), c.y() - r);
        star.quadTo(c.x() + r * 0.18, c.y() - r * 0.18, c.x() + r, c.y());
        star.quadTo(c.x() + r * 0.18, c.y() + r * 0.18, c.x(), c.y() + r);
        star.quadTo(c.x() - r * 0.18, c.y() + r * 0.18, c.x() - r, c.y());
        star.quadTo(c.x() - r * 0.18, c.y() - r * 0.18, c.x(), c.y() - r);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawPath(star);
    };
    for (int k = 0; k < 5; ++k) {
        const double a = t * 1.3 + k * 1.2566;
        const double rr = s * (1.05 + 0.22 * std::sin(t * 2.0 + k * 1.9));
        const QPointF sp(cx + rr * std::cos(a), cy + rr * 0.72 * std::sin(a) - s * 0.12);
        const double tw = 0.5 + 0.5 * std::sin(t * 5.0 + k * 2.2);
        sparkle(sp, s * (0.09 + 0.11 * tw), QColor(255, 248, 196, int(110 + 140 * tw)));
    }

    p.save();
    p.translate(cx, cy);
    p.scale(s * sx, s); // pseudo-rotation around the vertical axis

    QLinearGradient kg(QPointF(-0.62, -0.1), QPointF(0.6, 0.1));
    kg.setColorAt(0.0, QColor(255, 234, 132));
    kg.setColorAt(0.45, QColor(255, 200, 58));
    kg.setColorAt(1.0, QColor(214, 146, 30));
    const QPen outline(QColor(112, 72, 12), 0.035, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

    // Shaft and teeth.
    p.setPen(outline);
    p.setBrush(kg);
    p.drawRoundedRect(QRectF(-0.18, -0.045, 0.72, 0.10), 0.045, 0.045);
    p.drawRoundedRect(QRectF(0.26, -0.20, 0.105, 0.19), 0.03, 0.03);
    p.drawRoundedRect(QRectF(0.42, -0.16, 0.105, 0.15), 0.03, 0.03);
    // Ring bow with a true cut-out.
    QPainterPath ring;
    ring.setFillRule(Qt::OddEvenFill);
    ring.addEllipse(QPointF(-0.38, 0.0), 0.215, 0.215);
    ring.addEllipse(QPointF(-0.38, 0.0), 0.095, 0.095);
    p.setPen(outline);
    p.setBrush(kg);
    p.drawPath(ring);
    // Shine.
    p.setPen(QPen(QColor(255, 255, 235, 170), 0.025, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(-0.12, 0.025), QPointF(0.20, 0.025));
    p.drawArc(QRectF(-0.575, -0.195, 0.39, 0.39), 95 * 16, 70 * 16);
    p.restore();
}

// ---------------------------------------------------------------------------
// Food bowl and poops
// ---------------------------------------------------------------------------

void ScenePainter::drawBowlLocal(QPainter &p, bool full)
{
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(16, 34, 16, 62));
    p.drawEllipse(QPointF(0.02, 0.0), 0.34, 0.11);

    // Rounded terracotta body.
    QPainterPath body;
    body.moveTo(-0.295, 0.20);
    body.cubicTo(-0.29, 0.09, -0.24, 0.03, -0.16, 0.015);
    body.cubicTo(-0.06, -0.005, 0.06, -0.005, 0.16, 0.015);
    body.cubicTo(0.24, 0.03, 0.29, 0.09, 0.295, 0.20);
    body.closeSubpath();
    QLinearGradient bg(QPointF(-0.28, 0.18), QPointF(0.26, 0.02));
    bg.setColorAt(0.0, QColor(226, 106, 80));
    bg.setColorAt(0.45, QColor(196, 76, 56));
    bg.setColorAt(1.0, QColor(150, 50, 38));
    p.setBrush(bg);
    p.setPen(QPen(QColor(100, 32, 24), 0.026));
    p.drawPath(body);

    // Rim.
    p.setBrush(QColor(212, 90, 66));
    p.setPen(QPen(QColor(100, 32, 24), 0.026));
    p.drawEllipse(QPointF(0.0, 0.20), 0.30, 0.105);

    if (full) {
        QRadialGradient fg(QPointF(-0.04, 0.25), 0.27);
        fg.setColorAt(0.0, QColor(172, 118, 68));
        fg.setColorAt(0.6, QColor(130, 84, 44));
        fg.setColorAt(1.0, QColor(100, 62, 32));
        p.setBrush(fg);
        p.setPen(QPen(QColor(86, 52, 26), 0.022));
        p.drawEllipse(QPointF(0.0, 0.213), 0.255, 0.098);
        p.setPen(Qt::NoPen);
        struct Bit {
            double x, y, r;
            QColor c;
        };
        const Bit bits[] = {
            {-0.15, 0.24, 0.036, QColor(150, 98, 54)}, {-0.07, 0.27, 0.034, QColor(104, 66, 34)},
            {0.02, 0.25, 0.038, QColor(150, 98, 54)},  {0.10, 0.27, 0.033, QColor(84, 52, 28)},
            {0.16, 0.22, 0.034, QColor(104, 66, 34)},  {-0.10, 0.21, 0.032, QColor(84, 52, 28)},
            {0.06, 0.21, 0.034, QColor(104, 66, 34)},  {-0.01, 0.29, 0.028, QColor(150, 98, 54)},
            {0.12, 0.235, 0.026, QColor(150, 98, 54)}, {-0.17, 0.215, 0.028, QColor(104, 66, 34)},
        };
        for (const Bit &b : bits) {
            p.setBrush(b.c);
            p.drawEllipse(QPointF(b.x, b.y), b.r * 1.25, b.r * 0.9);
        }
        // Little bone treat.
        p.setPen(QPen(QColor(214, 194, 164), 0.03, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0.05, 0.30), QPointF(0.15, 0.315));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(246, 236, 214));
        p.drawEllipse(QPointF(0.045, 0.30), 0.025, 0.025);
        p.drawEllipse(QPointF(0.155, 0.315), 0.025, 0.025);
    } else {
        p.setPen(QPen(QColor(84, 28, 20), 0.024));
        p.setBrush(QColor(104, 38, 28));
        p.drawEllipse(QPointF(0.0, 0.205), 0.252, 0.082);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(168, 106, 60, 200));
        p.drawEllipse(QPointF(-0.07, 0.205), 0.028, 0.014);
        p.drawEllipse(QPointF(0.06, 0.215), 0.02, 0.011);
        p.drawEllipse(QPointF(0.13, 0.198), 0.016, 0.01);
    }

    QPainterPath hl;
    hl.moveTo(-0.25, 0.16);
    hl.cubicTo(-0.24, 0.11, -0.21, 0.08, -0.17, 0.06);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 214, 190, 140), 0.022, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(hl);
}

void ScenePainter::drawBowlEntity(QPainter &p, double t)
{
    Q_UNUSED(t);
    if (!m_engine)
        return;
    const auto &bowl = m_engine->bowl();
    if (!bowl.available)
        return;
    const double gy = groundYAt(bowl.pos.x(), bowl.pos.y());
    QPointF s, top;
    if (!project({bowl.pos.x(), gy, bowl.pos.y()}, &s))
        return;
    const double hscale = ppmAt(bowl.pos.x(), gy, bowl.pos.y());
    double vscale = hscale;
    if (project({bowl.pos.x(), gy + 1.0, bowl.pos.y()}, &top))
        vscale = s.y() - top.y();
    p.save();
    p.translate(s);
    p.scale(hscale, -vscale);
    drawBowlLocal(p, bowl.full);
    p.restore();
}

void ScenePainter::drawPoopLocal(QPainter &p, double size)
{
    p.save();
    p.scale(size, size);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(16, 34, 16, 60));
    p.drawEllipse(QPointF(0.02, 0.0), 0.24, 0.085);

    auto coil = [&](double cx, double cy, double rx, double ry, const QColor &c) {
        p.setBrush(c);
        p.setPen(QPen(QColor(64, 38, 18), 0.026));
        p.drawEllipse(QPointF(cx, cy), rx, ry);
    };
    coil(0.01, 0.085, 0.205, 0.105, QColor(118, 74, 38));
    coil(-0.02, 0.185, 0.150, 0.085, QColor(148, 98, 54));
    coil(0.025, 0.265, 0.092, 0.062, QColor(118, 74, 38));

    p.setBrush(QColor(148, 98, 54));
    p.setPen(QPen(QColor(64, 38, 18), 0.026));
    QPainterPath tip;
    tip.moveTo(0.085, 0.29);
    tip.cubicTo(0.075, 0.36, 0.14, 0.37, 0.125, 0.41);
    tip.cubicTo(0.07, 0.39, 0.01, 0.34, -0.02, 0.30);
    tip.closeSubpath();
    p.drawPath(tip);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(232, 190, 132, 130), 0.026, Qt::SolidLine, Qt::RoundCap));
    QPainterPath h1;
    h1.moveTo(-0.13, 0.09);
    h1.cubicTo(-0.08, 0.13, -0.02, 0.14, 0.03, 0.13);
    p.drawPath(h1);
    QPainterPath h2;
    h2.moveTo(-0.10, 0.19);
    h2.cubicTo(-0.06, 0.215, -0.01, 0.22, 0.03, 0.215);
    p.drawPath(h2);
    p.restore();
}

void ScenePainter::drawPoopEntity(QPainter &p, int index, double t)
{
    if (!m_engine)
        return;
    const auto &poops = m_engine->poops();
    if (index < 0 || index >= poops.size())
        return;
    const auto &poop = poops.at(index);
    const double gy = groundYAt(poop.pos.x(), poop.pos.y());
    QPointF s, top;
    if (!project({poop.pos.x(), gy, poop.pos.y()}, &s))
        return;
    const double hscale = ppmAt(poop.pos.x(), gy, poop.pos.y());
    double vscale = hscale;
    if (project({poop.pos.x(), gy + 1.0, poop.pos.y()}, &top))
        vscale = s.y() - top.y();

    p.save();
    p.translate(s);
    p.scale(hscale, -vscale);

    // Animated stink lines.
    for (int k = 0; k < 3; ++k) {
        const double ph = t * 1.6 + k * 2.1 + poop.id * 0.7;
        const double bx = -0.09 + k * 0.09;
        QPainterPath st;
        st.moveTo(bx, 0.46);
        st.cubicTo(bx + 0.05 * std::sin(ph), 0.55, bx - 0.05 * std::sin(ph + 0.6), 0.63,
                   bx + 0.03 * std::sin(ph + 1.2), 0.72);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(118, 170, 84, 110 + int(40 * std::sin(ph))), 0.022,
                      Qt::SolidLine, Qt::RoundCap));
        p.drawPath(st);
    }
    // Two circling flies.
    for (int k = 0; k < 2; ++k) {
        const double a = t * (3.1 + k * 0.9) + k * 2.4 + poop.id;
        const double fx = 0.20 * std::cos(a);
        const double fy = 0.45 + 0.06 * std::sin(a * 1.7 + k);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(36, 34, 38));
        p.drawEllipse(QPointF(fx, fy), 0.028, 0.020);
        p.setBrush(QColor(210, 220, 235, 170));
        p.drawEllipse(QPointF(fx - 0.03, fy + 0.02), 0.02, 0.012);
    }

    drawPoopLocal(p, 0.82);
    p.restore();
}

// ---------------------------------------------------------------------------
// Characters, demand bubble and active-actor chevron
// ---------------------------------------------------------------------------

void ScenePainter::drawCharacter(QPainter &p, int id, double t)
{
    if (!m_engine || id < 0 || id > 2)
        return;
    const auto &c = m_engine->character(static_cast<GameEngine::CharacterId>(id));
    const double x = c.pos.x();
    const double z = c.pos.y();
    const double gy = groundYAt(x, z);
    const double baseY = gy + c.jumpY;
    const bool isDog = (id == GameEngine::DogId);
    const bool isCat = (id == GameEngine::CatId);
    const double height = (id == GameEngine::HousewifeId) ? 1.70 : (isDog ? 0.92 : 0.70);

    // Ground shadow, shrinking and softening while airborne.
    const double air = std::clamp(c.jumpY / 0.65, 0.0, 1.0);
    const double shScale = 1.0 - 0.34 * air;
    const double shRx = (id == GameEngine::HousewifeId) ? 0.36 : (isDog ? 0.40 : 0.29);
    const double shRz = (id == GameEngine::HousewifeId) ? 0.15 : 0.13;
    drawGroundEllipse(p, x, z, shRx * shScale, shRz * shScale, gy + 0.008,
                      QColor(14, 34, 14, int(70 - 34 * air)), 18);

    // Selection ring under the actor currently controlled by the player.
    const bool active = (m_engine->characterIdControlledByPlayer() == id);
    if (active) {
        const double pulse = 0.5 + 0.5 * std::sin(t * 4.2);
        const bool petsMode = m_engine->petsPlayer();
        const QColor mainCol = petsMode ? QColor(112, 222, 255) : QColor(255, 214, 96);
        const QColor softCol = petsMode ? QColor(208, 246, 255) : QColor(255, 244, 198);
        drawGroundRing(p, x, z, 0.41 + 0.02 * pulse, 0.50 + 0.02 * pulse, gy + 0.011,
                       QColor(mainCol.red(), mainCol.green(), mainCol.blue(), int(185 + 55 * pulse)), 32);
        drawGroundRing(p, x, z, 0.53 + 0.02 * pulse, 0.56 + 0.02 * pulse, gy + 0.011,
                       QColor(softCol.red(), softCol.green(), softCol.blue(), int(85 + 55 * pulse)), 32);
    }

    const bool isHousewife = (id == GameEngine::HousewifeId);
    const bool facingUp = isHousewife && c.facing == GameEngine::FacingDirection::Up;
    const bool facingSide = isHousewife
            && (c.facing == GameEngine::FacingDirection::Left
                || c.facing == GameEngine::FacingDirection::Right);
    const bool facingLeft = isHousewife
            ? (c.facing == GameEngine::FacingDirection::Left)
            : c.facingLeft;

    // Pick the animation frame.
    QString spriteName;
    if (isHousewife) {
        if (facingUp) {
            // Back view when walking away from the camera. The back-hold
            // variant with bent arms is used while carrying an item; the
            // four-frame back walk cycle (generated from the standing back
            // pose) animates the steps otherwise.
            if (c.carrying != GameEngine::CarryKind::None) {
                spriteName = QStringLiteral("housewife/back_hold");
            } else if (c.moving) {
                const int frame = int(std::floor(c.walkPhase)) % 4;
                spriteName = QStringLiteral("housewife/back_walk%1").arg(frame);
            } else {
                spriteName = QStringLiteral("housewife/back");
            }
        } else if (facingSide) {
            // Profile view for horizontal movement (sprites face right and
            // are mirrored by drawBillboard when facing left).
            if (c.carrying != GameEngine::CarryKind::None) {
                spriteName = QStringLiteral("housewife/side_hold");
            } else if (c.moving) {
                const int frame = int(std::floor(c.walkPhase)) % 8;
                spriteName = QStringLiteral("housewife/side_walk%1").arg(frame);
            } else {
                spriteName = QStringLiteral("housewife/side_idle");
            }
        } else if (c.carrying != GameEngine::CarryKind::None) {
            spriteName = QStringLiteral("housewife/hold");
        } else if (c.moving) {
            const int frame = int(std::floor(c.walkPhase)) % 8;
            spriteName = QStringLiteral("housewife/walk%1").arg(frame);
        } else {
            spriteName = QStringLiteral("housewife/idle");
        }
    } else {
        const QString animal = isDog ? QStringLiteral("dog") : QStringLiteral("cat");
        if (c.eatTimer > 0.0) {
            // Chewing loop while eating from the bowl.
            const int frame = 1 + (int(std::floor(t * 7.0)) + id) % 4;
            spriteName = QStringLiteral("%1/idle_%2").arg(animal).arg(frame);
        } else if (c.jumping || c.jumpY > 0.02) {
            int frame = 4;
            if (c.jumpVel > 1.8)
                frame = 1;
            else if (c.jumpVel > 0.35)
                frame = 2;
            else if (c.jumpVel > -1.35)
                frame = 3;
            spriteName = QStringLiteral("%1/jump_%2").arg(animal).arg(frame);
        } else if (c.moving) {
            const int frame = 1 + (int(std::floor(c.walkPhase)) % 4);
            spriteName = QStringLiteral("%1/%2_%3").arg(animal,
                                                         c.running ? QStringLiteral("run")
                                                                   : QStringLiteral("walk"))
                             .arg(frame);
        } else {
            const int frame = 1 + (int(std::floor(t * 3.2 + id * 0.9)) % 4);
            spriteName = QStringLiteral("%1/idle_%2").arg(animal).arg(frame);
        }
    }

    const QImage &img = sprite(spriteName);
    const double spriteBaseY = baseY;

    // Carried item in hands / mouth, drawn after (in front of) the sprite:
    // in the back view it rests on the fists of back_hold and must stay visible.
    const auto drawCarriedItem = [&]() {
        if (c.carrying == GameEngine::CarryKind::None)
            return;
        const double dir = facingLeft ? -1.0 : 1.0;
        double ix = x, iy = baseY, iz = z, itemScale = 0.6;
        if (isHousewife) {
            if (facingUp) {
                ix = x;
                iz = z - 0.08;
                // Back view: bent arms of back_hold, fists at ~0.42 world
                // units above ground (row ~149 of 197). The old 0.98 placed
                // the item at face level.
                iy = baseY + 0.42;
            } else {
                ix += dir * 0.25;
                iz += 0.06;
                iy = baseY + 0.98;
            }
            itemScale = (c.carrying == GameEngine::CarryKind::Bowl) ? 0.78 : 0.72;
        } else if (isDog) {
            ix += dir * 0.30;
            iz += 0.05;
            iy = baseY + height * 0.52;
            itemScale = (c.carrying == GameEngine::CarryKind::Bowl) ? 0.54 : 0.62;
        } else {
            ix += dir * 0.24;
            iz += 0.05;
            iy = baseY + height * 0.54;
            itemScale = (c.carrying == GameEngine::CarryKind::Bowl) ? 0.50 : 0.58;
        }
        QPointF s, top;
        if (project({ix, iy, iz}, &s)) {
            const double hscale = ppmAt(ix, iy, iz) * itemScale;
            double vscale = hscale;
            if (project({ix, iy + 0.5, iz}, &top))
                vscale = (s.y() - top.y()) * 2.0 * itemScale;
            p.save();
            p.translate(s);
            p.scale(hscale, -vscale);
            if (c.carrying == GameEngine::CarryKind::Bowl)
                drawBowlLocal(p, m_engine->bowl().full);
            else
                drawPoopLocal(p, 0.78);
            p.restore();
        }
    };

    if (!img.isNull())
        drawBillboard(p, img, x, spriteBaseY, z, height, facingLeft);
    drawCarriedItem();

    // Speech bubble for a hungry AI pet.
    if (id != GameEngine::HousewifeId && m_engine->roleMode() == 0 && c.demanding
        && c.eatTimer <= 0.0) {
        QPointF top;
        if (project({x, baseY + height + 0.10, z}, &top)) {
            const double bubbleScale = std::clamp(m_view.h / 900.0, 0.72, 1.5);
            drawDemandBubble(p, top.x(), top.y(), bubbleScale);
        }
    }

    // Floating chevron over the active actor.
    if (active) {
        QPointF top;
        if (project({x, baseY + height + 0.07, z}, &top)) {
            const double ppm = ppmAt(x, baseY + height, z);
            const double size = std::clamp(ppm * 0.115, 7.0, 15.0);
            const QColor col = m_engine->petsPlayer() ? QColor(88, 210, 248) : QColor(255, 196, 62);
            drawChevron(p, top.x(), top.y(), size, col);
        }
    }
}

void ScenePainter::drawDemandBubble(QPainter &p, double cx, double topY, double scale)
{
    const double s = std::clamp(scale, 0.65, 1.6);
    const QFont font = uiFont(17.0 * s, true);
    const QFontMetricsF fm(font);
    const QString label = QStringLiteral("Еда!");
    const double tw = fm.horizontalAdvance(label);
    const double th = fm.height();
    const double padX = 13.0 * s;
    const double padY = 6.0 * s;
    const double w = tw + padX * 2.0;
    const double h = th + padY * 2.0;
    const double x = cx - w * 0.5;
    const double y = topY - h - 17.0 * s;

    p.save();
    // Soft drop shadow.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(20, 26, 18, 55));
    p.drawRoundedRect(QRectF(x + 1.5 * s, y + 3.0 * s, w, h), 12.0 * s, 12.0 * s);

    // Tail.
    QPolygonF tail;
    tail << QPointF(cx - 8.0 * s, y + h - 1.0)
         << QPointF(cx + 8.0 * s, y + h - 1.0)
         << QPointF(cx, y + h + 13.0 * s);
    p.setPen(pxPen(QColor(116, 76, 38), 2.0 * s));
    p.setBrush(QColor(255, 251, 238));
    p.drawPolygon(tail);

    // Bubble body.
    p.setPen(pxPen(QColor(116, 76, 38), 2.0 * s));
    p.setBrush(QColor(255, 251, 238, 248));
    p.drawRoundedRect(QRectF(x, y, w, h), 12.0 * s, 12.0 * s);
    // Cover the seam between body and tail.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 251, 238, 248));
    p.drawRect(QRectF(cx - 7.0 * s, y + h - 2.5 * s, 14.0 * s, 3.4 * s));

    p.setFont(font);
    p.setPen(QColor(146, 50, 26));
    p.drawText(QRectF(x, y, w, h), Qt::AlignCenter, label);
    p.restore();
}

void ScenePainter::drawChevron(QPainter &p, double cx, double topY, double size, const QColor &color)
{
    const double s = std::max(4.0, size);
    const double tipY = topY - 5.0;
    const double baseY = tipY - s * 1.15;
    QPolygonF shape;
    shape << QPointF(cx - s, baseY)
          << QPointF(cx + s, baseY)
          << QPointF(cx, tipY);

    p.save();
    // Shadow.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(24, 20, 12, 82));
    QPolygonF shadow;
    shadow << QPointF(cx - s + 1.2, baseY + 2.2)
           << QPointF(cx + s + 1.2, baseY + 2.2)
           << QPointF(cx + 1.2, tipY + 2.2);
    p.drawPolygon(shadow);

    // Filled chevron with dark outline.
    p.setPen(pxPen(QColor(70, 46, 20, 220), std::max(1.4, s * 0.16)));
    p.setBrush(color);
    p.drawPolygon(shape);

    // Small highlight on the left edge.
    p.setPen(pxPen(QColor(255, 255, 240, 165), std::max(1.0, s * 0.11)));
    p.drawLine(QPointF(cx - s * 0.55, baseY + s * 0.12), QPointF(cx - s * 0.05, tipY - s * 0.22));
    p.restore();
}
