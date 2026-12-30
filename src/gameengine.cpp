#include "gameengine.h"
#include "world.h"

#include <QSoundEffect>
#include <QUrl>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

constexpr double kHousewifeSpeed = 2.8;
constexpr double kDogControlSpeed = 2.9;
constexpr double kCatControlSpeed = 3.2;
constexpr double kDogRunSpeed = 2.35;
constexpr double kCatRunSpeed = 2.7;
constexpr double kDogWalkSpeed = 1.15;
constexpr double kCatWalkSpeed = 1.0;
constexpr double kHousewifeAISpeed = 1.85;
constexpr double kHungerThreshold = 0.82;
constexpr double kGravity = 9.8;
constexpr int kMaxPoops = Sahw::MaxPoops;

double dist(const QPointF &a, const QPointF &b)
{
    return std::hypot(a.x() - b.x(), a.y() - b.y());
}

QPointF keyPointAt(int index)
{
    const auto &props = Sahw::decorProps();
    if (index < 0 || index >= props.size())
        return QPointF();
    return QPointF(props.at(index).x, props.at(index).z);
}

void setFacingFromVector(GameEngine::CharacterState &c, double dx, double dz)
{
    if (std::fabs(dx) < 1e-6 && std::fabs(dz) < 1e-6)
        return;
    if (std::fabs(dx) >= std::fabs(dz)) {
        c.facing = dx < 0.0 ? GameEngine::FacingDirection::Left
                            : GameEngine::FacingDirection::Right;
        c.facingLeft = dx < 0.0;
    } else {
        c.facing = dz < 0.0 ? GameEngine::FacingDirection::Up
                            : GameEngine::FacingDirection::Down;
    }
}

QPointF facingVector(const GameEngine::CharacterState &c)
{
    switch (c.facing) {
    case GameEngine::FacingDirection::Up:
        return QPointF(0.0, -1.0);
    case GameEngine::FacingDirection::Left:
        return QPointF(-1.0, 0.0);
    case GameEngine::FacingDirection::Right:
        return QPointF(1.0, 0.0);
    case GameEngine::FacingDirection::Down:
    default:
        return QPointF(0.0, 1.0);
    }
}

bool isMovementKey(int key)
{
    switch (key) {
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_A:
    case Qt::Key_D:
    case Qt::Key_W:
    case Qt::Key_S:
        return true;
    default:
        return false;
    }
}

} // namespace

GameEngine::GameEngine(QObject *parent, bool timerEnabled, bool audioEnabled)
    : QObject(parent)
    , m_timerEnabled(timerEnabled)
    , m_audioEnabled(audioEnabled)
{
    if (m_audioEnabled)
        initAudio();

    connect(&m_timer, &QTimer::timeout, this, &GameEngine::onTimer);
    if (m_timerEnabled) {
        m_clock.start();
        m_timer.start(16);
    }

    newGameWithSeed(static_cast<quint32>(QRandomGenerator::global()->generate()));
}

GameEngine::~GameEngine() = default;

void GameEngine::initAudio()
{
    const QVector<QPair<QString, QString>> files{
        {QStringLiteral("pickup"), QStringLiteral("pickup.ogg")},
        {QStringLiteral("drop"), QStringLiteral("drop.ogg")},
        {QStringLiteral("feed_ok"), QStringLiteral("feed_ok.ogg")},
        {QStringLiteral("clean_ok"), QStringLiteral("clean_ok.ogg")},
        {QStringLiteral("nothing"), QStringLiteral("nothing.ogg")},
        {QStringLiteral("poop"), QStringLiteral("poop.ogg")},
        {QStringLiteral("step0"), QStringLiteral("step0.ogg")},
        {QStringLiteral("step1"), QStringLiteral("step1.ogg")},
        {QStringLiteral("step2"), QStringLiteral("step2.ogg")},
        {QStringLiteral("step3"), QStringLiteral("step3.ogg")},
        {QStringLiteral("dog_bark"), QStringLiteral("dog_bark.wav")},
        {QStringLiteral("cat_meow"), QStringLiteral("cat_meow.wav")},
        {QStringLiteral("role_swap"), QStringLiteral("role_swap.ogg")},
    };

    for (const auto &entry : files) {
        auto *effect = new QSoundEffect(this);
        effect->setSource(QUrl(QStringLiteral("qrc:/assets/sounds/") + entry.second));
        effect->setVolume(0.75);
        m_sounds.insert(entry.first, effect);
    }
}

void GameEngine::newGame()
{
    newGameWithSeed(static_cast<quint32>(QRandomGenerator::global()->generate()));
}

void GameEngine::newGameWithSeed(quint32 seed)
{
    resetState(seed);
    showToast(QStringLiteral("Новая игра: ключ ролей снова спрятан среди вещей у дома."), 3.4);
    emit hudChanged();
}

