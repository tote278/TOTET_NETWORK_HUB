#include "game_engine.h"
#include <cassert>
#include <cstdio>

int main()
{
    GameEngine game;
    assert(!game.active());
    game.menu();
    assert(game.active() && game.state()==GameState::Menu);
    game.start(GameKind::Trail,2,0);
    assert(game.state()==GameState::Playing && game.headX()==4 && game.headY()==4);
    game.update(159);
    assert(game.headX()==4);
    game.update(160);
    assert(game.headX()==5 && game.score()==1);
    game.direction(GameDirection::Left);
    game.update(320);
    assert(game.headX()==6);
    game.togglePause(321);
    game.update(4000);
    assert(game.state()==GameState::Paused && game.headX()==6);
    game.togglePause(4000);
    game.direction(GameDirection::Up);
    game.update(4160);
    assert(game.headY()==3);
    for (uint32_t t=4320;t<=4800;t+=160) game.update(t);
    assert(game.state()==GameState::Over && game.score()==1);
    assert(game.highScore(GameKind::Trail)==1);
    game.start(GameKind::Loop,2,5000);
    game.direction(GameDirection::Up);
    for (uint32_t t=5160;t<=5800;t+=160) game.update(t);
    assert(game.headY()==7 && game.state()==GameState::Playing);
    ScreenFrame frame;
    game.render(frame,5800);
    assert(frame.columns[4]&0x80);
    game.exit();
    assert(!game.active());
    puts("PASS offline game movement, score, collision, pause, restart and wrapping");
}
