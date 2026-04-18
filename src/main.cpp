#include "raylib.h"

#include <cmath>
#include <ctime>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr int kScreenWidth = 1100;
constexpr int kScreenHeight = 700;
constexpr int kMinWindowWidth = 880;
constexpr int kMinWindowHeight = 560;

constexpr int kLivesStart = 1;
constexpr int kMaxCarsPerTrain = 6;
constexpr int kExpectedPassengers = 3;

constexpr float kBaseTrainSpeed = 215.0f;
constexpr float kCarWidth = 230.0f;
constexpr float kCarHeight = 135.0f;
constexpr float kCarGap = 18.0f;
constexpr float kWrongSpacingExtraGap = 36.0f;
constexpr float kTrainY = 330.0f;

constexpr const char* kSaveFileName = "platform_inspector_scores.txt";

enum class GameState {
    Title,
    Watching,
    Decision,
    Feedback,
    Paused,
    Report
};

enum class AnomalyType {
    None,
    MissingPassenger,
    ExtraPassenger,
    WrongNumber,
    DuplicateNumber,
    MissingNumber,
    OpenDoor,
    WindowLightOff,
    WrongWindowColor,
    MissingStripe,
    WrongWheel,
    WrongSpacing
};

struct DifficultySettings {
    int carCount;
    int anomalyChance;
    int anomalyTier;
    float trainSpeed;
    float decisionTime;
};

struct SaveData {
    int endlessHighScore;
    int endlessBestRound;
};

struct AudioAssets {
    bool ready;
    Sound menuMusic;
    Sound stationHum;
    Sound startSound;
    Sound decisionBeep;
    Sound correctSound;
    Sound failSound;
};

struct Train {
    float x;
    bool hasAnomaly;
    int anomalyCar;
    int carCount;
    AnomalyType anomalyType;
};

struct Game {
    GameState state;
    GameState pausedFrom;
    SaveData save;
    Train train;
    int score;
    int streak;
    int bestStreak;
    int lives;
    int round;
    int roundsCleared;
    bool lastAnswerCorrect;
    bool lastDecisionTimedOut;
    bool newHighScore;
    bool newBestRound;
    bool quitRequested;
    std::string lastMistakeSummary;
    float feedbackTimer;
    float decisionTimer;
    float worldTime;
    float shakeTimer;
    float flashTimer;
};

int MinInt(int a, int b)
{
    return a < b ? a : b;
}

int MaxInt(int a, int b)
{
    return a > b ? a : b;
}

