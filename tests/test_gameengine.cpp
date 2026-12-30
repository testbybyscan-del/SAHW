#include <QtTest/QtTest>

#include <QPointF>
#include <QSet>

#include "gameengine.h"
#include "world.h"

#include <cmath>

namespace {

double dist(const QPointF &a, const QPointF &b)
{
    return std::hypot(a.x() - b.x(), a.y() - b.y());
}

quint32 findSeedForProp(GameEngine &engine, int prop)
{
    for (quint32 s = 1; s < 4000; ++s) {
        engine.newGameWithSeed(s);
        if (engine.keyPropIndex() == prop)
            return s;
    }
    return 0;
}

QPointF propPoint(const GameEngine &engine)
{
    const auto &p = Sahw::decorProps().at(engine.keyPropIndex());
    return QPointF(p.x, p.z);
}

bool movesBy(const QPointF &before, const QPointF &after, double minDist)
{
    return dist(before, after) >= minDist;
}

} // namespace

class GameEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void initialStateAndSeeds();
    void housewifeMovementAndCollisions();
    void housewifeFacingDirection();
    void bowlPickupDropAndEmptyAction();
    void feedingAndBowlRespawn();
    void hungryPetDemandsFoodWithoutBowl();
    void petAiJumpsRunsAndPoops();
    void poopToCompostReward();
    void roleSwapAndPetControls();
    void roleKeyCooldownAndRearm();
    void petPlayerCanCarryAndEat();
    void potsTimerFrozenInPetsMode();
    void aiHousewifeCleansPoop();
};

void GameEngineTest::initialStateAndSeeds()
{
    GameEngine engine(nullptr, false, false);
    engine.newGameWithSeed(12345);

    QCOMPARE(engine.score(), 0);
    QCOMPARE(engine.fedCount(), 0);
    QCOMPARE(engine.cleanedCount(), 0);
    QCOMPARE(engine.roleMode(), 0);
    QCOMPARE(engine.activePet(), -1);
    QVERIFY(engine.housewifePlayer());
    QVERIFY(!engine.petsPlayer());
    QVERIFY(!engine.keyFound());
    QCOMPARE(engine.keySwaps(), 0);
    QVERIFY(engine.keyPropIndex() >= 0);
    QVERIFY(engine.keyPropIndex() < Sahw::decorPropCount());
    QVERIFY(engine.bowl().available);
    QVERIFY(engine.bowl().full);
    QCOMPARE(engine.bowl().pos, Sahw::BowlHome);
    QCOMPARE(engine.poops().size(), 0);

    QCOMPARE(engine.character(GameEngine::HousewifeId).pos, Sahw::HousewifeStart);
    QCOMPARE(engine.character(GameEngine::DogId).pos, Sahw::DogStart);
    QCOMPARE(engine.character(GameEngine::CatId).pos, Sahw::CatStart);
    QCOMPARE(engine.characterIdControlledByPlayer(), int(GameEngine::HousewifeId));

    // The key is hidden initially even while a few frames pass; no AI pet can
    // trigger it either.
    engine.advance(0.2);
    QVERIFY(!engine.keyFound());
    QCOMPARE(engine.keySwaps(), 0);

    // Same seed -> same key location and same initial AI timers.
    engine.newGameWithSeed(777);
    const int keyA = engine.keyPropIndex();
    const double hungerA = engine.character(GameEngine::DogId).hunger;
    const double poopTimerA = engine.character(GameEngine::CatId).poopTimer;
    engine.advance(0.5);
    engine.newGameWithSeed(777);
    QCOMPARE(engine.keyPropIndex(), keyA);
    QCOMPARE(engine.character(GameEngine::DogId).hunger, hungerA);
    QCOMPARE(engine.character(GameEngine::CatId).poopTimer, poopTimerA);

    // Different seeds distribute the key over several props.
    QSet<int> seen;
    for (quint32 s = 1; s <= 60; ++s) {
        engine.newGameWithSeed(s);
        seen.insert(engine.keyPropIndex());
    }
    QVERIFY2(seen.size() >= 3, "Role key should vary across seeds");

    // Tab does nothing while the housewife is controlled.
    engine.newGameWithSeed(12345);
    engine.keyPress(Qt::Key_Tab);
    QCOMPARE(engine.roleMode(), 0);
    QCOMPARE(engine.activePet(), -1);
}