void GameEngine::resetState(quint32 seed)
{
    m_rng.seed(seed);
    m_time = 0.0;
    m_score = 0;
    m_fedCount = 0;
    m_cleanedCount = 0;
    m_roleMode = 0;
    m_activePet = -1;
    m_keyRevealed = false;
    m_keyArmed = false;
    m_keySwaps = 0;
    m_keyCooldown = 0.0;
    m_pressedKeys.clear();
    m_toastText.clear();
    m_toastLeft = 0.0;
    m_soundLog.clear();
    m_nextPoopId = 1;

    for (CharacterState &c : m_chars)
        c = CharacterState{};

    m_bowl = BowlState{};
    m_bowl.pos = Sahw::BowlHome;
    m_bowl.full = true;
    m_bowl.available = true;
    m_bowl.respawnTimer = 0.0;
    m_poops.clear();

    CharacterState &hw = m_chars[HousewifeId];
    hw.pos = Sahw::HousewifeStart;
    hw.radius = 0.34;
    hw.detourSign = 1;

    CharacterState &dog = m_chars[DogId];
    dog.pos = Sahw::DogStart;
    dog.radius = 0.36;
    dog.hunger = 0.64;
    dog.hungerRate = 1.0 / 30.0;
    dog.poopTimer = 6.5 + m_rng.generateDouble() * 3.0;
    dog.jumpTimer = 1.5 + m_rng.generateDouble() * 1.5;
    dog.runTimer = 1.8 + m_rng.generateDouble() * 2.2;
    dog.aiState = AiState::Idle;
    dog.aiTimer = 0.35 + m_rng.generateDouble() * 0.7;
    dog.autoHopTimer = 1.5 + m_rng.generateDouble() * 1.5;
    dog.detourSign = (m_rng.bounded(2) == 0) ? 1 : -1;

    CharacterState &cat = m_chars[CatId];
    cat.pos = Sahw::CatStart;
    cat.radius = 0.28;
    cat.hunger = 0.50;
    cat.hungerRate = 1.0 / 26.0;
    cat.poopTimer = 8.5 + m_rng.generateDouble() * 3.5;
    cat.jumpTimer = 1.0 + m_rng.generateDouble() * 1.5;
    cat.runTimer = 1.2 + m_rng.generateDouble() * 2.0;
    cat.aiState = AiState::Idle;
    cat.aiTimer = 0.2 + m_rng.generateDouble() * 0.6;
    cat.autoHopTimer = 1.2 + m_rng.generateDouble() * 1.4;
    cat.detourSign = (m_rng.bounded(2) == 0) ? 1 : -1;

    m_keyPropIndex = m_rng.bounded(Sahw::decorPropCount());
}

void GameEngine::advance(double seconds)
{
    if (seconds <= 0.0)
        return;
    while (seconds > 1e-9) {
        const double step = std::min(seconds, 1.0 / 60.0);
        tick(step);
        seconds -= step;
        emit frameAdvanced();
    }
}

void GameEngine::onTimer()
{
    if (!m_timerEnabled)
        return;
    double dt = 0.016;
    if (m_clock.isValid()) {
        dt = static_cast<double>(m_clock.nsecsElapsed()) / 1.0e9;
        m_clock.restart();
    }
    if (dt <= 0.0)
        dt = 0.016;
    dt = std::clamp(dt, 0.001, 0.05);
    tick(dt);
    emit frameAdvanced();
}

void GameEngine::tick(double dt)
{
    if (dt <= 0.0)
        return;
    m_time += dt;
    advanceToast(dt);
    if (m_keyCooldown > 0.0)
        m_keyCooldown = std::max(0.0, m_keyCooldown - dt);

    // 1. Player-controlled character moves first.
    updateControlledCharacter(dt);

    // 2. AI characters.
    if (m_roleMode == 0) {
        updatePetAI(DogId, dt);
        updatePetAI(CatId, dt);
    } else {
        updateHousewifeAI(dt);
        const int other = (m_activePet == DogId) ? int(CatId) : int(DogId);
        CharacterState &inactive = m_chars[other];
        inactive.moving = false;
        inactive.running = false;
        if (inactive.eatTimer > 0.0)
            inactive.eatTimer = std::max(0.0, inactive.eatTimer - dt);
    }

    // 3. A pet controlled by the player also eats automatically from a full bowl.
    if (m_roleMode == 1 && m_activePet >= 0) {
        CharacterState &pet = m_chars[m_activePet];
        if (pet.eatTimer <= 0.0 && !pet.jumping && m_bowl.available && m_bowl.full
            && pet.carrying == CarryKind::None) {
            const double eatDist = (m_activePet == DogId) ? 0.86 : 0.78;
            if (dist(pet.pos, m_bowl.pos) <= eatDist)
                startEating(static_cast<CharacterId>(m_activePet));
        }
    }

    // 4. Food bowl respawns at the porch four seconds after being eaten.
    if (!m_bowl.full && m_bowl.respawnTimer > 0.0) {
        m_bowl.respawnTimer -= dt;
        if (m_bowl.respawnTimer <= 0.0)
            finishRespawnBowl();
    }

    // 5. Ground poops age, jumps and auto-hops are integrated for everyone.
    for (PoopState &poop : m_poops)
        poop.age += dt;

    for (CharacterState &c : m_chars)
        updateJump(c, dt);

    // 6. The hidden role key checks the free-willed character.
    updateRoleKey(dt);

    emit hudChanged();
}

void GameEngine::advanceToast(double dt)
{
    if (m_toastLeft > 0.0) {
        m_toastLeft -= dt;
        if (m_toastLeft <= 0.0) {
            m_toastLeft = 0.0;
            m_toastText.clear();
        }
    }
}

void GameEngine::showToast(const QString &text, double duration)
{
    m_toastText = text;
    m_toastLeft = duration;
}

void GameEngine::playSound(const QString &name, double volume)
{
    m_soundLog.append(name);
    while (m_soundLog.size() > 64)
        m_soundLog.removeFirst();

    if (!m_audioEnabled)
        return;
    auto it = m_sounds.find(name);
    if (it == m_sounds.end())
        return;
    QSoundEffect *effect = it.value();
    effect->setVolume(std::clamp(volume, 0.0, 1.0));
    if (effect->isPlaying())
        effect->stop();
    effect->play();
}

// ---------------------------------------------------------------------------
// Input and player-controlled character
// ---------------------------------------------------------------------------

void GameEngine::keyPress(int key, bool autoRepeat)
{
    if (autoRepeat)
        return;

    if (key == Qt::Key_Tab) {
        if (m_roleMode == 1) {
            m_activePet = (m_activePet == DogId) ? int(CatId) : int(DogId);
            CharacterState &oldPet = m_chars[(m_activePet == DogId) ? CatId : DogId];
            oldPet.moving = false;
            oldPet.running = false;
            showToast(QStringLiteral("Управление питомцем: %1.").arg(activePetName()), 1.8);
            emit hudChanged();
        }
        return;
    }

    if (key == Qt::Key_Space) {
        performAction();
        emit hudChanged();
        return;
    }

    if (isMovementKey(key))
        m_pressedKeys.insert(key);
}