float ClampFloat(float value, float low, float high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

float RenderScale()
{
    const float scaleX = static_cast<float>(GetScreenWidth()) / static_cast<float>(kScreenWidth);
    const float scaleY = static_cast<float>(GetScreenHeight()) / static_cast<float>(kScreenHeight);
    return scaleX < scaleY ? scaleX : scaleY;
}

Rectangle RenderDestination()
{
    const float scale = RenderScale();
    const float width = static_cast<float>(kScreenWidth) * scale;
    const float height = static_cast<float>(kScreenHeight) * scale;
    return {
        (static_cast<float>(GetScreenWidth()) - width) * 0.5f,
        (static_cast<float>(GetScreenHeight()) - height) * 0.5f,
        width,
        height
    };
}

Vector2 VirtualMousePosition()
{
    const Vector2 mouse = GetMousePosition();
    const Rectangle destination = RenderDestination();
    const float scale = RenderScale();

    if (scale <= 0.0f) {
        return mouse;
    }

    return {
        (mouse.x - destination.x) / scale,
        (mouse.y - destination.y) / scale
    };
}

void ApplyDisplayMode(bool fullscreen)
{
    const int monitor = GetCurrentMonitor();
    const Vector2 monitorPosition = GetMonitorPosition(monitor);

    if (fullscreen) {
        SetWindowState(FLAG_WINDOW_UNDECORATED);
        SetWindowPosition(static_cast<int>(monitorPosition.x), static_cast<int>(monitorPosition.y));
        SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
        return;
    }

    ClearWindowState(FLAG_WINDOW_UNDECORATED);
    SetWindowSize(kScreenWidth, kScreenHeight);
    SetWindowPosition(
        static_cast<int>(monitorPosition.x) + (GetMonitorWidth(monitor) - kScreenWidth) / 2,
        static_cast<int>(monitorPosition.y) + (GetMonitorHeight(monitor) - kScreenHeight) / 2);
}

SaveData LoadSaveData()
{
    SaveData save{};
    std::ifstream file(kSaveFileName);

    if (file.is_open()) {
        file >> save.endlessHighScore;
        file >> save.endlessBestRound;
    }

    save.endlessHighScore = MaxInt(save.endlessHighScore, 0);
    save.endlessBestRound = MaxInt(save.endlessBestRound, 0);
    return save;
}

void SaveSaveData(const SaveData& save)
{
    std::ofstream file(kSaveFileName);
    if (file.is_open()) {
        file << save.endlessHighScore << '\n';
        file << save.endlessBestRound << '\n';
    }
}

Sound LoadMonoSound(std::vector<short>& samples, int sampleRate)
{
    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(samples.size());
    wave.sampleRate = static_cast<unsigned int>(sampleRate);
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples.data();
    return LoadSoundFromWave(wave);
}

Sound CreateToneSound(float frequency, float seconds, float volume, bool fadeOut)
{
    constexpr int sampleRate = 44100;
    const int frameCount = static_cast<int>(static_cast<float>(sampleRate) * seconds);
    std::vector<short> samples(static_cast<std::size_t>(frameCount));

    for (int i = 0; i < frameCount; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const float envelope = fadeOut ? 1.0f - ClampFloat(t / seconds, 0.0f, 1.0f) : 1.0f;
        const float value = std::sinf(6.2831853f * frequency * t) * volume * envelope;
        samples[static_cast<std::size_t>(i)] = static_cast<short>(value * 32767.0f);
    }

    return LoadMonoSound(samples, sampleRate);
}

float NoteFrequency(int semitoneFromA4)
{
    return 440.0f * std::pow(2.0f, static_cast<float>(semitoneFromA4) / 12.0f);
}

Sound CreateMusicLoop()
{
    constexpr int sampleRate = 44100;
    constexpr float seconds = 6.4f;
    constexpr float beatLength = 0.8f;
    const int frameCount = static_cast<int>(static_cast<float>(sampleRate) * seconds);
    std::vector<short> samples(static_cast<std::size_t>(frameCount));

    const int pattern[8] = {-21, -16, -14, -9, -21, -17, -14, -12};
    constexpr float volume = 0.58f;

    for (int i = 0; i < frameCount; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const int beat = static_cast<int>(t / beatLength) % 8;
        const float local = std::fmod(t, beatLength) / beatLength;
        const float attack = ClampFloat(local / 0.08f, 0.0f, 1.0f);
        const float release = 1.0f - ClampFloat((local - 0.68f) / 0.32f, 0.0f, 1.0f);
        const float envelope = attack * release;

        const float root = NoteFrequency(pattern[beat]);
        const float fifth = root * 1.5f;
        const float octave = root * 2.0f;
        const float shimmer = std::sinf(6.2831853f * octave * t) * 0.24f;
        const float pad = std::sinf(6.2831853f * root * t) * 0.58f + std::sinf(6.2831853f * fifth * t + 0.6f) * 0.34f;
        const float output = ClampFloat((pad + shimmer) * envelope * volume, -0.86f, 0.86f);
        samples[static_cast<std::size_t>(i)] = static_cast<short>(output * 32767.0f);
    }

    return LoadMonoSound(samples, sampleRate);
}

Sound CreateFailSound()
{
    constexpr int sampleRate = 44100;
    constexpr float seconds = 0.62f;
    const int frameCount = static_cast<int>(static_cast<float>(sampleRate) * seconds);
    std::vector<short> samples(static_cast<std::size_t>(frameCount));

    for (int i = 0; i < frameCount; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const float decay = 1.0f - ClampFloat(t / seconds, 0.0f, 1.0f);
        const float wobble = std::sinf(6.2831853f * 11.0f * t) * 34.0f;
        const float buzzA = std::sinf(6.2831853f * (190.0f + wobble) * t) * 0.52f;
        const float buzzB = std::sinf(6.2831853f * (380.0f + wobble) * t) * 0.28f;
        const float edge = std::sinf(6.2831853f * 760.0f * t) * 0.13f;
        const float value = (buzzA + buzzB + edge) * decay * 0.82f;
        samples[static_cast<std::size_t>(i)] = static_cast<short>(ClampFloat(value, -0.95f, 0.95f) * 32767.0f);
    }

    return LoadMonoSound(samples, sampleRate);
}

AudioAssets LoadAudioAssets()
{
    AudioAssets audio{};
    InitAudioDevice();
    audio.ready = IsAudioDeviceReady();

    if (!audio.ready) {
        return audio;
    }

    audio.menuMusic = CreateMusicLoop();
    audio.stationHum = CreateToneSound(96.0f, 2.8f, 0.24f, false);
    audio.startSound = CreateToneSound(520.0f, 0.25f, 0.46f, true);
    audio.decisionBeep = CreateToneSound(720.0f, 0.16f, 0.38f, true);
    audio.correctSound = CreateToneSound(940.0f, 0.22f, 0.46f, true);
    audio.failSound = CreateFailSound();

    SetSoundVolume(audio.menuMusic, 1.00f);
    SetSoundVolume(audio.stationHum, 0.18f);
    SetSoundVolume(audio.startSound, 0.85f);
    SetSoundVolume(audio.decisionBeep, 0.78f);
    SetSoundVolume(audio.correctSound, 0.85f);
    SetSoundVolume(audio.failSound, 0.95f);
    return audio;
}

void UnloadAudioAssets(AudioAssets& audio)
{
    if (!audio.ready) {
        return;
    }

    UnloadSound(audio.menuMusic);
    UnloadSound(audio.stationHum);
    UnloadSound(audio.startSound);
    UnloadSound(audio.decisionBeep);
    UnloadSound(audio.correctSound);
    UnloadSound(audio.failSound);
    CloseAudioDevice();
    audio.ready = false;
}

DifficultySettings DifficultyForRound(int round)
{
    DifficultySettings settings{};
    settings.carCount = 3;
    settings.anomalyChance = 62;
    settings.anomalyTier = 1;
    settings.trainSpeed = kBaseTrainSpeed;
    settings.decisionTime = 5.4f;

    if (round >= 3) {
        settings.carCount = 4;
        settings.anomalyTier = 2;
        settings.anomalyChance = 60;
        settings.decisionTime = 4.7f;
    }

    if (round >= 5) {
        settings.anomalyTier = 3;
        settings.trainSpeed += 38.0f;
        settings.decisionTime = 4.1f;
    }

    if (round >= 7) {
        settings.carCount = 5;
        settings.anomalyChance = 56;
        settings.trainSpeed += 70.0f;
        settings.decisionTime = 3.6f;
    }

    if (round >= 10) {
        settings.carCount = kMaxCarsPerTrain;
        settings.anomalyTier = 4;
        settings.anomalyChance = 52;
        settings.trainSpeed += 105.0f;
        settings.decisionTime = 3.1f;
    }

    if (round >= 14) {
        settings.anomalyTier = 5;
        settings.anomalyChance = 49;
        settings.trainSpeed += 135.0f;
        settings.decisionTime = 2.65f;
    }

    const int lateRamp = MinInt(round - 1, 24);
    settings.trainSpeed += static_cast<float>(lateRamp) * 10.0f;
    settings.decisionTime = ClampFloat(settings.decisionTime - static_cast<float>(MaxInt(round - 15, 0)) * 0.04f, 2.15f, 5.4f);
    return settings;
}

float TrainWidth(const Train& train)
{
    float width = static_cast<float>(train.carCount) * kCarWidth;
    width += static_cast<float>(train.carCount - 1) * kCarGap;

    if (train.hasAnomaly && train.anomalyType == AnomalyType::WrongSpacing) {
        width += kWrongSpacingExtraGap;
    }

    return width;
}

const char* AnomalyName(AnomalyType type)
{
    switch (type) {
    case AnomalyType::MissingPassenger:
        return "one passenger silhouette was missing";
    case AnomalyType::ExtraPassenger:
        return "an extra passenger silhouette appeared";
    case AnomalyType::WrongNumber:
        return "the car number skipped the sequence";
    case AnomalyType::DuplicateNumber:
        return "the car number duplicated a neighbor";
    case AnomalyType::MissingNumber:
        return "the car number plate was blank";
    case AnomalyType::OpenDoor:
        return "a door was left open";
    case AnomalyType::WindowLightOff:
        return "one window light was out";
    case AnomalyType::WrongWindowColor:
        return "one window had the wrong light color";
    case AnomalyType::MissingStripe:
        return "the lower safety stripe was missing";
    case AnomalyType::WrongWheel:
        return "one wheel was missing";
    case AnomalyType::WrongSpacing:
        return "the spacing between cars was wrong";
    case AnomalyType::None:
    default:
        return "no anomaly";
    }
}

std::string BuildAnomalyReport(const Train& train)
{
    if (!train.hasAnomaly) {
        return "The train was clean.";
    }

    if (train.anomalyType == AnomalyType::WrongSpacing) {
        return "The spacing before car " + std::to_string(train.anomalyCar + 1) + " was too wide.";
    }

    return "Car " + std::to_string(train.anomalyCar + 1) + ": " + AnomalyName(train.anomalyType) + ".";
}

void AddAnomaly(AnomalyType list[], int& count, int capacity, AnomalyType type)
{
    if (count < capacity) {
        list[count] = type;
        count += 1;
    }
}

AnomalyType RandomAnomalyForRound(int round)
{
    const DifficultySettings settings = DifficultyForRound(round);
    constexpr int kCapacity = 16;
    AnomalyType available[kCapacity]{};
    int count = 0;

    AddAnomaly(available, count, kCapacity, AnomalyType::MissingPassenger);

    if (settings.anomalyTier >= 2) {
        AddAnomaly(available, count, kCapacity, AnomalyType::ExtraPassenger);
        AddAnomaly(available, count, kCapacity, AnomalyType::WrongNumber);
    }

    if (settings.anomalyTier >= 3) {
        AddAnomaly(available, count, kCapacity, AnomalyType::DuplicateNumber);
        AddAnomaly(available, count, kCapacity, AnomalyType::MissingNumber);
        AddAnomaly(available, count, kCapacity, AnomalyType::OpenDoor);
    }

    if (settings.anomalyTier >= 4) {
        AddAnomaly(available, count, kCapacity, AnomalyType::WindowLightOff);
        AddAnomaly(available, count, kCapacity, AnomalyType::WrongWindowColor);
        AddAnomaly(available, count, kCapacity, AnomalyType::MissingStripe);
    }

    if (settings.anomalyTier >= 5) {
        AddAnomaly(available, count, kCapacity, AnomalyType::WrongWheel);
        AddAnomaly(available, count, kCapacity, AnomalyType::WrongSpacing);
    }

    const int choice = GetRandomValue(0, count - 1);
    return available[choice];
}

Train CreateTrain(int round)
{
    const DifficultySettings settings = DifficultyForRound(round);

    Train train{};
    train.carCount = settings.carCount;
    train.x = static_cast<float>(kScreenWidth) + 70.0f;
    train.hasAnomaly = GetRandomValue(0, 99) < settings.anomalyChance;
    train.anomalyType = train.hasAnomaly ? RandomAnomalyForRound(round) : AnomalyType::None;

    if (train.hasAnomaly && train.anomalyType == AnomalyType::WrongSpacing) {
        train.anomalyCar = GetRandomValue(1, train.carCount - 1);
    } else {
        train.anomalyCar = train.hasAnomaly ? GetRandomValue(0, train.carCount - 1) : -1;
    }

    return train;
}

void StartRun(Game& game, AudioAssets& audio)
{
    game.state = GameState::Watching;
    game.pausedFrom = GameState::Watching;
    game.score = 0;
    game.streak = 0;
    game.bestStreak = 0;
    game.lives = kLivesStart;
    game.round = 1;
    game.roundsCleared = 0;
    game.train = CreateTrain(game.round);
    game.lastAnswerCorrect = false;
    game.lastDecisionTimedOut = false;
    game.newHighScore = false;
    game.newBestRound = false;
    game.quitRequested = false;
    game.lastMistakeSummary = "No mistakes recorded.";
    game.feedbackTimer = 0.0f;
    game.decisionTimer = DifficultyForRound(game.round).decisionTime;
    game.shakeTimer = 0.35f;
    game.flashTimer = 0.0f;

    if (audio.ready) {
        PlaySound(audio.startSound);
    }
}

void StartNextRound(Game& game)
{
    game.round += 1;
    game.state = GameState::Watching;
    game.pausedFrom = GameState::Watching;
    game.train = CreateTrain(game.round);
    game.lastDecisionTimedOut = false;
    game.decisionTimer = DifficultyForRound(game.round).decisionTime;
    game.shakeTimer = 0.25f;
}

void EnterDecision(Game& game, AudioAssets& audio)
{
    game.state = GameState::Decision;
    game.decisionTimer = DifficultyForRound(game.round).decisionTime;
    if (audio.ready) {
        PlaySound(audio.decisionBeep);
    }
}

void FinishRun(Game& game)
{
    game.roundsCleared = MaxInt(game.round - 1, 0);
    game.newHighScore = false;
    game.newBestRound = false;

    if (game.score > game.save.endlessHighScore) {
        game.save.endlessHighScore = game.score;
        game.newHighScore = true;
    }
    if (game.roundsCleared > game.save.endlessBestRound) {
        game.save.endlessBestRound = game.roundsCleared;
        game.newBestRound = true;
    }

    SaveSaveData(game.save);
    game.state = GameState::Report;
    game.flashTimer = 0.0f;
}

std::string BuildMistakeSummary(const Game& game, bool playerFlagged, bool timedOut)
{
    if (timedOut) {
        if (game.train.hasAnomaly) {
            return "Timed out. Correct call was FLAG: " + BuildAnomalyReport(game.train);
        }
        return "Timed out. Correct call was CLEAR: the train was clean.";
    }

    if (playerFlagged && !game.train.hasAnomaly) {
        return "Flagged a clean train.";
    }

    if (!playerFlagged && game.train.hasAnomaly) {
        return "Cleared an anomalous train. " + BuildAnomalyReport(game.train);
    }

    return "Incorrect inspection.";
}

void ResolveDecision(Game& game, AudioAssets& audio, bool playerFlagged, bool timedOut)
{
    game.lastDecisionTimedOut = timedOut;
    game.lastAnswerCorrect = !timedOut && (playerFlagged == game.train.hasAnomaly);

    if (game.lastAnswerCorrect) {
        game.streak += 1;
        game.bestStreak = MaxInt(game.bestStreak, game.streak);

        const int timeBonus = static_cast<int>(game.decisionTimer * 20.0f);
        const int anomalyBonus = game.train.hasAnomaly ? 45 : 25;
        const int tierBonus = DifficultyForRound(game.round).anomalyTier * 10;
        game.score += 100 + (game.streak * 25) + timeBonus + anomalyBonus + tierBonus;
        game.roundsCleared = game.round;
        game.flashTimer = 0.18f;
        if (audio.ready) {
            PlaySound(audio.correctSound);
        }
    } else {
        game.streak = 0;
        game.lives -= 1;
        game.lastMistakeSummary = BuildMistakeSummary(game, playerFlagged, timedOut);
        game.flashTimer = 0.28f;
        if (audio.ready) {
            PlaySound(audio.failSound);
        }
    }

    game.feedbackTimer = 1.45f;
    game.state = GameState::Feedback;
}

bool CanPause(GameState state)
{
    return state == GameState::Watching || state == GameState::Decision || state == GameState::Feedback;
}

Rectangle ResumeButtonBounds()
{
    return {400.0f, 320.0f, 300.0f, 54.0f};
}

Rectangle MainMenuButtonBounds()
{
    return {400.0f, 392.0f, 300.0f, 54.0f};
}

Rectangle QuitApplicationButtonBounds()
{
    return {400.0f, 464.0f, 300.0f, 54.0f};
}

bool WasButtonPressed(Rectangle bounds)
{
    return IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(VirtualMousePosition(), bounds);
}

void ResumeGame(Game& game)
{
    game.state = game.pausedFrom;
}

void QuitToTitle(Game& game)
{
    game.state = GameState::Title;
    game.pausedFrom = GameState::Title;
}

void RequestQuit(Game& game)
{
    game.quitRequested = true;
}

void UpdateGame(Game& game, AudioAssets& audio, float dt)
{
    game.worldTime += dt;

    if (game.state != GameState::Paused) {
        game.shakeTimer = ClampFloat(game.shakeTimer - dt, 0.0f, 10.0f);
        game.flashTimer = ClampFloat(game.flashTimer - dt, 0.0f, 10.0f);
    }

    if (game.state == GameState::Paused) {
        if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || WasButtonPressed(ResumeButtonBounds())) {
            ResumeGame(game);
        }
        if (IsKeyPressed(KEY_M) || WasButtonPressed(MainMenuButtonBounds())) {
            QuitToTitle(game);
        }
        if (IsKeyPressed(KEY_Q) || WasButtonPressed(QuitApplicationButtonBounds())) {
            RequestQuit(game);
        }
        return;
    }

    if (CanPause(game.state) && (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE))) {
        game.pausedFrom = game.state;
        game.state = GameState::Paused;
        return;
    }

    switch (game.state) {
    case GameState::Title:
        if (IsKeyPressed(KEY_Q)) {
            RequestQuit(game);
            break;
        }
        if (IsKeyPressed(KEY_SPACE)) {
            StartRun(game, audio);
        }
        break;

    case GameState::Watching:
        game.train.x -= DifficultyForRound(game.round).trainSpeed * dt;
        if (game.train.x + TrainWidth(game.train) < -90.0f) {
            EnterDecision(game, audio);
        }
        break;

    case GameState::Decision:
        if (IsKeyPressed(KEY_A)) {
            ResolveDecision(game, audio, false, false);
            break;
        }
        if (IsKeyPressed(KEY_D)) {
            ResolveDecision(game, audio, true, false);
            break;
        }

        game.decisionTimer -= dt;
        if (game.decisionTimer <= 0.0f) {
            game.decisionTimer = 0.0f;
            ResolveDecision(game, audio, false, true);
        }
        break;

    case GameState::Feedback:
        game.feedbackTimer -= dt;
        if (game.feedbackTimer <= 0.0f) {
            if (game.lives <= 0) {
                FinishRun(game);
            } else {
                StartNextRound(game);
            }
        }
        break;

    case GameState::Report:
        if (IsKeyPressed(KEY_Q)) {
            RequestQuit(game);
            break;
        }
        if (IsKeyPressed(KEY_SPACE)) {
            StartRun(game, audio);
        }
        if (IsKeyPressed(KEY_M)) {
            QuitToTitle(game);
        }
        break;

    case GameState::Paused:
        break;
    }
}

