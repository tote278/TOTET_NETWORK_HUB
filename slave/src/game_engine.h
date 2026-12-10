#pragma once
#include "display_model.h"
#include "arcade_games.h"

enum class GameKind : uint8_t { Trail, Loop, Paddle, Bricks, Runner, Orbit, Road, Glide, Stack, Count };
enum class GameState : uint8_t { Off, Menu, Playing, Paused, Over, Won };
enum class GameDirection : uint8_t { Up, Right, Down, Left };

class GameEngine {
    GameState phase=GameState::Off;
    GameKind kind=GameKind::Trail;
    GameDirection heading=GameDirection::Right, nextHeading=GameDirection::Right;
    uint8_t body[256]={}, first=0, food=0;
    uint16_t length=0, points=0, best[2]={}, stepMs=160;
    uint32_t lastStep=0, ended=0, random=1;
    uint8_t difficulty=2;
    uint8_t selected=0, arcadeHigh[ArcadeGames::Count]={};
    ArcadeGames arcade;
    bool isArcade() const { return kind>=GameKind::Paddle; }
    bool occupied(uint8_t cell,bool includeTail) const;
    void placeFood(uint32_t now);
    void step(uint32_t now);
public:
    bool active() const { return phase!=GameState::Off; }
    GameState state() const { return phase; }
    GameKind currentKind() const { return kind; }
    uint8_t headX() const { return body[first]%32; }
    uint8_t headY() const { return body[first]/32; }
    uint16_t score() const { return isArcade() ? arcade.score() : points; }
    uint16_t highScore(GameKind game) const;
    void restoreScores(uint16_t trail,uint16_t loop) { best[0]=trail; best[1]=loop; }
    void restoreArcadeScores(const uint8_t (&scores)[ArcadeGames::Count]);
    void copyArcadeScores(uint8_t (&scores)[ArcadeGames::Count]) const;
    void menu() { phase=GameState::Menu; selected=static_cast<uint8_t>(kind); }
    void exit() { phase=GameState::Off; }
    void start(GameKind game,uint8_t level,uint32_t now);
    void direction(GameDirection value);
    void togglePause(uint32_t now);
    void confirm(uint32_t now);
    bool key(char label,uint32_t now);
    void update(uint32_t now);
    void render(ScreenFrame &frame,uint32_t now) const;
};