void GameEngineTest::housewifeMovementAndCollisions()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0); // key far away at (1.05, -1.35)
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 3.0));

    QPointF before = engine.character(Id::HousewifeId).pos;
    engine.keyPress(Qt::Key_Right);
    engine.advance(0.5);
    engine.keyRelease(Qt::Key_Right);
    QPointF after = engine.character(Id::HousewifeId).pos;
    QVERIFY(after.x() > before.x() + 1.2);
    QVERIFY(std::fabs(after.y() - before.y()) < 0.02);
    QVERIFY(!engine.character(Id::HousewifeId).facingLeft);

    before = after;
    engine.keyPress(Qt::Key_Left);
    engine.advance(0.25);
    engine.keyRelease(Qt::Key_Left);
    after = engine.character(Id::HousewifeId).pos;
    QVERIFY(after.x() < before.x() - 0.6);
    QVERIFY(engine.character(Id::HousewifeId).facingLeft);

    // WASD works too.
    before = after;
    engine.keyPress(Qt::Key_W);
    engine.advance(0.2);
    engine.keyRelease(Qt::Key_W);
    after = engine.character(Id::HousewifeId).pos;
    QVERIFY(after.y() < before.y() - 0.4);

    before = after;
    engine.keyPress(Qt::Key_S);
    engine.advance(0.2);
    engine.keyRelease(Qt::Key_S);
    after = engine.character(Id::HousewifeId).pos;
    QVERIFY(after.y() > before.y() + 0.4);

    // The house wall blocks movement: character radius 0.34, house front z = -0.2.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 1.5));
    engine.keyPress(Qt::Key_Up);
    engine.advance(1.2);
    engine.keyRelease(Qt::Key_Up);
    const QPointF againstHouse = engine.character(Id::HousewifeId).pos;
    QVERIFY2(againstHouse.y() >= 0.139 && againstHouse.y() <= 0.20,
             qPrintable(QStringLiteral("z=%1").arg(againstHouse.y())));

    // The plot boundary stops the housewife.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(7.2, 4.0));
    engine.keyPress(Qt::Key_Right);
    engine.advance(0.8);
    engine.keyRelease(Qt::Key_Right);
    const QPointF atFence = engine.character(Id::HousewifeId).pos;
    QVERIFY(atFence.x() <= Sahw::PlayMax + 0.001);
    QVERIFY(atFence.x() > 7.45);
}

void GameEngineTest::housewifeFacingDirection()
{
    GameEngine engine(nullptr, false, false);
    engine.newGameWithSeed(12345);
    using Id = GameEngine::CharacterId;
    using Facing = GameEngine::FacingDirection;

    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 3.0));
    QCOMPARE(engine.character(Id::HousewifeId).facing, Facing::Down);

    auto tap = [&](int key) {
        engine.keyPress(key);
        engine.advance(0.2);
        engine.keyRelease(key);
        return engine.character(Id::HousewifeId).facing;
    };

    QCOMPARE(tap(Qt::Key_D), Facing::Right);
    QVERIFY(!engine.character(Id::HousewifeId).facingLeft);
    QCOMPARE(tap(Qt::Key_A), Facing::Left);
    QVERIFY(engine.character(Id::HousewifeId).facingLeft);
    QCOMPARE(tap(Qt::Key_W), Facing::Up);
    QCOMPARE(tap(Qt::Key_S), Facing::Down);

    // Diagonal input picks the dominant horizontal axis on an exact tie.
    engine.keyPress(Qt::Key_D);
    engine.keyPress(Qt::Key_W);
    engine.advance(0.1);
    engine.keyRelease(Qt::Key_D);
    engine.keyRelease(Qt::Key_W);
    QCOMPARE(engine.character(Id::HousewifeId).facing, Facing::Right);
}

void GameEngineTest::bowlPickupDropAndEmptyAction()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;

    // Nothing nearby: space gives a hint and plays the "nothing" sound.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(0.0, 5.0));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::None);
    QVERIFY(engine.toastText().length() > 0);
    QVERIFY(engine.soundLog().contains(QStringLiteral("nothing")));

    // Pick up the full bowl on the porch.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 1.3));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::Bowl);
    QVERIFY(!engine.bowl().available);
    QVERIFY(engine.bowl().full);
    QVERIFY(engine.carryText().contains(QStringLiteral("миска")));
    QVERIFY(engine.soundLog().contains(QStringLiteral("pickup")));

    // Carry it away and put it down.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 3.5));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::None);
    QVERIFY(engine.bowl().available);
    QVERIFY(engine.bowl().full);
    QVERIFY(dist(engine.bowl().pos, QPointF(4.5, 3.5)) <= 0.60);
    QVERIFY(!Sahw::isBlockedForItem(engine.bowl().pos, 0.10));
    QVERIFY(engine.soundLog().contains(QStringLiteral("drop")));
    QVERIFY(engine.carryText().isEmpty());
}