void UpdateAudioLoops(const Game& game, AudioAssets& audio)
{
    if (!audio.ready) {
        return;
    }

    const bool shouldHum = game.state == GameState::Title || game.state == GameState::Report || game.state == GameState::Paused;

    if (!IsSoundPlaying(audio.menuMusic)) {
        PlaySound(audio.menuMusic);
    }

    if (shouldHum && !IsSoundPlaying(audio.stationHum)) {
        PlaySound(audio.stationHum);
    } else if (!shouldHum && IsSoundPlaying(audio.stationHum)) {
        StopSound(audio.stationHum);
    }

}

void DrawCenteredText(const char* text, int y, int fontSize, Color color)
{
    const int textWidth = MeasureText(text, fontSize);
    DrawText(text, (kScreenWidth - textWidth) / 2, y, fontSize, color);
}

void DrawTextCenteredInRect(const char* text, Rectangle bounds, int fontSize, Color color)
{
    const int textWidth = MeasureText(text, fontSize);
    const int x = static_cast<int>(bounds.x + (bounds.width - static_cast<float>(textWidth)) / 2.0f);
    const int y = static_cast<int>(bounds.y + (bounds.height - static_cast<float>(fontSize)) / 2.0f);
    DrawText(text, x, y, fontSize, color);
}

