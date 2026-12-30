#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointF>
#include <QRandomGenerator>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

class QSoundEffect;

class GameEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int score READ score NOTIFY hudChanged)
    Q_PROPERTY(int fedCount READ fedCount NOTIFY hudChanged)
    Q_PROPERTY(int cleanedCount READ cleanedCount NOTIFY hudChanged)
    Q_PROPERTY(bool petsPlayer READ petsPlayer NOTIFY hudChanged)
    Q_PROPERTY(int activePet READ activePet NOTIFY hudChanged)
    Q_PROPERTY(QString activePetName READ activePetName NOTIFY hudChanged)
    Q_PROPERTY(QString hintText READ hintText NOTIFY hudChanged)
    Q_PROPERTY(QString carryText READ carryText NOTIFY hudChanged)
    Q_PROPERTY(QString petStatusText READ petStatusText NOTIFY hudChanged)
    Q_PROPERTY(QString toastText READ toastText NOTIFY hudChanged)
    Q_PROPERTY(bool keyFound READ keyFound NOTIFY hudChanged)
    Q_PROPERTY(int keySwaps READ keySwaps NOTIFY hudChanged)

public:
    enum CharacterId {
        HousewifeId = 0,
        DogId = 1,
        CatId = 2
    };
    Q_ENUM(CharacterId)

    enum class CarryKind {
        None,
        Bowl,
        Poop
    };
    Q_ENUM(CarryKind)

    // Direction the character faces on screen. Down = toward the camera,
    // Up = away from the camera (back view).
    enum class FacingDirection {
        Down = 0,
        Up,
        Left,
        Right
    };
    Q_ENUM(FacingDirection)

    enum class AiState {
        Idle,
        Wander,
        ChaseBowl,
        Demand,
        GoToPoop,
        CarryPoopToCompost
    };
    Q_ENUM(AiState)

    struct CharacterState {
        QPointF pos;
        double radius = 0.34;
        bool moving = false;
        bool facingLeft = false;
        FacingDirection facing = FacingDirection::Down;
        bool running = false;
        double walkPhase = 0.0;
        double jumpY = 0.0;
        double jumpVel = 0.0;
        bool jumping = false;
        CarryKind carrying = CarryKind::None;

        // Pet-specific state (AI pets only).
        bool demanding = false;
        double eatTimer = 0.0;
        double hunger = 0.0;
        double hungerRate = 0.03; // full hunger bar per second
        double poopTimer = 0.0;
        double jumpTimer = 0.0;
        double demandSoundTimer = 0.0;
        double runTimer = 0.0;
        bool runBurst = false;

        // Shared AI steering state.
        AiState aiState = AiState::Idle;
        QPointF aiTarget;
        double aiTimer = 0.0;
        double stuckTime = 0.0;
        int detourSign = 1;
        double autoHopTimer = 0.0;
        double stepTimer = 0.0;
    };

    struct BowlState {
        QPointF pos;
        bool full = true;
        bool available = true; // on the ground and not carried
        double respawnTimer = 0.0;
    };

    struct PoopState {
        QPointF pos;
        double age = 0.0;
        int id = 0;
    };

    explicit GameEngine(QObject *parent = nullptr, bool timerEnabled = true, bool audioEnabled = true);
    ~GameEngine() override;

    // Game lifecycle.
    Q_INVOKABLE void newGame();
    Q_INVOKABLE void newGameWithSeed(quint32 seed);
    Q_INVOKABLE void advance(double seconds);

    // Input (arrow keys / WASD + Space + Tab). Key codes are Qt::Key values.
    Q_INVOKABLE void keyPress(int key, bool autoRepeat = false);
    Q_INVOKABLE void keyRelease(int key, bool autoRepeat = false);

    // Read-only state for HUD, renderer and tests.
    int score() const { return m_score; }
    int fedCount() const { return m_fedCount; }
    int cleanedCount() const { return m_cleanedCount; }
    bool petsPlayer() const { return m_roleMode == 1; }
    bool housewifePlayer() const { return m_roleMode == 0; }
    int roleMode() const { return m_roleMode; }
    int activePet() const { return m_activePet; }
    QString activePetName() const;
    QString hintText() const;
    QString carryText() const;
    QString petStatusText() const;
    QString toastText() const { return m_toastText; }
    bool keyFound() const { return m_keyRevealed; }
    int keySwaps() const { return m_keySwaps; }
    int keyPropIndex() const { return m_keyPropIndex; }
    double time() const { return m_time; }

    const CharacterState &character(CharacterId id) const { return m_chars[int(id)]; }
    const BowlState &bowl() const { return m_bowl; }
    const QVector<PoopState> &poops() const { return m_poops; }
    const QStringList &soundLog() const { return m_soundLog; }
    int characterIdControlledByPlayer() const;

    // Deterministic scenario helpers used by unit tests and previews.
    void placeCharacterForTest(CharacterId id, const QPointF &pos);
    void setPetHungerForTest(CharacterId id, double hunger);
    void setPoopTimerForTest(CharacterId id, double seconds);
    void setBowlForTest(const QPointF &pos, bool full, bool available);
    int spawnPoopForTest(const QPointF &pos);