void GameEngineTest::feedingAndBowlRespawn()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    engine.setPetHungerForTest(Id::DogId, 0.82);
    engine.setPetHungerForTest(Id::CatId, 0.0);
    engine.setPoopTimerForTest(Id::DogId, 100.0);
    engine.setPoopTimerForTest(Id::CatId, 100.0);

    engine.advance(0.05);
    QVERIFY(engine.character(Id::DogId).demanding);
    QCOMPARE(engine.character(Id::DogId).aiState, GameEngine::AiState::ChaseBowl);
    QVERIFY(engine.petStatusText().contains(QStringLiteral("Собака")));

    engine.advance(4.95); // total 5.0 s
    QCOMPARE(engine.fedCount(), 1);
    QCOMPARE(engine.score(), 15);
    QVERIFY(!engine.bowl().full);
    QVERIFY(engine.bowl().available);
    QVERIFY(engine.bowl().respawnTimer > 0.01);
    QVERIFY(engine.bowl().respawnTimer <= Sahw::BowlRespawnDelay);
    QVERIFY(engine.soundLog().contains(QStringLiteral("feed_ok")));
    QVERIFY(engine.character(Id::DogId).hunger < 0.25);
    QVERIFY(!engine.character(Id::DogId).demanding);

    // Even if the empty bowl is picked up before the timer expires, four
    // seconds after eating a fresh full bowl appears at its porch home and
    // the carried bowl disappears from the hands.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 1.3));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::Bowl);
    QVERIFY(!engine.bowl().available);
    QVERIFY(!engine.bowl().full);

    engine.advance(1.2);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::None);
    QVERIFY(engine.bowl().available);
    QVERIFY(engine.bowl().full);
    QCOMPARE(engine.bowl().pos, Sahw::BowlHome);
    QCOMPARE(engine.bowl().respawnTimer, 0.0);
    QCOMPARE(engine.fedCount(), 1);
    QCOMPARE(engine.score(), 15);
}

void GameEngineTest::hungryPetDemandsFoodWithoutBowl()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    engine.setBowlForTest(Sahw::BowlHome, true, false); // not reachable
    engine.setPetHungerForTest(Id::DogId, 0.83);
    engine.setPetHungerForTest(Id::CatId, 0.0);
    engine.setPoopTimerForTest(Id::DogId, 100.0);
    engine.setPoopTimerForTest(Id::CatId, 100.0);

    const double distBefore = dist(engine.character(Id::DogId).pos,
                                   engine.character(Id::HousewifeId).pos);
    engine.advance(0.3);
    const auto &dog = engine.character(Id::DogId);
    QVERIFY(dog.demanding);
    QCOMPARE(dog.aiState, GameEngine::AiState::Demand);
    QVERIFY(engine.soundLog().contains(QStringLiteral("dog_bark")));
    QVERIFY(engine.petStatusText().contains(QStringLiteral("Собака требует еды")));
    QCOMPARE(engine.fedCount(), 0);
    QCOMPARE(engine.score(), 0);
    const double distAfter = dist(dog.pos, engine.character(Id::HousewifeId).pos);
    QVERIFY2(distAfter < distBefore - 0.2, "Demanding dog should approach the housewife");
    QVERIFY(!engine.character(Id::CatId).demanding);
}