void DrawWrappedText(const std::string& text, int x, int y, int fontSize, int maxChars, Color color)
{
    if (static_cast<int>(text.length()) <= maxChars) {
        DrawText(text.c_str(), x, y, fontSize, color);
        return;
    }

    std::size_t split = text.rfind(' ', static_cast<std::size_t>(maxChars));
    if (split == std::string::npos) {
        split = static_cast<std::size_t>(maxChars);
    }

    std::string firstLine = text.substr(0, split);
    std::string secondLine = text.substr(split + 1);
    if (static_cast<int>(secondLine.length()) > maxChars) {
        secondLine = secondLine.substr(0, static_cast<std::size_t>(maxChars - 3)) + "...";
    }

    DrawText(firstLine.c_str(), x, y, fontSize, color);
    DrawText(secondLine.c_str(), x, y + fontSize + 6, fontSize, color);
}

void DrawPanel(Rectangle bounds, Color fill, Color outline)
{
    DrawRectangleRounded(bounds, 0.04f, 8, fill);
    DrawRectangleLinesEx(bounds, 2.0f, outline);
}

void DrawMenuButton(Rectangle bounds, const char* label)
{
    const bool hovering = CheckCollisionPointRec(VirtualMousePosition(), bounds);
    const Color fill = hovering ? Color{51, 62, 78, 255} : Color{34, 42, 54, 255};
    const Color outline = hovering ? Color{230, 201, 89, 255} : Color{104, 122, 139, 255};

    DrawPanel(bounds, fill, outline);
    DrawTextCenteredInRect(label, bounds, 24, {217, 232, 221, 255});
}

