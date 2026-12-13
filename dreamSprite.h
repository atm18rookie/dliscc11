#ifndef DREAMSPRITE_H
#define DREAMSPRITE_H

#include <stddef.h>
#include "canvasCode.h"

#define CHAT_RECENT_MAX 6
#define CHAT_WHO_CAPACITY 8
#define CHAT_TEXT_CAPACITY 72

typedef struct Sprite {
    char frames[3][3][6];

    int x, y;
    int vy;
    int frame;
    int quality;
} Sprite;

typedef struct ChatState {
    char who[CHAT_RECENT_MAX][CHAT_WHO_CAPACITY];
    char text[CHAT_RECENT_MAX][CHAT_TEXT_CAPACITY];
    size_t count;
} ChatState;

void spriteInit(Sprite *s, unsigned seed, int x);
void genSprite(unsigned seed, char rows[3][6]);
int  criticScore(const char rows[3][6]);
void spritePhysics(Sprite *s);
void stampSprite(char grid[ROWS][COLS], const Sprite *s, int px, int py);
const char *chatBot(const char *sentence);
int  chatBotTopic(const char *sentence);
void dreamPicture(const char *sentence);
void chatBotShow(const char *sentence);

void wordBitmap(const char *sentence, char rows[5][12]);
void wordBitmapFrame(const char *sentence, int frame, char rows[5][12]);
const char *wordBitmapName(const char *sentence);
void wordBitmapShow(const char *sentence);
void chatVideoShow(const ChatState *chat);

void panelTop(const char *title);
void panelLine(const char *text);
void panelBot(void);

void chatLogLine(ChatState *chat, const char *who, const char *text);
void chatShowRecent(const ChatState *chat);

#endif