void GameEngine::keyRelease(int key, bool autoRepeat)
{
    Q_UNUSED(autoRepeat);
    m_pressedKeys.remove(key);
}

void GameEngine::setControlledKeysCleared()
{
    m_pressedKeys.clear();
}

int GameEngine::controlledActor() const
{
    if (m_roleMode == 0)
        return HousewifeId;
    return (m_activePet >= 0) ? m_activePet : int(DogId);
}

int GameEngine::characterIdControlledByPlayer() const
{
    return controlledActor();
}

QPointF GameEngine::inputVector() const
{
    double x = 0.0;
    double z = 0.0;
    if (m_pressedKeys.contains(Qt::Key_Left) || m_pressedKeys.contains(Qt::Key_A))
        x -= 1.0;
    if (m_pressedKeys.contains(Qt::Key_Right) || m_pressedKeys.contains(Qt::Key_D))
        x += 1.0;
    if (m_pressedKeys.contains(Qt::Key_Up) || m_pressedKeys.contains(Qt::Key_W))
        z -= 1.0;
    if (m_pressedKeys.contains(Qt::Key_Down) || m_pressedKeys.contains(Qt::Key_S))
        z += 1.0;
    const double len = std::hypot(x, z);
    if (len > 1e-9)
        return QPointF(x / len, z / len);
    return QPointF();
}

void GameEngine::updateControlledCharacter(double dt)
{
    const int idInt = controlledActor();
    const CharacterId id = static_cast<CharacterId>(idInt);
    CharacterState &c = m_chars[idInt];

    if (c.eatTimer > 0.0) {
        c.eatTimer = std::max(0.0, c.eatTimer - dt);
        c.moving = false;
        c.running = false;
        c.stepTimer = 0.0;
        return;
    }

    const QPointF in = inputVector();
    if (std::hypot(in.x(), in.y()) > 0.05) {
        setFacingFromVector(c, in.x(), in.y());
        double speed = kHousewifeSpeed;
        if (id == DogId)
            speed = kDogControlSpeed;
        else if (id == CatId)
            speed = kCatControlSpeed;

        const QPointF before = c.pos;
        moveCharacterBy(id, in.x() * speed * dt, in.y() * speed * dt);
        const double moved = dist(before, c.pos);
        c.moving = moved > 1e-4;
        c.running = c.moving && id != HousewifeId;

        if (c.moving) {
            c.walkPhase += dt * (id == HousewifeId ? 8.0 : 12.0);

            if (id != HousewifeId) {
                c.autoHopTimer -= dt;
                if (c.autoHopTimer <= 0.0 && !c.jumping) {
                    startJump(c, (id == DogId) ? 3.3 : 3.8);
                    c.autoHopTimer = 2.0 + m_rng.generateDouble() * 1.6;
                }
            } else if (!c.jumping) {
                c.stepTimer -= dt;
                if (c.stepTimer <= 0.0) {
                    c.stepTimer = 0.31;
                    playSound(QStringLiteral("step%1").arg(m_rng.bounded(4)), 0.22);
                }
            }
        } else {
            c.stepTimer = 0.0;
        }
    } else {
        c.moving = false;
        c.running = false;
        c.stepTimer = 0.0;
    }
}

bool GameEngine::moveCharacterBy(CharacterId id, double dx, double dz)
{
    CharacterState &c = m_chars[int(id)];
    const QPointF before = c.pos;
    QPointF p = c.pos;

    if (std::fabs(dx) > 1e-10) {
        const QPointF tryX(p.x() + dx, p.y());
        if (!Sahw::isBlockedForCharacter(tryX, c.radius))
            p.setX(tryX.x());
    }
    if (std::fabs(dz) > 1e-10) {
        const QPointF tryZ(p.x(), p.y() + dz);
        if (!Sahw::isBlockedForCharacter(tryZ, c.radius))
            p.setY(tryZ.y());
    }
    c.pos = p;
    return dist(before, p) > 1e-7;
}

void GameEngine::startJump(CharacterState &c, double velocity)
{
    if (c.jumping)
        return;
    c.jumping = true;
    c.jumpVel = velocity;
    if (c.jumpY < 0.0)
        c.jumpY = 0.0;
}

void GameEngine::updateJump(CharacterState &c, double dt)
{
    if (!c.jumping)
        return;
    c.jumpY += c.jumpVel * dt;
    c.jumpVel -= kGravity * dt;
    if (c.jumpY <= 0.0 && c.jumpVel < 0.0) {
        c.jumpY = 0.0;
        c.jumpVel = 0.0;
        c.jumping = false;
    }
}

void GameEngine::faceTowards(CharacterState &c, const QPointF &target)
{
    const double dx = target.x() - c.pos.x();
    const double dz = target.y() - c.pos.y();
    if (std::fabs(dx) > 0.05 || std::fabs(dz) > 0.05)
        setFacingFromVector(c, dx, dz);
}

void GameEngine::performAction()
{
    const int idInt = controlledActor();
    const CharacterId id = static_cast<CharacterId>(idInt);
    CharacterState &c = m_chars[idInt];
    if (c.eatTimer > 0.0)
        return;

    if (c.carrying != CarryKind::None) {
        dropCarried(id);
        return;
    }

    if (pickUpNearest(id))
        return;

    if (id == DogId) {
        playSound(QStringLiteral("dog_bark"), 0.58);
        showToast(QStringLiteral("Собака: рядом нечего взять."), 1.6);
    } else if (id == CatId) {
        playSound(QStringLiteral("cat_meow"), 0.62);
        showToast(QStringLiteral("Кошка: рядом нечего взять."), 1.6);
    } else {
        playSound(QStringLiteral("nothing"), 0.5);
        showToast(QStringLiteral("Рядом нечего взять: подойдите к миске или кучке."), 1.8);
    }
}