void DrawAtmosphere(float time)
{
    for (int i = 0; i < 36; ++i) {
        const float baseX = static_cast<float>((i * 97) % kScreenWidth);
        const float baseY = static_cast<float>((i * 53) % 500);
        const float drift = std::fmod(time * (18.0f + static_cast<float>(i % 7) * 4.0f), static_cast<float>(kScreenWidth + 80));
        const float x = std::fmod(baseX + drift, static_cast<float>(kScreenWidth + 80)) - 40.0f;
        const float y = baseY + std::sinf(time * 0.7f + static_cast<float>(i)) * 7.0f;
        const int alpha = 28 + (i % 4) * 10;
        DrawRectangle(static_cast<int>(x), static_cast<int>(y), 2, 12, {117, 142, 151, static_cast<unsigned char>(alpha)});
    }
}

void DrawPlatform(float time)
{
    ClearBackground({8, 10, 15, 255});

    const bool flicker = std::sinf(time * 4.6f) + std::sinf(time * 13.0f) > 1.55f;
    const Color lightColor = flicker ? Color{178, 174, 130, 255} : Color{230, 201, 89, 255};

    DrawRectangle(0, 0, kScreenWidth, kScreenHeight, {8, 10, 15, 255});
    DrawRectangle(0, 500, kScreenWidth, 200, {27, 30, 37, 255});
    DrawRectangle(0, 492, kScreenWidth, 8, lightColor);

    for (int y = 92; y < 170; y += 18) {
        const int offset = ((y / 18) % 2) * 42;
        for (int x = -offset; x < kScreenWidth; x += 84) {
            DrawRectangleLines(x, y, 84, 18, {44, 33, 37, 120});
        }
    }

    for (int i = 0; i < 15; ++i) {
        const int x = i * 82;
        DrawRectangle(x, 590, 48, 5, {51, 54, 62, 255});
    }

    DrawRectangle(0, 170, kScreenWidth, 12, {31, 34, 42, 255});
    for (int x = 70; x < kScreenWidth; x += 150) {
        DrawRectangle(x, 90, 12, 395, {36, 39, 48, 255});
        DrawCircle(x + 6, 178, 18, {230, 201, 89, 38});
        DrawRectangle(x - 8, 178, 28, 5, {87, 96, 108, 255});
        DrawRectangle(x - 4, 95, 20, 8, {112, 82, 54, 255});
    }

    DrawAtmosphere(time);

    DrawRectangleRounded({30.0f, 28.0f, 245.0f, 42.0f}, 0.08f, 8, {18, 24, 32, 230});
    DrawRectangleLinesEx({30.0f, 28.0f, 245.0f, 42.0f}, 2.0f, {230, 201, 89, 255});
    DrawText("PLATFORM 9 3/4", 46, 39, 24, {217, 232, 221, 255});
    DrawText("Check passengers, numbers, lights, doors, wheels, and spacing.", 36, 68, 20, {135, 151, 154, 255});
}

void DrawPassengerSilhouette(float x, float y, float scale)
{
    DrawCircleV({x, y}, 8.0f * scale, {20, 24, 32, 255});
    DrawRectangleRounded({x - 7.0f * scale, y + 8.0f * scale, 14.0f * scale, 24.0f * scale}, 0.35f, 6, {20, 24, 32, 255});
}

void DrawTrainWindow(float x, float y, Color glass)
{
    DrawRectangleRounded({x - 4.0f, y - 4.0f, 50.0f, 56.0f}, 0.12f, 8, {24, 32, 42, 255});
    DrawRectangleRounded({x, y, 42.0f, 48.0f}, 0.12f, 8, glass);
    DrawRectangle(x + 5.0f, y + 5.0f, 28.0f, 5.0f, {217, 249, 246, 62});
    DrawRectangle(x + 5.0f, y + 39.0f, 30.0f, 3.0f, {30, 54, 66, 75});
}

