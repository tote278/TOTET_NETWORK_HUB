#include "arcade_games.h"
#include "game_engine.h"
#include <stdio.h>
#include <stdlib.h>

namespace {
constexpr uint8_t blocks[4][3][2]={{{0,0},{1,0},{0,1}},{{0,0},{1,0},{1,1}},{{1,0},{0,1},{1,1}},{{0,0},{0,1},{1,1}}};
int clamp(int value,int low,int high) { return value<low ? low : value>high ? high : value; }
}

const char *ArcadeGames::name(uint8_t kind)
{
    constexpr const char *labels[]={"PADDLE","BRICKS","RUNNER","ORBIT","RACE","GLIDE","STACK"};
    return kind<Count ? labels[kind] : "GAMES";
}

unsigned ArcadeGames::pick(unsigned limit)
{
    rng=rng*1664525u+1013904223u;
    return (rng>>24)%limit;
}

void ArcadeGames::start(uint8_t kind,uint8_t difficulty,uint32_t now)
{
    game=kind<Count ? static_cast<Kind>(kind) : Paddle;
    level=clamp(difficulty,1,3);
    phase=Playing; points=opponent=tick=0;
    last=now; rng=now|1;
    paddle=rival=3; x=12; y=3; dx=-1; dy=1; cursor=3;
    bullet=-1; bulletY=0; obstacle=31; lane=3; remaining=0; rotation=0;
    tiles=ScreenFrame{};
    if (game==Bricks) for (unsigned col=25;col<32;col+=2) tiles.columns[col]=0xff;
    if (game==Glide) { y=3; dy=0; }
    if (game==Runner) y=6;
    if (game==Stack) x=30;
}

void ArcadeGames::pause(uint32_t now)
{
    if (phase==Playing) phase=Paused;
    else if (phase==Paused) { phase=Playing; last=now; }
}

void ArcadeGames::direction(GameDirection value)
{
    if (phase!=Playing) return;
    if (game==Stack) {
        if (value==GameDirection::Left && pieceFits(x-1,cursor,rotation)) --x;
        const int row=cursor+(value==GameDirection::Down)-(value==GameDirection::Up);
        if (pieceFits(x,row,rotation)) cursor=row;
        return;
    }
    if (game==Runner || game==Glide) {
        if (value==GameDirection::Up) trigger();
        return;
    }
    const int delta=(value==GameDirection::Down)-(value==GameDirection::Up);
    if (game==Paddle || game==Bricks) paddle=clamp(paddle+delta,1,6);
    else cursor=clamp(cursor+delta,0,7);
}

void ArcadeGames::trigger()
{
    if (phase!=Playing) return;
    if (game==Runner && !remaining) remaining=5;
    if (game==Glide) dy=-2;
    if (game==Orbit && bullet<0) { bullet=4; bulletY=cursor; }
    if (game==Stack && pieceFits(x,cursor,(rotation+1)%4)) rotation=(rotation+1)%4;
}

void ArcadeGames::finish(bool success) { phase=success ? Won : Over; }

void ArcadeGames::bounce()
{
    if (game==Paddle && tick%(4-level)==0) rival+=((y>rival)-(y<rival));
    if (y+dy<0 || y+dy>7) dy=-dy;
    y+=dy;
    int next=x+dx;
    if (next==1 && dx<0 && abs(y-paddle)<=1) { dx=1; next=x+dx; }
    if (game==Paddle && next==30 && dx>0 && abs(y-rival)<=1) { dx=-1; next=x+dx; }
    if (game==Bricks && next<32 && next>=0 && (tiles.columns[next]&(1u<<y))) {
        tiles.columns[next]&=~(1u<<y); ++points; dx=-dx; next=x+dx;
        if (points==32) { finish(true); return; }
    }
    if (game==Bricks && next>31) { dx=-1; next=30; }
    if (next<0 || next>31) {
        if (game==Bricks) { finish(false); return; }
        if (next>31) ++points; else ++opponent;
        if (points==5 || opponent==5) { finish(points==5); return; }
        x=15; y=pick(6)+1; dx=next>31 ? -1 : 1;
    } else x=next;
}