// ---------------------------------------------------------------------------
// Interactions: take / drop, bowl, poop, compost
// ---------------------------------------------------------------------------

bool GameEngine::pickUpNearest(CharacterId id)
{
    CharacterState &c = m_chars[int(id)];
    if (c.carrying != CarryKind::None)
        return false;

    double bestDist = 1.0e9;
    bool bestIsBowl = false;
    int bestPoop = -1;

    if (m_bowl.available) {
        const double d = dist(c.pos, m_bowl.pos);
        if (d <= 1.0) {
            bestDist = d;
            bestIsBowl = true;
        }
    }

    for (int i = 0; i < m_poops.size(); ++i) {
        const double d = dist(c.pos, m_poops.at(i).pos);
        if (d <= 0.95 && d < bestDist) {
            bestDist = d;
            bestIsBowl = false;
            bestPoop = i;
        }
    }

    if (bestDist > 1.0e8)
        return false;

    if (bestIsBowl) {
        m_bowl.available = false;
        c.carrying = CarryKind::Bowl;
        playSound(QStringLiteral("pickup"), 0.68);
        showToast(m_bowl.full
                      ? QStringLiteral("Миска с едой взята. Бросьте её рядом с голодным питомцем (Пробел).")
                      : QStringLiteral("Пустая миска взята. Через несколько секунд она снова наполнится на крыльце."),
                  2.6);
        return true;
    }

    if (bestPoop >= 0) {
        m_poops.remove(bestPoop);
        c.carrying = CarryKind::Poop;
        playSound(QStringLiteral("pickup"), 0.64);
        showToast(QStringLiteral("Кучка взята. Отнесите её в компост — ящик у левого забора."), 2.6);
        return true;
    }
    return false;
}

QPointF GameEngine::findDropPosition(const CharacterState &c) const
{
    const QPointF f = facingVector(c);
    const QPointF side(-f.y(), f.x());
    const QVector<QPointF> offsets{
        f * 0.36,
        f * 0.18 + side * 0.38,
        f * 0.18 - side * 0.38,
        f * -0.38,
        QPointF(0.0, 0.0),
    };
    for (const QPointF &off : offsets) {
        const QPointF p = c.pos + off;
        if (!Sahw::isBlockedForItem(p, 0.16))
            return p;
    }
    return c.pos;
}

bool GameEngine::dropCarried(CharacterId id)
{
    CharacterState &c = m_chars[int(id)];
    if (c.carrying == CarryKind::None)
        return false;

    if (c.carrying == CarryKind::Poop && isNearCompost(c.pos)) {
        c.carrying = CarryKind::None;
        return depositPoop();
    }

    const QPointF drop = findDropPosition(c);
    if (c.carrying == CarryKind::Bowl) {
        c.carrying = CarryKind::None;
        m_bowl.pos = drop;
        m_bowl.available = true;
        playSound(QStringLiteral("drop"), 0.66);
        showToast(m_bowl.full ? QStringLiteral("Миска с едой поставлена.")
                              : QStringLiteral("Пустая миска поставлена."),
                  1.8);
        return true;
    }

    PoopState poop;
    poop.pos = drop;
    poop.age = 0.0;
    poop.id = m_nextPoopId++;
    m_poops.append(poop);
    c.carrying = CarryKind::None;
    playSound(QStringLiteral("drop"), 0.64);
    showToast(QStringLiteral("Кучка лежит на земле. Уберите её в компост."), 1.8);
    return true;
}

void GameEngine::autoDropCarried(CharacterId id, bool silent)
{
    CharacterState &c = m_chars[int(id)];
    if (c.carrying == CarryKind::None)
        return;

    if (c.carrying == CarryKind::Poop && isNearCompost(c.pos)) {
        c.carrying = CarryKind::None;
        depositPoop();
        return;
    }

    const QPointF drop = findDropPosition(c);
    if (c.carrying == CarryKind::Bowl) {
        m_bowl.pos = drop;
        m_bowl.available = true;
    } else if (c.carrying == CarryKind::Poop) {
        PoopState poop;
        poop.pos = drop;
        poop.age = 0.0;
        poop.id = m_nextPoopId++;
        m_poops.append(poop);
    }
    c.carrying = CarryKind::None;
    if (!silent)
        playSound(QStringLiteral("drop"), 0.55);
}

bool GameEngine::isNearCompost(const QPointF &p) const
{
    return dist(p, Sahw::CompostCenter) <= Sahw::CompostUseRadius;
}

bool GameEngine::depositPoop()
{
    ++m_cleanedCount;
    m_score += 10;
    playSound(QStringLiteral("clean_ok"), 0.78);
    showToast(QStringLiteral("Компост пополнен! +10 очков."), 2.5);
    return true;
}

bool GameEngine::startEating(CharacterId petId)
{
    CharacterState &c = m_chars[int(petId)];
    if (c.eatTimer > 0.0 || !m_bowl.available || !m_bowl.full || c.carrying != CarryKind::None)
        return false;

    m_bowl.full = false;
    m_bowl.respawnTimer = Sahw::BowlRespawnDelay;
    ++m_fedCount;
    m_score += 15;

    c.eatTimer = 1.15;
    c.hunger = 0.0;
    c.demanding = false;
    c.demandSoundTimer = 0.0;
    c.moving = false;
    c.running = false;
    c.aiState = AiState::Idle;
    c.aiTimer = 0.5;
    c.stuckTime = 0.0;
    c.jumping = false;
    c.jumpY = 0.0;
    c.jumpVel = 0.0;
    faceTowards(c, m_bowl.pos);

    playSound(QStringLiteral("feed_ok"), 0.8);
    showToast(petId == DogId
                  ? QStringLiteral("Собака поела! +15 очков. Миска снова наполнится на крыльце через 4 с.")
                  : QStringLiteral("Кошка поела! +15 очков. Миска снова наполнится на крыльце через 4 с."),
              3.0);
    return true;
}