Color WindowColorForCar(int windowIndex, bool lightOff, bool wrongColor)
{
    if (lightOff && windowIndex == 1) {
        return {57, 68, 76, 255};
    }

    if (wrongColor && windowIndex == 2) {
        return {238, 95, 91, 255};
    }

    return {164, 221, 224, 255};
}

int DisplayNumberForCar(int carIndex, const Train& train)
{
    const bool isAnomalyCar = train.hasAnomaly && train.anomalyCar == carIndex;

    if (!isAnomalyCar) {
        return carIndex + 1;
    }

    if (train.anomalyType == AnomalyType::WrongNumber) {
        return carIndex + 3;
    }

    if (train.anomalyType == AnomalyType::DuplicateNumber) {
        return carIndex == 0 ? 2 : carIndex;
    }

    return carIndex + 1;
}

void DrawCar(float x, float y, int carIndex, const Train& train)
{
    const bool isAnomalyCar = train.hasAnomaly && train.anomalyCar == carIndex;
    const bool missingPassenger = isAnomalyCar && train.anomalyType == AnomalyType::MissingPassenger;
    const bool extraPassenger = isAnomalyCar && train.anomalyType == AnomalyType::ExtraPassenger;
    const bool missingNumber = isAnomalyCar && train.anomalyType == AnomalyType::MissingNumber;
    const bool openDoor = isAnomalyCar && train.anomalyType == AnomalyType::OpenDoor;
    const bool lightOff = isAnomalyCar && train.anomalyType == AnomalyType::WindowLightOff;
    const bool wrongWindowColor = isAnomalyCar && train.anomalyType == AnomalyType::WrongWindowColor;
    const bool missingStripe = isAnomalyCar && train.anomalyType == AnomalyType::MissingStripe;
    const bool wrongWheel = isAnomalyCar && train.anomalyType == AnomalyType::WrongWheel;

    const Color carBody = {44, 62, 76, 255};
    const Color carUpper = {58, 82, 96, 255};
    const Color carLower = {30, 40, 52, 255};
    const Color carTrim = {96, 126, 141, 255};
    const Color doorInterior = {230, 201, 89, 255};

    DrawRectangleRounded({x + 8.0f, y + 126.0f, kCarWidth - 16.0f, 26.0f}, 0.2f, 8, {5, 7, 10, 105});
    DrawRectangleRounded({x + 14.0f, y - 10.0f, kCarWidth - 28.0f, 20.0f}, 0.25f, 10, {35, 48, 60, 255});
    DrawRectangleRounded({x, y, kCarWidth, kCarHeight}, 0.08f, 10, carBody);
    DrawRectangleRounded({x + 6.0f, y + 8.0f, kCarWidth - 12.0f, 38.0f}, 0.08f, 8, carUpper);
    DrawRectangleRounded({x + 6.0f, y + 88.0f, kCarWidth - 12.0f, 35.0f}, 0.05f, 8, carLower);
    DrawRectangleLinesEx({x, y, kCarWidth, kCarHeight}, 2.0f, carTrim);
    DrawRectangle(x + 16.0f, y + 13.0f, kCarWidth - 32.0f, 3.0f, {137, 166, 174, 90});
    DrawRectangle(x + 18.0f, y + 117.0f, kCarWidth - 36.0f, 3.0f, {13, 18, 25, 170});

    if (!missingStripe) {
        DrawRectangle(x + 14.0f, y + 104.0f, kCarWidth - 28.0f, 5.0f, {230, 201, 89, 255});
        DrawRectangle(x + 14.0f, y + 110.0f, kCarWidth - 28.0f, 3.0f, {81, 104, 118, 255});
    }

    DrawTrainWindow(x + 20.0f, y + 29.0f, WindowColorForCar(0, lightOff, wrongWindowColor));
    DrawTrainWindow(x + 78.0f, y + 29.0f, WindowColorForCar(1, lightOff, wrongWindowColor));
    DrawTrainWindow(x + 136.0f, y + 29.0f, WindowColorForCar(2, lightOff, wrongWindowColor));

    if (openDoor) {
        DrawRectangleRounded({x + 183.0f, y + 20.0f, 33.0f, 87.0f}, 0.1f, 8, {23, 30, 39, 255});
        DrawRectangleRounded({x + 188.0f, y + 25.0f, 25.0f, 76.0f}, 0.1f, 8, doorInterior);
        DrawRectangleRounded({x + 181.0f, y + 22.0f, 13.0f, 82.0f}, 0.1f, 8, {34, 43, 54, 255});
        DrawRectangle(x + 209.0f, y + 27.0f, 4.0f, 71.0f, {20, 24, 32, 255});
    } else {
        DrawRectangleRounded({x + 186.0f, y + 20.0f, 31.0f, 87.0f}, 0.1f, 8, {24, 32, 42, 255});
        DrawRectangleRounded({x + 190.0f, y + 24.0f, 23.0f, 79.0f}, 0.08f, 8, {34, 43, 54, 255});
        DrawRectangle(x + 201.0f, y + 24.0f, 2.0f, 79.0f, carTrim);
        DrawCircle(static_cast<int>(x + 207.0f), static_cast<int>(y + 64.0f), 2.0f, {230, 201, 89, 255});
    }

    const int passengerCount = missingPassenger ? kExpectedPassengers - 1 : kExpectedPassengers;
    for (int i = 0; i < passengerCount; ++i) {
        const float passengerX = x + 41.0f + static_cast<float>(i) * 58.0f;
        DrawPassengerSilhouette(passengerX, y + 47.0f, 0.9f);
    }

    if (extraPassenger) {
        DrawPassengerSilhouette(x + 201.0f, y + 47.0f, 0.72f);
    }

    DrawRectangleRounded({x + 32.0f, y + 121.0f, 160.0f, 16.0f}, 0.2f, 8, {18, 24, 32, 255});
    DrawCircleV({x + 52.0f, y + 138.0f}, 17.0f, {8, 11, 16, 255});
    DrawCircleV({x + 52.0f, y + 138.0f}, 7.0f, {74, 91, 105, 255});
    if (!wrongWheel) {
        DrawCircleV({x + 174.0f, y + 138.0f}, 17.0f, {8, 11, 16, 255});
        DrawCircleV({x + 174.0f, y + 138.0f}, 7.0f, {74, 91, 105, 255});
    }

    DrawRectangleRounded({x + 8.0f, y + 7.0f, 46.0f, 29.0f}, 0.08f, 8, {18, 24, 32, 255});
    DrawRectangleLinesEx({x + 8.0f, y + 7.0f, 46.0f, 29.0f}, 1.0f, {81, 104, 118, 255});
    if (!missingNumber) {
        DrawText(TextFormat("%02i", DisplayNumberForCar(carIndex, train)), static_cast<int>(x + 13.0f), static_cast<int>(y + 10.0f), 20, {217, 232, 221, 255});
    }
}

