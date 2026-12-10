#include "game_engine.h"
#include <string.h>

void GameEngine::restoreArcadeScores(const uint8_t (&scores)[ArcadeGames::Count])
{
    memcpy(arcadeHigh,scores,sizeof(arcadeHigh));
}

void GameEngine::copyArcadeScores(uint8_t (&scores)[ArcadeGames::Count]) const
{
    memcpy(scores,arcadeHigh,sizeof(arcadeHigh));
}
#include <stdio.h>

bool GameEngine::occupied(uint8_t cell,bool includeTail) const
{
    const unsigned cells=includeTail ? length : length-1;
    for (unsigned i=0;i<cells;++i) {
        if (body[static_cast<uint8_t>(first+i)]==cell) return true;
    }
    return false;
}

void GameEngine::placeFood(uint32_t now)
{
    if (length==256) { phase=GameState::Won; ended=now; return; }
    random=random*1664525u+1013904223u;
    const unsigned start=random>>24;
    for (unsigned offset=0;offset<256;++offset) {
        const uint8_t cell=start+offset;
        if (!occupied(cell,true)) { food=cell; return; }
    }
}

void GameEngine::start(GameKind game,uint8_t level,uint32_t now)
{
    constexpr uint16_t speeds[]={230,160,105};
    kind=game;
    difficulty=level>=1 && level<=3 ? level : 2;
    if (isArcade()) {
        arcade.start(static_cast<uint8_t>(kind)-2,difficulty,now);
        phase=GameState::Playing;
        return;
    }
    stepMs=speeds[difficulty-1];
    lastStep=now;
    random=now+1;
    points=0; length=3; first=0;
    body[0]=132; body[1]=131; body[2]=130;
    food=133;
    heading=nextHeading=GameDirection::Right;
    phase=GameState::Playing;
}

void GameEngine::direction(GameDirection value)
{
    if (phase==GameState::Menu) {
        const int direction=static_cast<int>(value);
        if (direction&1) {
            constexpr unsigned count=static_cast<unsigned>(GameKind::Count);
            selected=(selected+count+(value==GameDirection::Right ? 1 : -1))%count;
        } else {
            difficulty=1+(difficulty+(value==GameDirection::Up ? 0 : 1))%3;
        }
        return;
    }
    if (isArcade()) { if (phase==GameState::Playing) arcade.direction(value); return; }
    if (phase!=GameState::Playing || (static_cast<unsigned>(value)+2)%4==static_cast<unsigned>(heading)) return;
    nextHeading=value;
}

void GameEngine::togglePause(uint32_t now)
{
    if (isArcade()) {
        if (phase!=GameState::Playing && phase!=GameState::Paused) return;
        arcade.pause(now);
        phase=arcade.state()==ArcadeGames::Paused ? GameState::Paused : GameState::Playing;
        return;
    }
    if (phase==GameState::Playing) phase=GameState::Paused;
    else if (phase==GameState::Paused) { lastStep=now; phase=GameState::Playing; }
}

void GameEngine::confirm(uint32_t now)
{
    if (phase==GameState::Menu) start(static_cast<GameKind>(selected),difficulty,now);
    else if (isArcade() && phase==GameState::Playing) arcade.trigger();
    else togglePause(now);
}

uint16_t GameEngine::highScore(GameKind game) const
{
    const unsigned index=static_cast<unsigned>(game);
    if (index<2) return best[index];
    return index<static_cast<unsigned>(GameKind::Count) ? arcadeHigh[index-2] : 0;
}

bool GameEngine::key(char label,uint32_t now)
{
    if (!active()) return false;
    if (label=='#') { exit(); return true; }
    if (phase==GameState::Menu) {
        switch (label) {
        case '4': direction(GameDirection::Left); break;
        case '6': direction(GameDirection::Right); break;
        case '2': direction(GameDirection::Up); break;
        case '8': direction(GameDirection::Down); break;
        case '5': confirm(now); break;
        case 'A': case 'B': start(label=='A' ? GameKind::Trail : GameKind::Loop,difficulty,now); break;
        }
        return true;
    }
    switch (label) {
    case '2': direction(GameDirection::Up); break;
    case '6': direction(GameDirection::Right); break;
    case '8': direction(GameDirection::Down); break;
    case '4': direction(GameDirection::Left); break;
    case '5': togglePause(now); break;
    case '0': start(kind,difficulty,now); break;
    case 'C': menu(); break;
    case 'A': confirm(now); break;
    }
    return true;
}

void GameEngine::step(uint32_t now)
{
    constexpr int dx[]={0,1,0,-1}, dy[]={-1,0,1,0};
    heading=nextHeading;
    const unsigned move=static_cast<unsigned>(heading);
    const int x=headX()+dx[move], y=headY()+dy[move];
    if (kind==GameKind::Trail && (x<0 || x>=32 || y<0 || y>=8)) { phase=GameState::Over; ended=now; return; }
    const uint8_t cell=((y+8)%8)*32+(x+32)%32;
    const bool eating=cell==food;
    if (occupied(cell,eating)) { phase=GameState::Over; ended=now; return; }
    body[--first]=cell;
    if (!eating) return;
    ++points; ++length;
    auto &record=best[static_cast<unsigned>(kind)];
    if (points>record) record=points;
    placeFood(now);
}

void GameEngine::update(uint32_t now)
{
    if (isArcade()) {
        if (phase!=GameState::Playing) return;
        arcade.update(now);
        auto &high=arcadeHigh[static_cast<unsigned>(kind)-2];
        if (arcade.score()>high) high=arcade.score();
        if (arcade.state()==ArcadeGames::Won || arcade.state()==ArcadeGames::Over) {
            phase=arcade.state()==ArcadeGames::Won ? GameState::Won : GameState::Over;
            ended=now;
        }
        return;
    }
    for (unsigned i=0;i<3 && phase==GameState::Playing && now-lastStep>=stepMs;++i) {
        lastStep+=stepMs;
        step(lastStep);
    }
    if (phase==GameState::Playing && now-lastStep>=stepMs) lastStep=now;
}

void GameEngine::render(ScreenFrame &frame,uint32_t now) const
{
    char label[12];
    switch (phase) {
    case GameState::Off: return;
    case GameState::Menu:
        if ((now/1800)%3<2) {
            const char *name=selected==0 ? "TRAIL" : selected==1 ? "LOOP" : ArcadeGames::name(selected-2);
            int length=0;
            for (const char *p=name;*p;++p) ++length;
            frame.text(name,(32-length*4+1)/2);
        } else {
            snprintf(label,sizeof(label),"LEVEL %u",difficulty);
            frame.text(label,2);
        }
        return;
    case GameState::Over: case GameState::Won:
        if (isArcade()) { arcade.render(frame,now); return; }
        if ((now-ended)<1100) frame.text((now-ended)/200%2 ? "" : phase==GameState::Won ? "YOU WIN" : "END",2);
        else {
            snprintf(label,sizeof(label),"S%03u",points);
            if (((now-ended)/1500)%2) snprintf(label,sizeof(label),"HI %03u",highScore(kind));
            frame.text(label,4);
        }
        return;
    case GameState::Paused: frame.text("PAUSE",6); return;
    case GameState::Playing: break;
    }
    if (isArcade()) { arcade.render(frame,now); return; }
    for (unsigned i=0;i<length;++i) {
        const uint8_t cell=body[static_cast<uint8_t>(first+i)];
        frame.dot(cell%32,cell/32);
    }
    if ((now/180)%3!=0) frame.dot(food%32,food/32);
}