void GameEngine::finishRespawnBowl()
{
    for (CharacterState &c : m_chars) {
        if (c.carrying == CarryKind::Bowl)
            c.carrying = CarryKind::None;
    }
    m_bowl.pos = Sahw::BowlHome;
    m_bowl.full = true;
    m_bowl.available = true;
    m_bowl.respawnTimer = 0.0;
    playSound(QStringLiteral("drop"), 0.5);
    showToast(QStringLiteral("Миска снова наполнена и стоит на крыльце."), 2.4);
}

void GameEngine::spawnPetPoop(CharacterId petId)
{
    CharacterState &c = m_chars[int(petId)];
    if (m_poops.size() >= kMaxPoops) {
        c.poopTimer = 2.0;
        return;
    }

    const QPointF f = facingVector(c);
    const QPointF side(-f.y(), f.x());
    const QVector<QPointF> offsets{
        f * 0.36 + side * 0.16,
        f * 0.38,
        f * 0.36 - side * 0.16,
        f * -0.34,
        QPointF(0.0, 0.0),
    };

    QPointF chosen;
    bool found = false;
    for (const QPointF &off : offsets) {
        const QPointF p = c.pos + off;
        if (Sahw::isBlockedForItem(p, 0.18))
            continue;
        if (dist(p, m_bowl.pos) < 0.45 && m_bowl.available)
            continue;
        chosen = p;
        found = true;
        break;
    }
    if (!found) {
        c.poopTimer = 2.0;
        return;
    }

    PoopState poop;
    poop.pos = chosen;
    poop.age = 0.0;
    poop.id = m_nextPoopId++;
    m_poops.append(poop);

    c.poopTimer = 11.0 + m_rng.generateDouble() * 7.0;
    playSound(QStringLiteral("poop"), 0.42);
    showToast(petId == DogId
                  ? QStringLiteral("Собака оставила кучку. Уберите её в компост!")
                  : QStringLiteral("Кошка оставила кучку. Уберите её в компост!"),
              2.3);
}

// ---------------------------------------------------------------------------
// AI: pets
// ---------------------------------------------------------------------------

bool GameEngine::moveAiTo(CharacterId id, const QPointF &target, double speed, bool run, double dt)
{
    CharacterState &c = m_chars[int(id)];
    QPointF delta = target - c.pos;
    double d = std::hypot(delta.x(), delta.y());
    if (d < 0.22) {
        c.moving = false;
        c.running = false;
        return true;
    }

    const double step = std::min(d, speed * dt);
    const double dx = delta.x() / d * step;
    const double dz = delta.y() / d * step;

    const QPointF before = c.pos;
    moveCharacterBy(id, dx, dz);
    double moved = dist(before, c.pos);

    if (moved < step * 0.45) {
        // Try to slide around a corner perpendicular to the desired direction.
        for (int attempt = 0; attempt < 2; ++attempt) {
            const double sign = static_cast<double>(c.detourSign);
            const double px = -dz * sign * 0.92;
            const double pz = dx * sign * 0.92;
            const QPointF b = c.pos;
            moveCharacterBy(id, px, pz);
            const double extra = dist(b, c.pos);
            if (extra > step * 0.2) {
                moved += extra;
                break;
            }
            c.detourSign = -c.detourSign;
        }
    }

    c.moving = moved > step * 0.05;
    c.running = run && c.moving;
    if (c.moving) {
        const double faceDx = target.x() - c.pos.x();
        const double faceDz = target.y() - c.pos.y();
        if (std::fabs(faceDx) > 0.05 || std::fabs(faceDz) > 0.05)
            setFacingFromVector(c, faceDx, faceDz);
        c.walkPhase += dt * (run ? 12.0 : 8.0);
    }

    if (moved < step * 0.24) {
        c.stuckTime += dt;
        if (c.stuckTime > 0.9) {
            c.stuckTime = 0.0;
            return true;
        }
    } else {
        c.stuckTime = std::max(0.0, c.stuckTime - dt * 1.5);
    }

    if (dist(c.pos, target) <= 0.35)
        return true;
    return false;
}

void GameEngine::choosePetWanderTarget(CharacterState &c, CharacterId id)
{
    const QVector<QPointF> fallback{
        QPointF(-1.0, 4.2), QPointF(0.6, 1.2), QPointF(2.2, 5.2),
        QPointF(6.3, 2.0), QPointF(-1.6, -1.0), QPointF(4.7, 6.6),
        QPointF(-2.0, -6.9), QPointF(1.6, -6.5), QPointF(0.2, -1.3),
        QPointF(6.7, 5.7),
    };

    for (int attempt = 0; attempt < 40; ++attempt) {
        const double x = -6.9 + m_rng.generateDouble() * 13.8;
        const double z = -6.9 + m_rng.generateDouble() * 13.8;
        const QPointF p(x, z);
        if (Sahw::isBlockedForCharacter(p, c.radius + 0.2))
            continue;
        if (dist(p, c.pos) < 2.0)
            continue;
        bool nearDecor = false;
        for (const auto &prop : Sahw::decorProps()) {
            if (dist(p, QPointF(prop.x, prop.z)) < 0.9) {
                nearDecor = true;
                break;
            }
        }
        if (nearDecor)
            continue;
        c.aiTarget = p;
        c.stuckTime = 0.0;
        return;
    }

    QVector<QPointF> valid;
    for (const QPointF &p : fallback) {
        if (!Sahw::isBlockedForCharacter(p, c.radius + 0.15) && dist(p, c.pos) > 1.2)
            valid.append(p);
    }
    if (!valid.isEmpty()) {
        c.aiTarget = valid.at(m_rng.bounded(valid.size()));
    } else {
        c.aiTarget = c.pos + QPointF(1.0, 0.0);
    }
    c.stuckTime = 0.0;
    Q_UNUSED(id);
}

