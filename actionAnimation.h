#ifndef ACTIONANIMATION_H
#define ACTIONANIMATION_H

#define ACTION_SLASH 0
#define ACTION_STAB  1
#define ACTION_STING 2
#define ACTION_BITE  3
#define ACTION_HEAL  4
#define ACTION_GUARD 5
#define ACTION_FLEE  6
#define ACTION_TORCH 7
#define ACTION_BEE_ENCOUNTER 8
#define ACTION_BEE_TALK 9
#define ACTION_GOBLIN_ENCOUNTER 10
#define ACTION_GOBLIN_TALK 11
#define ACTION_CHARM 12
#define ACTION_SPELL 13
#define ACTION_COUNT 14

typedef struct Action3D {
    int id;
    const char *name;
    const char *frames[3][3];
    const char *replies[3];
    int width, height;
} Action3D;

typedef struct ActionScene {
    const char *speaker;
    const char *line;
    const char *health;
    const char *items;
    char opponent;
} ActionScene;

const Action3D *actionDictionary(int *count);
const Action3D *actionById(int id);
int  actionLiquidScore(const Action3D *a, unsigned seed, unsigned turn);

int  actionChoose(const char *seedText, unsigned turn);

int  actionChooseCombat(const char *seedText, unsigned turn);

int  actionForSentence(const char *sentence, unsigned turn);

const char *actionReply(int id, unsigned turn);
void actionShow(int id, unsigned turn);
void actionShowGoblinStrike(int id, unsigned turn);
void actionPlay(int id, unsigned turn, const char *health, const char *items);
void actionPlayScene(int id, unsigned turn, const ActionScene *scene);

#endif
