#ifndef PLAYER_H
#define PLAYER_H

typedef struct Player {
    int  x, y;
    int  health;
    int  torch;
    char symbol;
} Player;

void playerInit(Player *p, int x, int y, int health);
void playerMove(Player *p, int dx, int dy);
void damageHealth(int *health, int amount);
void healHealth(int *health, int amount);

#endif