void GameEngine::updatePetAI(CharacterId petId, double dt)
{
    CharacterState &c = m_chars[int(petId)];
    const bool isDog = (petId == DogId);

    if (c.eatTimer > 0.0) {
        c.eatTimer = std::max(0.0, c.eatTimer - dt);
        c.moving = false;
        c.running = false;
        return;
    }

    // Hunger grows while the pet is AI-controlled.
    c.hunger = std::min(1.0, c.hunger + c.hungerRate * dt);
    const bool hungry = c.hunger >= kHungerThreshold;
    const bool bowlUsable = m_bowl.available && m_bowl.full;

    if (hungry) {
        if (!c.demanding) {
            c.demanding = true;
            c.demandSoundTimer = 0.15;
        }
        c.demandSoundTimer -= dt;
        if (c.demandSoundTimer <= 0.0) {
            playSound(isDog ? QStringLiteral("dog_bark") : QStringLiteral("cat_meow"),
                      isDog ? 0.6 : 0.65);
            c.demandSoundTimer = 4.2 + m_rng.generateDouble() * 1.8;
            if (!c.jumping)
                startJump(c, isDog ? 3.2 : 3.8);
        }
    } else {
        c.demanding = false;
        c.demandSoundTimer = 0.0;
    }

    // Poop timer (paused while the owner is under player control).
    c.poopTimer -= dt;
    if (c.poopTimer <= 0.0)
        spawnPetPoop(petId);

    // Playful random jumps, even during a walk or an idle pause.
    c.jumpTimer -= dt;
    if (c.jumpTimer <= 0.0) {
        if (!c.jumping)
            startJump(c, isDog ? 3.3 : 3.9);
        c.jumpTimer = 2.2 + m_rng.generateDouble() * 2.6;
    }

    // Pick the state for this tick.
    if (hungry) {
        if (bowlUsable) {
            if (c.aiState != AiState::ChaseBowl) {
                c.aiState = AiState::ChaseBowl;
                c.stuckTime = 0.0;
            }
            c.aiTarget = m_bowl.pos;
        } else if (c.aiState != AiState::Demand) {
            c.aiState = AiState::Demand;
            c.stuckTime = 0.0;
        }
    } else if (c.aiState == AiState::ChaseBowl || c.aiState == AiState::Demand) {
        c.aiState = AiState::Idle;
        c.aiTimer = 0.35 + m_rng.generateDouble() * 0.6;
        c.stuckTime = 0.0;
    }

    switch (c.aiState) {
    case AiState::ChaseBowl: {
        if (!bowlUsable) {
            c.aiState = AiState::Idle;
            c.aiTimer = 0.1;
            break;
        }
        const double d = dist(c.pos, m_bowl.pos);
        const double eatDist = isDog ? 0.86 : 0.78;
        if (d <= eatDist) {
            c.moving = false;
            c.running = false;
            faceTowards(c, m_bowl.pos);
            if (!startEating(petId)) {
                c.aiState = AiState::Idle;
                c.aiTimer = 0.2;
            }
            break;
        }
        const bool done = moveAiTo(petId, m_bowl.pos, isDog ? kDogRunSpeed : kCatRunSpeed, true, dt);
        if (done && dist(c.pos, m_bowl.pos) > eatDist) {
            // Stuck behind an obstacle: pause briefly, then re-route from a new angle.
            c.aiState = AiState::Idle;
            c.aiTimer = 0.35;
        }
        break;
    }
    case AiState::Demand: {
        const QPointF hw = m_chars[HousewifeId].pos;
        const double dHW = dist(c.pos, hw);
        const double stopDist = isDog ? 2.0 : 1.75;
        if (dHW > stopDist + 0.35) {
            moveAiTo(petId, hw, isDog ? 2.15 : 2.45, true, dt);
        } else {
            c.moving = false;
            c.running = false;
            c.stuckTime = 0.0;
            faceTowards(c, hw);
        }
        break;
    }
    case AiState::Idle: {
        c.moving = false;
        c.running = false;
        c.aiTimer -= dt;
        if (c.aiTimer <= 0.0) {
            c.aiState = AiState::Wander;
            choosePetWanderTarget(c, petId);
        }
        break;
    }
    case AiState::Wander: {
        if (dist(c.pos, c.aiTarget) < 0.38) {
            c.moving = false;
            c.running = false;
            c.aiState = AiState::Idle;
            c.aiTimer = 0.5 + m_rng.generateDouble() * 1.3;
            break;
        }
        c.runTimer -= dt;
        if (c.runTimer <= 0.0) {
            c.runBurst = !c.runBurst;
            c.runTimer = c.runBurst ? (1.2 + m_rng.generateDouble() * 1.2)
                                    : (1.8 + m_rng.generateDouble() * 2.2);
        }
        const bool run = c.runBurst;
        const double speed = run ? (isDog ? kDogRunSpeed : kCatRunSpeed)
                                 : (isDog ? kDogWalkSpeed : kCatWalkSpeed);
        const bool finished = moveAiTo(petId, c.aiTarget, speed, run, dt);
        if (finished) {
            c.moving = false;
            c.running = false;
            c.aiState = AiState::Idle;
            c.aiTimer = 0.45 + m_rng.generateDouble() * 1.1;
        }
        break;
    }
    default:
        c.aiState = AiState::Idle;
        c.aiTimer = 0.5;
        break;
    }
}

// ---------------------------------------------------------------------------
// AI: housewife (active after the role key swaps control)
// ---------------------------------------------------------------------------