void GameEngineTest::petAiJumpsRunsAndPoops()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    engine.setPetHungerForTest(Id::DogId, 0.0);
    engine.setPetHungerForTest(Id::CatId, 0.0);
    engine.setPoopTimerForTest(Id::DogId, 100.0);
    engine.setPoopTimerForTest(Id::CatId, 100.0);

    bool dogJumped = false, catJumped = false;
    bool dogRan = false, catRan = false;
    for (int i = 0; i < 240; ++i) { // up to 12 s in 0.05 s steps
        engine.advance(0.05);
        const auto &dog = engine.character(Id::DogId);
        const auto &cat = engine.character(Id::CatId);
        dogJumped = dogJumped || dog.jumping || dog.jumpY > 0.01;
        catJumped = catJumped || cat.jumping || cat.jumpY > 0.01;
        dogRan = dogRan || (dog.running && dog.moving);
        catRan = catRan || (cat.running && cat.moving);
    }
    QVERIFY2(dogJumped, "Dog should jump during AI wandering");
    QVERIFY2(catJumped, "Cat should jump during AI wandering");
    QVERIFY2(dogRan, "Dog should have random run bursts");
    QVERIFY2(catRan, "Cat should have random run bursts");

    // Poop generation on timer: both pets produce one poop.
    engine.newGameWithSeed(seed);
    engine.placeCharacterForTest(Id::DogId, QPointF(0.0, 4.0));
    engine.placeCharacterForTest(Id::CatId, QPointF(4.0, 2.0));
    engine.setPetHungerForTest(Id::DogId, 0.0);
    engine.setPetHungerForTest(Id::CatId, 0.0);
    engine.setPoopTimerForTest(Id::DogId, 0.15);
    engine.setPoopTimerForTest(Id::CatId, 0.15);
    engine.advance(0.25);
    QCOMPARE(engine.poops().size(), 2);

    // The plot cannot hold more than MaxPoops piles.
    engine.newGameWithSeed(seed);
    for (int i = 0; i < Sahw::MaxPoops; ++i)
        engine.spawnPoopForTest(QPointF(-1.0 + (i % 4) * 0.7, 6.0 + (i / 4) * 0.4));
    QCOMPARE(engine.poops().size(), Sahw::MaxPoops);
    engine.placeCharacterForTest(Id::DogId, QPointF(0.0, 4.0));
    engine.placeCharacterForTest(Id::CatId, QPointF(4.0, 2.0));
    engine.setPetHungerForTest(Id::DogId, 0.0);
    engine.setPetHungerForTest(Id::CatId, 0.0);
    engine.setPoopTimerForTest(Id::DogId, 0.15);
    engine.setPoopTimerForTest(Id::CatId, 0.15);
    engine.advance(0.25);
    QCOMPARE(engine.poops().size(), Sahw::MaxPoops);
}

void GameEngineTest::poopToCompostReward()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;

    // Drop a pile away from compost: it stays on the ground, no reward.
    engine.spawnPoopForTest(QPointF(5.0, 4.0));
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(5.0, 4.5));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::Poop);
    QCOMPARE(engine.poops().size(), 0);
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::None);
    QCOMPARE(engine.poops().size(), 1);
    QCOMPARE(engine.cleanedCount(), 0);
    QCOMPARE(engine.score(), 0);

    // Pick it up again and carry it to the compost bin.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(5.0, 4.5));
    engine.placeCharacterForTest(Id::HousewifeId, engine.poops().first().pos + QPointF(0.0, 0.3));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::Poop);
    QCOMPARE(engine.poops().size(), 0);

    const QPointF nearCompost(-5.85, 0.2);
    QVERIFY(!Sahw::isBlockedForCharacter(nearCompost, 0.34));
    QVERIFY(dist(nearCompost, Sahw::CompostCenter) <= Sahw::CompostUseRadius);
    engine.placeCharacterForTest(Id::HousewifeId, nearCompost);
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::None);
    QCOMPARE(engine.cleanedCount(), 1);
    QCOMPARE(engine.score(), 10);
    QCOMPARE(engine.poops().size(), 0);
    QVERIFY(engine.soundLog().contains(QStringLiteral("clean_ok")));
    QVERIFY(engine.toastText().contains(QStringLiteral("Компост")));
}

