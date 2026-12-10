#include "game_engine.h"
#include "arcade_games.h"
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
    ArcadeGames arcade;
    for (uint8_t k=0;k<ArcadeGames::Count;++k) {
        arcade.start(k,2,100);
        assert(arcade.state()==ArcadeGames::Playing && arcade.score()==0);
        ScreenFrame first, second;
        arcade.render(first,100);
        arcade.direction(GameDirection::Down);
        arcade.trigger();
        arcade.update(420);
        arcade.render(second,420);
        unsigned pixels=0;
        for (unsigned i=0;i<32;++i) pixels|=second.columns[i];
        assert(pixels);
        arcade.pause(421);
        assert(arcade.state()==ArcadeGames::Paused);
        arcade.update(4000);
        arcade.pause(4000);
        assert(arcade.state()==ArcadeGames::Playing);
        for (uint32_t t=4200;t<20000;t+=200) arcade.update(t);
        arcade.restart(22000);
        assert(arcade.state()==ArcadeGames::Playing && arcade.score()==0);
    }
    arcade.start(ArcadeGames::Paddle,2,0);
    for (uint32_t t=200;t<38000;t+=200) arcade.update(t);
    assert(arcade.score()>0 || arcade.state()==ArcadeGames::Over);
    puts("PASS offline game movement, score, collision, pause, restart and wrapping");
}