QPointF GameEngine::chooseHousewifeWaypoint(const CharacterState &c)
{
    static const QVector<QPointF> waypoints{
        QPointF(4.5, 1.95), QPointF(4.6, 3.7), QPointF(4.6, 6.8),
        QPointF(6.7, 5.0), QPointF(6.7, 1.9), QPointF(2.3, 3.0),
        QPointF(0.4, 5.9), QPointF(-1.9, 4.0), QPointF(-2.1, 1.6),
        QPointF(-1.3, -0.9), QPointF(-2.1, -6.6), QPointF(1.5, -6.5),
        QPointF(-1.9, 6.6), QPointF(1.5, 1.4),
    };
    QVector<QPointF> valid;
    for (const QPointF &p : waypoints) {
        if (!Sahw::isBlockedForCharacter(p, c.radius + 0.1) && dist(p, c.pos) > 1.6)
            valid.append(p);
    }
    if (valid.isEmpty())
        return Sahw::HousewifeStart;
    return valid.at(m_rng.bounded(valid.size()));
}

void GameEngine::updateHousewifeAI(double dt)
{
    CharacterState &hw = m_chars[HousewifeId];

    // The AI housewife never keeps the food bowl: it is the player's job.
    if (hw.carrying == CarryKind::Bowl) {
        hw.carrying = CarryKind::None;
        m_bowl.pos = findDropPosition(hw);
        m_bowl.available = true;
    }

    if (hw.carrying == CarryKind::Poop) {
        hw.aiState = AiState::CarryPoopToCompost;
        hw.aiTarget = Sahw::CompostCenter;
        const double d = dist(hw.pos, Sahw::CompostCenter);
        if (d <= Sahw::CompostUseRadius - 0.1) {
            hw.carrying = CarryKind::None;
            hw.moving = false;
            hw.running = false;
            ++m_cleanedCount;
            m_score += 10;
            playSound(QStringLiteral("clean_ok"), 0.72);
            showToast(QStringLiteral("Домохозяйка убрала кучку в компост. +10 очков."), 2.5);
            hw.aiState = AiState::Idle;
            hw.aiTimer = 0.5 + m_rng.generateDouble() * 0.7;
        } else {
            moveAiTo(HousewifeId, Sahw::CompostCenter, kHousewifeAISpeed, false, dt);
        }
        return;
    }

    int nearest = -1;
    double best = 1.0e9;
    for (int i = 0; i < m_poops.size(); ++i) {
        const double d = dist(hw.pos, m_poops.at(i).pos);
        if (d < best) {
            best = d;
            nearest = i;
        }
    }

    if (nearest >= 0) {
        const QPointF poopPos = m_poops.at(nearest).pos;
        hw.aiState = AiState::GoToPoop;
        hw.aiTarget = poopPos;
        if (best <= 0.88) {
            m_poops.remove(nearest);
            hw.carrying = CarryKind::Poop;
            hw.moving = false;
            hw.running = false;
            hw.stuckTime = 0.0;
            playSound(QStringLiteral("pickup"), 0.58);
            showToast(QStringLiteral("Домохозяйка взяла кучку и несёт её в компост."), 2.0);
        } else {
            moveAiTo(HousewifeId, poopPos, kHousewifeAISpeed, false, dt);
        }
        return;
    }

    if (hw.aiState == AiState::GoToPoop || hw.aiState == AiState::CarryPoopToCompost
        || hw.aiState == AiState::ChaseBowl || hw.aiState == AiState::Demand) {
        hw.aiState = AiState::Idle;
        hw.aiTimer = 0.4 + m_rng.generateDouble() * 0.7;
    }

    if (hw.aiState == AiState::Idle) {
        hw.moving = false;
        hw.running = false;
        hw.aiTimer -= dt;
        if (hw.aiTimer <= 0.0) {
            hw.aiState = AiState::Wander;
            hw.aiTarget = chooseHousewifeWaypoint(hw);
            hw.stuckTime = 0.0;
        }
    } else if (hw.aiState == AiState::Wander) {
        const bool finished = moveAiTo(HousewifeId, hw.aiTarget, kHousewifeAISpeed, false, dt);
        if (finished) {
            hw.moving = false;
            hw.running = false;
            hw.aiState = AiState::Idle;
            hw.aiTimer = 0.6 + m_rng.generateDouble() * 1.2;
        }
    } else {
        hw.aiState = AiState::Idle;
        hw.aiTimer = 0.5;
    }
}

// ---------------------------------------------------------------------------
// Hidden role key
// ---------------------------------------------------------------------------

void GameEngine::updateRoleKey(double dt)
{
    Q_UNUSED(dt);
    const QPointF keyPos = keyPointAt(m_keyPropIndex);
    const int actor = controlledActor();
    const double d = dist(m_chars[actor].pos, keyPos);

    if (!m_keyArmed && d > Sahw::KeyTouchRadius + 0.35)
        m_keyArmed = true;
    if (m_keyCooldown > 0.0)
        return;

    if (!m_keyRevealed) {
        if (d <= Sahw::KeyTouchRadius) {
            m_keyRevealed = true;
            ++m_keySwaps;
            swapRoles();
            m_keyCooldown = 1.0;
            m_keyArmed = false;
        }
        return;
    }

    if (m_keyArmed && d <= Sahw::KeyTouchRadius) {
        ++m_keySwaps;
        swapRoles();
        m_keyCooldown = 1.0;
        m_keyArmed = false;
    }
}