void GameEngineTest::roleSwapAndPetControls()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    const QPointF keyPos = propPoint(engine);
    QCOMPARE(keyPos, QPointF(1.05, -1.35));

    // Walking onto the hidden key as the housewife finds it and swaps roles.
    engine.placeCharacterForTest(Id::HousewifeId, keyPos);
    engine.advance(0.05);
    QVERIFY(engine.petsPlayer());
    QCOMPARE(engine.roleMode(), 1);
    QCOMPARE(engine.activePet(), int(Id::DogId));
    QCOMPARE(engine.activePetName(), QStringLiteral("Собака"));
    QVERIFY(engine.keyFound());
    QCOMPARE(engine.keySwaps(), 1);
    QVERIFY(engine.soundLog().contains(QStringLiteral("role_swap")));
    QVERIFY(engine.hintText().contains(QStringLiteral("Tab")));
    QCOMPARE(engine.characterIdControlledByPlayer(), int(Id::DogId));

    // Player controls the dog now; the housewife must not react to arrows.
    const QPointF hwBefore = engine.character(Id::HousewifeId).pos;
    const QPointF dogBefore = engine.character(Id::DogId).pos;
    const QPointF catBefore = engine.character(Id::CatId).pos;
    engine.keyPress(Qt::Key_Right);
    engine.advance(0.10);
    engine.keyRelease(Qt::Key_Right);
    const auto &dogAfter = engine.character(Id::DogId);
    QVERIFY(dogAfter.pos.x() > dogBefore.x() + 0.2);
    QVERIFY(std::fabs(dogAfter.pos.y() - dogBefore.y()) < 0.02);
    QVERIFY2(dist(engine.character(Id::HousewifeId).pos, hwBefore) < 0.02,
             "AI housewife should idle and ignore player movement keys");
    QCOMPARE(engine.character(Id::CatId).pos, catBefore);

    // Tab switches to the cat; the inactive dog stands still.
    engine.keyPress(Qt::Key_Tab);
    QCOMPARE(engine.activePet(), int(Id::CatId));
    QCOMPARE(engine.activePetName(), QStringLiteral("Кошка"));
    QCOMPARE(engine.characterIdControlledByPlayer(), int(Id::CatId));
    const QPointF dogParked = engine.character(Id::DogId).pos;
    const QPointF catStart = engine.character(Id::CatId).pos;
    engine.keyPress(Qt::Key_Left);
    engine.advance(0.20);
    engine.keyRelease(Qt::Key_Left);
    QVERIFY(engine.character(Id::CatId).pos.x() < catStart.x() - 0.45);
    QCOMPARE(engine.character(Id::DogId).pos, dogParked);
    engine.advance(0.10);
    QCOMPARE(engine.character(Id::DogId).pos, dogParked);

    // Let the key cooldown expire, then touch it with the active pet.
    engine.advance(0.80); // total since swap > 1.0 s
    engine.placeCharacterForTest(Id::CatId, keyPos);
    engine.advance(0.05);
    QVERIFY(!engine.petsPlayer());
    QCOMPARE(engine.roleMode(), 0);
    QCOMPARE(engine.activePet(), -1);
    QCOMPARE(engine.keySwaps(), 2);
    QVERIFY(engine.housewifePlayer());
    QCOMPARE(engine.characterIdControlledByPlayer(), int(Id::HousewifeId));

    // Housewife is playable again.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 3.5));
    engine.keyPress(Qt::Key_Right);
    engine.advance(0.20);
    engine.keyRelease(Qt::Key_Right);
    QVERIFY(engine.character(Id::HousewifeId).pos.x() > 4.95);
}

void GameEngineTest::roleKeyCooldownAndRearm()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    const QPointF keyPos = propPoint(engine);

    // First touch swaps to pets mode. The dog is far from the key, so moving
    // the active actor away arms the key again after the cooldown.
    engine.placeCharacterForTest(Id::HousewifeId, keyPos);
    engine.advance(0.05);
    QCOMPARE(engine.keySwaps(), 1);
    QVERIFY(engine.petsPlayer());
    engine.advance(1.20);
    QCOMPARE(engine.keySwaps(), 1); // dog is far away -> no accidental swap

    engine.placeCharacterForTest(Id::DogId, keyPos);
    engine.advance(0.05);
    QCOMPARE(engine.keySwaps(), 2);
    QVERIFY(!engine.petsPlayer());
    QVERIFY(engine.housewifePlayer());

    // After returning to housewife mode, she is still standing on the key.
    // The key must stay disarmed until she first walks away.
    engine.placeCharacterForTest(Id::HousewifeId, keyPos);
    engine.advance(1.20);
    QCOMPARE(engine.keySwaps(), 2);
    QVERIFY(!engine.petsPlayer());

    const QPointF away = keyPos + QPointF(-1.8, 0.0);
    QVERIFY(dist(away, keyPos) > Sahw::KeyTouchRadius + 0.35);
    engine.placeCharacterForTest(Id::HousewifeId, away);
    engine.advance(0.05);
    QCOMPARE(engine.keySwaps(), 2);

    engine.placeCharacterForTest(Id::HousewifeId, keyPos);
    engine.advance(0.05);
    QCOMPARE(engine.keySwaps(), 3);
    QVERIFY(engine.petsPlayer());
}

