#include "raylib.h"

#include <ctime>

namespace {

constexpr int kScreenWidth = 1100;
constexpr int kScreenHeight = 700;

constexpr int kLivesStart = 3;
constexpr int kCarsPerTrain = 3;
constexpr int kExpectedPassengers = 3;

constexpr float kTrainSpeed = 230.0f;
constexpr float kCarWidth = 230.0f;
constexpr float kCarHeight = 135.0f;
constexpr float kCarGap = 18.0f;
constexpr float kTrainY = 330.0f;

enum class GameState {
    Title,
    Watching,
    Decision,
    Feedback,
    GameOver
};

struct Train {
    float x;
    bool hasAnomaly;
    int anomalyCar;
};

struct Game {
    GameState state;
    Train train;
    int score;
    int streak;
    int lives;
    int round;
    bool lastAnswerCorrect;
    float feedbackTimer;
};

float TrainWidth()
{
    return (kCarsPerTrain * kCarWidth) + ((kCarsPerTrain - 1) * kCarGap);
}

Train CreateTrain()
{
    Train train{};
    train.x = static_cast<float>(kScreenWidth) + 70.0f;
    train.hasAnomaly = GetRandomValue(0, 99) < 50;
    train.anomalyCar = train.hasAnomaly ? GetRandomValue(0, kCarsPerTrain - 1) : -1;
    return train;
}

void StartNewRun(Game& game)
{
    game.state = GameState::Watching;
    game.train = CreateTrain();
    game.score = 0;
    game.streak = 0;
    game.lives = kLivesStart;
    game.round = 1;
    game.lastAnswerCorrect = false;
    game.feedbackTimer = 0.0f;
}

void StartNextRound(Game& game)
{
    game.state = GameState::Watching;
    game.train = CreateTrain();
    game.round += 1;
}

void ResolveDecision(Game& game, bool playerFlagged)
{
    game.lastAnswerCorrect = playerFlagged == game.train.hasAnomaly;

    if (game.lastAnswerCorrect) {
        game.streak += 1;
        game.score += 100 + (game.streak * 25);
    } else {
        game.streak = 0;
        game.lives -= 1;
    }

    game.feedbackTimer = 1.25f;
    game.state = game.lives <= 0 ? GameState::GameOver : GameState::Feedback;
}

void UpdateGame(Game& game, float dt)
{
    switch (game.state) {
    case GameState::Title:
        if (IsKeyPressed(KEY_SPACE)) {
            StartNewRun(game);
        }
        break;

    case GameState::Watching:
        game.train.x -= kTrainSpeed * dt;
        if (game.train.x + TrainWidth() < -90.0f) {
            game.state = GameState::Decision;
        }
        break;

    case GameState::Decision:
        if (IsKeyPressed(KEY_A)) {
            ResolveDecision(game, false);
        }
        if (IsKeyPressed(KEY_D)) {
            ResolveDecision(game, true);
        }
        break;

    case GameState::Feedback:
        game.feedbackTimer -= dt;
        if (game.feedbackTimer <= 0.0f) {
            StartNextRound(game);
        }
        break;

    case GameState::GameOver:
        if (IsKeyPressed(KEY_SPACE)) {
            StartNewRun(game);
        }
        break;
    }
}

void DrawCenteredText(const char* text, int y, int fontSize, Color color)
{
    const int textWidth = MeasureText(text, fontSize);
    DrawText(text, (kScreenWidth - textWidth) / 2, y, fontSize, color);
}

void DrawPlatform()
{
    ClearBackground({10, 12, 18, 255});

    DrawRectangle(0, 0, kScreenWidth, kScreenHeight, {10, 12, 18, 255});
    DrawRectangle(0, 500, kScreenWidth, 200, {28, 30, 36, 255});
    DrawRectangle(0, 492, kScreenWidth, 8, {230, 201, 89, 255});

    for (int i = 0; i < 15; ++i) {
        const int x = i * 82;
        DrawRectangle(x, 590, 48, 5, {51, 54, 62, 255});
    }

    DrawRectangle(0, 170, kScreenWidth, 12, {31, 34, 42, 255});
    for (int x = 70; x < kScreenWidth; x += 150) {
        DrawRectangle(x, 90, 12, 395, {36, 39, 48, 255});
    }

    DrawText("PLATFORM 04", 36, 34, 28, {217, 232, 221, 255});
    DrawText("Every normal car has exactly 3 passenger silhouettes.", 36, 68, 20, {135, 151, 154, 255});
}

void DrawPassengerSilhouette(float x, float y, float scale)
{
    DrawCircleV({x, y}, 8.0f * scale, {20, 24, 32, 255});
    DrawRectangleRounded({x - 7.0f * scale, y + 8.0f * scale, 14.0f * scale, 24.0f * scale}, 0.35f, 6, {20, 24, 32, 255});
}

void DrawCar(float x, float y, int carIndex, bool anomalyCar)
{
    const Color carBody = {45, 58, 70, 255};
    const Color carTrim = {81, 104, 118, 255};
    const Color window = {164, 221, 224, 255};
    const Color windowDim = {91, 123, 130, 255};

    DrawRectangleRounded({x, y, kCarWidth, kCarHeight}, 0.08f, 10, carBody);
    DrawRectangleLinesEx({x, y, kCarWidth, kCarHeight}, 2.0f, carTrim);
    DrawRectangle(x + 15.0f, y + 104.0f, kCarWidth - 30.0f, 6.0f, carTrim);

    DrawRectangleRounded({x + 20.0f, y + 28.0f, 42.0f, 48.0f}, 0.12f, 8, window);
    DrawRectangleRounded({x + 78.0f, y + 28.0f, 42.0f, 48.0f}, 0.12f, 8, window);
    DrawRectangleRounded({x + 136.0f, y + 28.0f, 42.0f, 48.0f}, 0.12f, 8, window);

    DrawRectangleRounded({x + 188.0f, y + 21.0f, 27.0f, 83.0f}, 0.1f, 8, {34, 43, 54, 255});
    DrawRectangle(x + 201.0f, y + 21.0f, 2.0f, 83.0f, carTrim);

    const int passengerCount = anomalyCar ? kExpectedPassengers - 1 : kExpectedPassengers;
    for (int i = 0; i < passengerCount; ++i) {
        const float passengerX = x + 41.0f + static_cast<float>(i) * 58.0f;
        DrawPassengerSilhouette(passengerX, y + 47.0f, 0.9f);
    }

    if (anomalyCar) {
        DrawRectangleRounded({x + 136.0f, y + 28.0f, 42.0f, 48.0f}, 0.12f, 8, windowDim);
    }

    DrawCircleV({x + 52.0f, y + 138.0f}, 16.0f, {14, 16, 22, 255});
    DrawCircleV({x + 174.0f, y + 138.0f}, 16.0f, {14, 16, 22, 255});
    DrawText(TextFormat("%02i", carIndex + 1), static_cast<int>(x + 12.0f), static_cast<int>(y + 10.0f), 20, {217, 232, 221, 255});
}

void DrawTrain(const Train& train)
{
    for (int i = 0; i < kCarsPerTrain; ++i) {
        const float carX = train.x + static_cast<float>(i) * (kCarWidth + kCarGap);
        const bool isAnomalyCar = train.hasAnomaly && train.anomalyCar == i;
        DrawCar(carX, kTrainY, i, isAnomalyCar);
    }
}

void DrawHud(const Game& game)
{
    DrawText(TextFormat("Round %i", game.round), 36, 620, 24, {217, 232, 221, 255});
    DrawText(TextFormat("Score %i", game.score), 200, 620, 24, {217, 232, 221, 255});
    DrawText(TextFormat("Streak %i", game.streak), 380, 620, 24, {217, 232, 221, 255});
    DrawText(TextFormat("Lives %i", game.lives), 560, 620, 24, {217, 232, 221, 255});
}

void DrawTitle()
{
    DrawPlatform();
    DrawCenteredText("PLATFORM INSPECTOR", 218, 48, {217, 232, 221, 255});
    DrawCenteredText("Watch the passing train. Normal cars always carry 3 silhouettes.", 296, 24, {164, 221, 224, 255});
    DrawCenteredText("If a train has a missing passenger, flag it. If it looks normal, clear it.", 330, 24, {164, 221, 224, 255});
    DrawCenteredText("Press SPACE to begin your shift.", 404, 28, {230, 201, 89, 255});
}

void DrawDecisionPrompt()
{
    DrawRectangle(0, 530, kScreenWidth, 170, {16, 19, 27, 255});
    DrawCenteredText("Inspection decision", 548, 28, {217, 232, 221, 255});
    DrawCenteredText("A = CLEAR     D = FLAG", 596, 34, {230, 201, 89, 255});
    DrawCenteredText("Clear means every car had 3 passenger silhouettes.", 646, 21, {135, 151, 154, 255});
}

void DrawFeedback(const Game& game)
{
    const char* resultText = game.lastAnswerCorrect ? "Correct inspection" : "Missed inspection";
    const Color resultColor = game.lastAnswerCorrect ? Color{96, 224, 141, 255} : Color{238, 95, 91, 255};

    DrawRectangle(0, 530, kScreenWidth, 170, {16, 19, 27, 255});
    DrawCenteredText(resultText, 570, 38, resultColor);

    if (game.train.hasAnomaly) {
        DrawCenteredText(TextFormat("The anomaly was in car %02i: one passenger silhouette was missing.", game.train.anomalyCar + 1), 624, 22, {217, 232, 221, 255});
    } else {
        DrawCenteredText("The train was clean.", 624, 22, {217, 232, 221, 255});
    }
}

void DrawGameOver(const Game& game)
{
    DrawPlatform();
    DrawCenteredText("SHIFT FAILED", 235, 52, {238, 95, 91, 255});
    DrawCenteredText(TextFormat("Final score: %i", game.score), 318, 30, {217, 232, 221, 255});
    DrawCenteredText("Press SPACE to retry.", 386, 28, {230, 201, 89, 255});
}

void DrawGame(const Game& game)
{
    if (game.state == GameState::Title) {
        DrawTitle();
        return;
    }

    if (game.state == GameState::GameOver) {
        DrawGameOver(game);
        return;
    }

    DrawPlatform();
    DrawTrain(game.train);
    DrawHud(game);

    if (game.state == GameState::Decision) {
        DrawDecisionPrompt();
    }

    if (game.state == GameState::Feedback) {
        DrawFeedback(game);
    }
}

} // namespace

int main()
{
    InitWindow(kScreenWidth, kScreenHeight, "Platform Inspector");
    SetTargetFPS(60);
    SetRandomSeed(static_cast<unsigned int>(std::time(nullptr)));

    Game game{};
    game.state = GameState::Title;
    game.train = CreateTrain();
    game.score = 0;
    game.streak = 0;
    game.lives = kLivesStart;
    game.round = 1;
    game.lastAnswerCorrect = false;
    game.feedbackTimer = 0.0f;

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();
        UpdateGame(game, dt);

        BeginDrawing();
        DrawGame(game);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