void GameEngine::swapRoles()
{
    m_roleMode = (m_roleMode == 0) ? 1 : 0;
    setControlledKeysCleared();

    if (m_roleMode == 1) {
        // Housewife falls under the role key's algorithm; Dog and Cat become the player's.
        CharacterState &hw = m_chars[HousewifeId];
        if (hw.carrying == CarryKind::Bowl) {
            const QPointF drop = findDropPosition(hw);
            hw.carrying = CarryKind::None;
            m_bowl.pos = drop;
            m_bowl.available = true;
        }
        hw.moving = false;
        hw.running = false;
        hw.eatTimer = 0.0;
        hw.stuckTime = 0.0;
        hw.jumping = false;
        hw.jumpY = 0.0;
        hw.jumpVel = 0.0;
        hw.aiState = (hw.carrying == CarryKind::Poop) ? AiState::CarryPoopToCompost : AiState::Idle;
        hw.aiTimer = 0.45 + m_rng.generateDouble() * 0.35;
        hw.aiTarget = hw.pos;

        m_activePet = DogId;
        for (int idInt : {int(DogId), int(CatId)}) {
            CharacterState &pet = m_chars[idInt];
            pet.moving = false;
            pet.running = false;
            pet.eatTimer = 0.0;
            pet.demanding = false;
            pet.demandSoundTimer = 0.0;
            pet.stuckTime = 0.0;
            pet.jumping = false;
            pet.jumpY = 0.0;
            pet.jumpVel = 0.0;
            pet.aiState = AiState::Idle;
            pet.autoHopTimer = 0.8 + m_rng.generateDouble() * 0.8;
        }

        showToast(QStringLiteral("Ключ ролей! Теперь вы управляете Собакой и Кошкой (Tab — сменить), а Домохозяйка — ИИ."),
                  5.0);
    } else {
        // The free-willed pets touched the key: Housewife is playable again, pets return to AI.
        for (int idInt : {int(DogId), int(CatId)}) {
            CharacterState &pet = m_chars[idInt];
            if (pet.carrying != CarryKind::None)
                autoDropCarried(static_cast<CharacterId>(idInt), true);
            pet.moving = false;
            pet.running = false;
            pet.eatTimer = 0.0;
            pet.demanding = false;
            pet.demandSoundTimer = 1.2;
            pet.stuckTime = 0.0;
            pet.jumping = false;
            pet.jumpY = 0.0;
            pet.jumpVel = 0.0;
            pet.aiState = AiState::Idle;
            pet.aiTimer = 0.4 + m_rng.generateDouble() * 0.6;
        }
        m_activePet = -1;

        CharacterState &hw = m_chars[HousewifeId];
        hw.moving = false;
        hw.running = false;
        hw.aiState = AiState::Idle;
        hw.stuckTime = 0.0;
        hw.jumping = false;
        hw.jumpY = 0.0;
        hw.jumpVel = 0.0;

        showToast(QStringLiteral("Ключ ролей! Снова под управлением — Домохозяйка."), 4.0);
    }

    playSound(QStringLiteral("role_swap"), 0.88);
    m_keyCooldown = 1.0;
    m_keyArmed = false;
}

// ---------------------------------------------------------------------------
// HUD helpers
// ---------------------------------------------------------------------------

QString GameEngine::petName(CharacterId id) const
{
    switch (id) {
    case DogId:
        return QStringLiteral("Собака");
    case CatId:
        return QStringLiteral("Кошка");
    default:
        return QStringLiteral("Домохозяйка");
    }
}

QString GameEngine::activePetName() const
{
    if (m_activePet == DogId)
        return petName(DogId);
    if (m_activePet == CatId)
        return petName(CatId);
    return QString();
}

QString GameEngine::hintText() const
{
    if (m_roleMode == 0) {
        return QStringLiteral("← ↑ ↓ → — движение   •   Пробел — взять / бросить");
    }
    return QStringLiteral("← ↑ ↓ → — управление питомцем   •   Tab — сменить питомца   •   Пробел — взять / бросить");
}

QString GameEngine::carryText() const
{
    const CharacterState &c = m_chars[controlledActor()];
    if (c.carrying == CarryKind::None)
        return QString();

    const bool pet = (controlledActor() != HousewifeId);
    const QString prefix = pet ? QStringLiteral("Питомец несёт: ") : QStringLiteral("В руках: ");
    if (c.carrying == CarryKind::Bowl) {
        return prefix + (m_bowl.full ? QStringLiteral("миска с едой") : QStringLiteral("пустая миска"));
    }
    return prefix + QStringLiteral("кучка — отнесите её в компост");
}

QString GameEngine::petStatusText() const
{
    if (m_roleMode != 0)
        return QString();
    const bool dogHungry = m_chars[DogId].demanding;
    const bool catHungry = m_chars[CatId].demanding;
    if (dogHungry && catHungry)
        return QStringLiteral("Собака и Кошка требуют еды!");
    if (dogHungry)
        return QStringLiteral("Собака требует еды!");
    if (catHungry)
        return QStringLiteral("Кошка требует еды!");
    return QString();
}

// ---------------------------------------------------------------------------
// Deterministic test / preview helpers
// ---------------------------------------------------------------------------

void GameEngine::placeCharacterForTest(CharacterId id, const QPointF &pos)
{
    if (id < HousewifeId || id > CatId)
        return;
    CharacterState &c = m_chars[int(id)];
    c.pos = pos;
    c.moving = false;
    c.running = false;
    c.jumping = false;
    c.jumpY = 0.0;
    c.jumpVel = 0.0;
    c.stuckTime = 0.0;
}

void GameEngine::setPetHungerForTest(CharacterId id, double hunger)
{
    if (id != DogId && id != CatId)
        return;
    m_chars[int(id)].hunger = std::clamp(hunger, 0.0, 1.0);
}

void GameEngine::setPoopTimerForTest(CharacterId id, double seconds)
{
    if (id != DogId && id != CatId)
        return;
    m_chars[int(id)].poopTimer = std::max(0.1, seconds);
}

void GameEngine::setBowlForTest(const QPointF &pos, bool full, bool available)
{
    m_bowl.pos = pos;
    m_bowl.full = full;
    m_bowl.available = available;
    m_bowl.respawnTimer = full ? 0.0 : Sahw::BowlRespawnDelay;
}

int GameEngine::spawnPoopForTest(const QPointF &pos)
{
    PoopState poop;
    poop.pos = pos;
    poop.age = 0.0;
    poop.id = m_nextPoopId++;
    m_poops.append(poop);
    return m_poops.size() - 1;
}