void GameEngineTest::petPlayerCanCarryAndEat()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    const QPointF keyPos = propPoint(engine);
    engine.placeCharacterForTest(Id::HousewifeId, keyPos);
    engine.advance(0.05);
    QVERIFY(engine.petsPlayer());
    QCOMPARE(engine.activePet(), int(Id::DogId));

    // The controlled dog can pick up and drop the bowl with Space.
    engine.placeCharacterForTest(Id::DogId, QPointF(4.5, 1.3));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::DogId).carrying, GameEngine::CarryKind::Bowl);
    QVERIFY(!engine.bowl().available);
    QVERIFY(engine.carryText().contains(QStringLiteral("миска")));

    engine.placeCharacterForTest(Id::DogId, QPointF(4.5, 3.2));
    engine.keyPress(Qt::Key_Space);
    QCOMPARE(engine.character(Id::DogId).carrying, GameEngine::CarryKind::None);
    QVERIFY(engine.bowl().available);
    QVERIFY(dist(engine.bowl().pos, engine.character(Id::DogId).pos) <= 0.86);

    // A controlled pet automatically eats from a reachable full bowl.
    engine.advance(0.05);
    QVERIFY(engine.character(Id::DogId).eatTimer > 0.0);
    QCOMPARE(engine.fedCount(), 1);
    QCOMPARE(engine.score(), 15);
    QVERIFY(!engine.bowl().full);
    QVERIFY(engine.soundLog().contains(QStringLiteral("feed_ok")));
}

void GameEngineTest::potsTimerFrozenInPetsMode()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    engine.placeCharacterForTest(Id::HousewifeId, propPoint(engine));
    engine.advance(0.05);
    QVERIFY(engine.petsPlayer());

    // Pet timers are frozen while pets are player-controlled.
    engine.setPetHungerForTest(Id::DogId, 0.40);
    engine.setPetHungerForTest(Id::CatId, 0.15);
    engine.setPoopTimerForTest(Id::DogId, 0.12);
    engine.setPoopTimerForTest(Id::CatId, 0.12);
    const int poopCount = engine.poops().size();
    engine.advance(1.0);
    QCOMPARE(engine.character(Id::DogId).hunger, 0.40);
    QCOMPARE(engine.character(Id::CatId).hunger, 0.15);
    QCOMPARE(engine.character(Id::DogId).poopTimer, 0.12);
    QCOMPARE(engine.character(Id::CatId).poopTimer, 0.12);
    QCOMPARE(engine.poops().size(), poopCount);
    QVERIFY(!engine.character(Id::DogId).demanding);
}

void GameEngineTest::aiHousewifeCleansPoop()
{
    GameEngine engine(nullptr, false, false);
    const quint32 seed = findSeedForProp(engine, 0);
    QVERIFY(seed != 0);
    engine.newGameWithSeed(seed);

    using Id = GameEngine::CharacterId;
    engine.placeCharacterForTest(Id::HousewifeId, propPoint(engine));
    engine.advance(0.05);
    QVERIFY(engine.petsPlayer());

    // Put the AI housewife right next to a fresh pile; she should pick it up
    // and carry it all the way to the compost bin.
    engine.placeCharacterForTest(Id::HousewifeId, QPointF(4.5, 4.0));
    engine.spawnPoopForTest(QPointF(4.5, 3.2));
    QCOMPARE(engine.poops().size(), 1);

    engine.advance(0.10);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::Poop);
    QCOMPARE(engine.poops().size(), 0);

    engine.advance(9.0);
    QCOMPARE(engine.character(Id::HousewifeId).carrying, GameEngine::CarryKind::None);
    QCOMPARE(engine.cleanedCount(), 1);
    QCOMPARE(engine.score(), 10);
    QVERIFY(engine.soundLog().contains(QStringLiteral("clean_ok")));
    // The active dog stayed far from the key, so roles did not swap back.
    QVERIFY(engine.petsPlayer());
    QCOMPARE(engine.keySwaps(), 1);
}

QTEST_GUILESS_MAIN(GameEngineTest)
#include "test_gameengine.moc"