float GapBeforeCar(const Train& train, int carIndex)
{
    if (train.hasAnomaly && train.anomalyType == AnomalyType::WrongSpacing && train.anomalyCar == carIndex) {
        return kCarGap + kWrongSpacingExtraGap;
    }
    return kCarGap;
}

void DrawTrain(const Train& train)
{
    float carX = train.x;
    for (int i = 0; i < train.carCount; ++i) {
        if (i > 0) {
            const float gapStart = carX;
            const float gap = GapBeforeCar(train, i);
            carX += gap;
            DrawRectangleRounded({gapStart + 4.0f, kTrainY + 87.0f, gap - 8.0f, 12.0f}, 0.3f, 6, {18, 24, 32, 255});
            DrawRectangle(gapStart + 2.0f, kTrainY + 128.0f, gap - 4.0f, 4.0f, {74, 91, 105, 255});
        }

        DrawCar(carX, kTrainY, i, train);
        carX += kCarWidth;
    }
}

void DrawHud(const Game& game)
{
    DrawText(TextFormat("Round %i", game.round), 36, 620, 23, {217, 232, 221, 255});
    DrawText(TextFormat("Score %i", game.score), 190, 620, 23, {217, 232, 221, 255});
    DrawText(TextFormat("Streak %i", game.streak), 360, 620, 23, {217, 232, 221, 255});
    DrawText(TextFormat("Mistakes %i/1", kLivesStart - game.lives), 520, 620, 23, {217, 232, 221, 255});
    DrawText("P/Esc Pause", 720, 620, 23, {135, 151, 154, 255});
}

void DrawTitle(const Game& game)
{
    DrawPlatform(game.worldTime);
    DrawPanel({190.0f, 160.0f, 720.0f, 350.0f}, {13, 17, 24, 235}, {74, 88, 104, 255});

    DrawCenteredText("PLATFORM INSPECTOR", 202, 44, {217, 232, 221, 255});
    DrawCenteredText("One mistake. Endless trains.", 272, 24, {164, 221, 224, 255});
    DrawCenteredText("Spot broken rules before you clear the train.", 304, 22, {164, 221, 224, 255});
    DrawCenteredText("Passengers | Numbers | Lights | Doors | Wheels | Spacing", 334, 20, {164, 221, 224, 255});

    DrawCenteredText("SPACE - Start Endless Inspection", 396, 26, {230, 201, 89, 255});
    DrawCenteredText(TextFormat("High Score: %i   Best Round: %i", game.save.endlessHighScore, game.save.endlessBestRound), 456, 21, {217, 232, 221, 255});
    DrawCenteredText("F11 = fullscreen     Q = quit", 486, 18, {135, 151, 154, 255});
}

void DrawTimerBar(const Game& game)
{
    const float maxTime = DifficultyForRound(game.round).decisionTime;
    const float fill = maxTime > 0.0f ? ClampFloat(game.decisionTimer / maxTime, 0.0f, 1.0f) : 0.0f;
    const Rectangle bar = {350.0f, 585.0f, 400.0f, 16.0f};

    DrawRectangleRec(bar, {36, 42, 54, 255});
    DrawRectangleRec({bar.x, bar.y, bar.width * fill, bar.height}, fill < 0.3f ? Color{238, 95, 91, 255} : Color{230, 201, 89, 255});
    DrawRectangleLinesEx(bar, 2.0f, {104, 122, 139, 255});
}

void DrawDecisionPrompt(const Game& game)
{
    DrawRectangle(0, 530, kScreenWidth, 170, {16, 19, 27, 255});
    DrawCenteredText("Inspection decision", 546, 28, {217, 232, 221, 255});
    DrawTimerBar(game);
    DrawCenteredText(TextFormat("Time left: %.1f", game.decisionTimer), 610, 23, {238, 95, 91, 255});
    DrawCenteredText("A = CLEAR     D = FLAG", 640, 32, {230, 201, 89, 255});
    DrawCenteredText("Clear only if every car obeyed all inspection rules.", 678, 18, {135, 151, 154, 255});
}

void DrawFeedback(const Game& game)
{
    const char* resultText = game.lastDecisionTimedOut ? "Timed out" : (game.lastAnswerCorrect ? "Correct inspection" : "Missed inspection");
    const Color resultColor = game.lastAnswerCorrect ? Color{96, 224, 141, 255} : Color{238, 95, 91, 255};

    DrawRectangle(0, 530, kScreenWidth, 170, {16, 19, 27, 255});
    DrawCenteredText(resultText, 558, 38, resultColor);

    if (game.lastAnswerCorrect) {
        DrawCenteredText(game.train.hasAnomaly ? BuildAnomalyReport(game.train).c_str() : "The train was clean.", 620, 22, {217, 232, 221, 255});
    } else {
        DrawCenteredText(game.lastMistakeSummary.c_str(), 620, 20, {217, 232, 221, 255});
    }
}