void ArcadeGames::travel()
{
    if (game==Runner) {
        constexpr int arc[]={6,4,2,2,4,6};
        y=arc[remaining];
        if (remaining) --remaining;
        if (obstacle==4 && y>=5) { finish(false); return; }
    } else if (game==Glide) {
        y+=dy;
        if (dy<1) ++dy;
        if (y<0 || y>7 || (obstacle==4 && (y<lane-1 || y>lane+1))) { finish(false); return; }
    } else if (game==Orbit) {
        if (bullet>=0) {
            if (bulletY==lane && bullet+1>=obstacle && bullet<=obstacle+1) {
                ++points; obstacle=31; lane=pick(8); bullet=-1;
                if (points>=12) finish(true);
                return;
            }
            if (++bullet>31) bullet=-1;
        }
        if (obstacle==3 && abs(cursor-lane)<=1) { finish(false); return; }
    } else if (obstacle==4 && abs(cursor-lane)<=1) { finish(false); return; }

    if (--obstacle>=0) return;
    if (game!=Orbit && ++points>=15) { finish(true); return; }
    obstacle=31-int(pick(4));
    lane=game==Glide ? 2+pick(4) : pick(8);
}

bool ArcadeGames::pieceFits(int col,int row,int turn) const
{
    for (const auto &cell:blocks[turn]) {
        const int px=col+cell[0], py=row+cell[1];
        if (px<0 || px>=32 || py<0 || py>=8 || (tiles.columns[px]&(1u<<py))) return false;
    }
    return true;
}

void ArcadeGames::drawPiece(ScreenFrame &frame) const
{
    for (const auto &cell:blocks[rotation]) frame.dot(x+cell[0],cursor+cell[1]);
}

void ArcadeGames::stack()
{
    if (pieceFits(x-1,cursor,rotation)) { --x; return; }
    drawPiece(tiles);
    for (unsigned col=0;col<32;) {
        if (tiles.columns[col]!=0xff) { ++col; continue; }
        for (unsigned next=col;next<31;++next) tiles.columns[next]=tiles.columns[next+1];
        tiles.columns[31]=0;
        if (++points>=8) { finish(true); return; }
    }
    x=30; cursor=3; rotation=pick(4);
    if (!pieceFits(x,cursor,rotation)) finish(false);
}

void ArcadeGames::update(uint32_t now)
{
    const unsigned step=(game==Stack ? 235 : 170)-25*level;
    for (unsigned i=0;i<3 && phase==Playing && now-last>=step;++i) {
        last+=step; ++tick;
        if (game<=Bricks) bounce();
        else if (game==Stack) stack();
        else travel();
    }
    if (phase==Playing && now-last>=step) last=now;
}

void ArcadeGames::render(ScreenFrame &frame,uint32_t now) const
{
    if (phase!=Playing) {
        char label[10];
        if (phase==Paused) frame.text("PAUSE",6);
        else if ((now/750)&1) frame.text(phase==Won ? "WIN" : "OVER",8);
        else {
            if (game==Paddle) snprintf(label,sizeof(label),"%u-%u",points,opponent);
            else snprintf(label,sizeof(label),"S %02u",points);
            frame.text(label,7);
        }
        return;
    }
    if (game==Stack || game==Bricks) frame=tiles;
    if (game==Stack) { drawPiece(frame); return; }
    if (game<=Bricks) {
        for (int dy=-1;dy<=1;++dy) {
            frame.dot(1,paddle+dy);
            if (game==Paddle) frame.dot(30,rival+dy);
        }
        frame.dot(x,y);
        return;
    }
    if (game==Runner) {
        for (int col=0;col<32;++col) frame.dot(col,7);
        frame.dot(4,y); frame.dot(3,y);
        frame.dot(obstacle,6); frame.dot(obstacle,5);
    } else if (game==Glide) {
        frame.dot(4,y); frame.dot(3,y);
        for (int row=0;row<8;++row) if (abs(row-lane)>1) frame.dot(obstacle,row);
    } else {
        frame.dot(3,cursor); frame.dot(2,cursor);
        frame.dot(obstacle,lane); frame.dot(obstacle+1,lane);
        if (game==Orbit) frame.dot(bullet,bulletY);
        else frame.dot(obstacle,lane+1);
    }
}