signals:
    void frameAdvanced();
    void hudChanged();

private slots:
    void onTimer();

private:
    // --- setup / timers ---
    void initAudio();
    void resetState(quint32 seed);
    void tick(double dt);
    void advanceToast(double dt);
    void showToast(const QString &text, double duration = 3.4);
    void playSound(const QString &name, double volume = 0.8);

    // --- input / player ---
    void performAction();
    int controlledActor() const;
    QPointF inputVector() const;
    void updateControlledCharacter(double dt);
    bool moveAiTo(CharacterId id, const QPointF &target, double speed, bool run, double dt);
    bool moveCharacterBy(CharacterId id, double dx, double dz);
    void updateJump(CharacterState &c, double dt);
    void startJump(CharacterState &c, double velocity);
    void faceTowards(CharacterState &c, const QPointF &target);

    // --- interactions ---
    bool pickUpNearest(CharacterId id);
    bool dropCarried(CharacterId id);
    bool startEating(CharacterId petId);
    void finishRespawnBowl();
    bool depositPoop();
    void spawnPetPoop(CharacterId petId);
    QPointF findDropPosition(const CharacterState &c) const;
    void autoDropCarried(CharacterId id, bool silent = false);

    // --- AI ---
    void updatePetAI(CharacterId petId, double dt);
    void updateHousewifeAI(double dt);
    void choosePetWanderTarget(CharacterState &c, CharacterId id);
    QPointF chooseHousewifeWaypoint(const CharacterState &c);
    bool isNearCompost(const QPointF &p) const;

    // --- role key ---
    void updateRoleKey(double dt);
    void swapRoles();
    void setControlledKeysCleared();

    // --- HUD helpers ---
    QString petName(CharacterId id) const;

    // --- data ---
    CharacterState m_chars[3];
    BowlState m_bowl;
    QVector<PoopState> m_poops;
    int m_nextPoopId = 1;

    int m_roleMode = 0; // 0 = Housewife is player, 1 = Dog/Cat are players
    int m_activePet = -1;
    int m_score = 0;
    int m_fedCount = 0;
    int m_cleanedCount = 0;

    int m_keyPropIndex = 0;
    bool m_keyRevealed = false;
    bool m_keyArmed = false;
    int m_keySwaps = 0;
    double m_keyCooldown = 0.0;

    double m_time = 0.0;
    QString m_toastText;
    double m_toastLeft = 0.0;

    QRandomGenerator m_rng;
    QSet<int> m_pressedKeys;

    QTimer m_timer;
    QElapsedTimer m_clock;
    bool m_timerEnabled = false;
    bool m_audioEnabled = false;
    QHash<QString, QSoundEffect *> m_sounds;
    QStringList m_soundLog;
};