void DrawReport(const Game& game)
{
    DrawPlatform(game.worldTime);
    DrawPanel({220.0f, 134.0f, 660.0f, 450.0f}, {13, 17, 24, 240}, {104, 122, 139, 255});

    DrawCenteredText("ENDLESS REPORT", 184, 44, {217, 232, 221, 255});

    DrawText(TextFormat("Rounds cleared: %i", game.roundsCleared), 310, 286, 24, {217, 232, 221, 255});
    DrawText(TextFormat("Final score: %i", game.score), 310, 322, 24, {217, 232, 221, 255});
    DrawText(TextFormat("Best streak: %i", game.bestStreak), 310, 358, 24, {217, 232, 221, 255});
    DrawText(TextFormat("High score: %i", game.save.endlessHighScore), 310, 394, 24, game.newHighScore ? Color{230, 201, 89, 255} : Color{217, 232, 221, 255});
    DrawText(TextFormat("Best round: %i", game.save.endlessBestRound), 310, 430, 24, game.newBestRound ? Color{230, 201, 89, 255} : Color{217, 232, 221, 255});

    if (game.newHighScore || game.newBestRound) {
        DrawText("New station record.", 310, 466, 21, {230, 201, 89, 255});
    }

    DrawText("Report note:", 310, 504, 20, {135, 151, 154, 255});
    DrawWrappedText(game.lastMistakeSummary, 310, 530, 18, 64, {217, 232, 221, 255});
    DrawCenteredText("SPACE = retry     M = main menu     Q = quit", 610, 21, {230, 201, 89, 255});
}

void DrawPaused()
{
    DrawRectangle(0, 0, kScreenWidth, kScreenHeight, {8, 10, 15, 255});
    DrawCenteredText("INSPECTION PAUSED", 204, 48, {217, 232, 221, 255});
    DrawCenteredText("The platform feed is hidden while paused.", 276, 24, {135, 151, 154, 255});

    DrawMenuButton(ResumeButtonBounds(), "Resume");
    DrawMenuButton(MainMenuButtonBounds(), "Quit to Main Menu");
    DrawMenuButton(QuitApplicationButtonBounds(), "Quit Application");

    DrawCenteredText("R/P/Esc = Resume     M = Main Menu     Q = Quit", 560, 21, {230, 201, 89, 255});
}

void DrawFlashOverlay(const Game& game)
{
    if (game.flashTimer <= 0.0f) {
        return;
    }

    const unsigned char alpha = static_cast<unsigned char>(ClampFloat(game.flashTimer * 180.0f, 0.0f, 46.0f));
    const Color flash = game.lastAnswerCorrect ? Color{96, 224, 141, alpha} : Color{238, 95, 91, alpha};
    DrawRectangle(0, 0, kScreenWidth, kScreenHeight, flash);
}

void DrawGame(const Game& game)
{
    if (game.state == GameState::Title) {
        DrawTitle(game);
        return;
    }

    if (game.state == GameState::Report) {
        DrawReport(game);
        return;
    }

    if (game.state == GameState::Paused) {
        DrawPaused();
        return;
    }

    const float shake = game.shakeTimer > 0.0f ? std::sinf(game.worldTime * 95.0f) * 2.5f : 0.0f;
    Camera2D camera{};
    camera.offset = {shake, 0.0f};
    camera.target = {0.0f, 0.0f};
    camera.rotation = 0.0f;
    camera.zoom = 1.0f;

    BeginMode2D(camera);
    DrawPlatform(game.worldTime);
    DrawTrain(game.train);
    EndMode2D();

    DrawHud(game);

    if (game.state == GameState::Decision) {
        DrawDecisionPrompt(game);
    }

    if (game.state == GameState::Feedback) {
        DrawFeedback(game);
    }

    DrawFlashOverlay(game);
}

void DrawFrame(RenderTexture2D target, const Game& game)
{
    BeginTextureMode(target);
    ClearBackground(BLACK);
    DrawGame(game);
    EndTextureMode();

    const Rectangle source = {
        0.0f,
        0.0f,
        static_cast<float>(target.texture.width),
        -static_cast<float>(target.texture.height)
    };

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(target.texture, source, RenderDestination(), {0.0f, 0.0f}, 0.0f, WHITE);
    EndDrawing();
}

} // namespace

int main()
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(kScreenWidth, kScreenHeight, "Platform Inspector");
    SetWindowMinSize(kMinWindowWidth, kMinWindowHeight);
    SetTargetFPS(60);
    SetExitKey(0);
    SetRandomSeed(static_cast<unsigned int>(std::time(nullptr)));
    bool fullscreen = true;
    ApplyDisplayMode(fullscreen);

    Game game{};
    game.state = GameState::Title;
    game.pausedFrom = GameState::Title;
    game.save = LoadSaveData();
    game.train = CreateTrain(1);
    game.score = 0;
    game.streak = 0;
    game.bestStreak = 0;
    game.lives = kLivesStart;
    game.round = 1;
    game.roundsCleared = 0;
    game.lastAnswerCorrect = false;
    game.lastDecisionTimedOut = false;
    game.newHighScore = false;
    game.newBestRound = false;
    game.quitRequested = false;
    game.lastMistakeSummary = "No mistakes recorded.";
    game.feedbackTimer = 0.0f;
    game.decisionTimer = DifficultyForRound(game.round).decisionTime;
    game.worldTime = 0.0f;
    game.shakeTimer = 0.0f;
    game.flashTimer = 0.0f;

    AudioAssets audio = LoadAudioAssets();
    RenderTexture2D frame = LoadRenderTexture(kScreenWidth, kScreenHeight);
    SetTextureFilter(frame.texture, TEXTURE_FILTER_POINT);

    while (!WindowShouldClose() && !game.quitRequested) {
        const float dt = GetFrameTime();

        if (IsKeyPressed(KEY_F11)) {
            fullscreen = !fullscreen;
            ApplyDisplayMode(fullscreen);
        }

        UpdateGame(game, audio, dt);
        UpdateAudioLoops(game, audio);

        DrawFrame(frame, game);
    }

    UnloadRenderTexture(frame);
    UnloadAudioAssets(audio);
    CloseWindow();
    return 0;
}
