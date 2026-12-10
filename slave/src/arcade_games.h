#pragma once
#include "display_model.h"

enum class GameDirection : uint8_t;

class ArcadeGames {
public:
    enum Kind : uint8_t { Paddle, Bricks, Runner, Orbit, Road, Glide, Stack, Count };
    enum State : uint8_t { Playing, Paused, Over, Won };
private:
    Kind game=Paddle;
    State phase=Playing;
    uint8_t level=2, points=0, opponent=0, tick=0;
    uint32_t last=0, rng=1;
    int paddle=3, rival=3, x=12, y=3, dx=-1, dy=1, cursor=3;
    int bullet=-1, bulletY=0, obstacle=31, lane=3, remaining=0, rotation=0;
    ScreenFrame tiles;
    unsigned pick(unsigned limit);
    void bounce();
    void travel();
    void stack();
    void finish(bool success);
    void drawPiece(ScreenFrame &frame) const;
    bool pieceFits(int col,int row,int turn) const;
public:
    static const char *name(uint8_t kind);
    void start(uint8_t kind,uint8_t difficulty,uint32_t now);
    void restart(uint32_t now) { start(game,level,now); }
    void pause(uint32_t now);
    void direction(GameDirection value);
    void trigger();
    void update(uint32_t now);
    void render(ScreenFrame &frame,uint32_t now) const;
    State state() const { return phase; }
    uint8_t score() const { return points; }
    uint8_t rivalScore() const { return opponent; }
};
