#ifndef ACTIONANIMATION_H
#define ACTIONANIMATION_H

// This gives each action picture a number for use in the action table.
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

// This stores the artwork and captions for one action.
typedef struct Action3D {
    int id;
    const char *name;
    // This stores three frames with three rows of text in each frame.
    const char *frames[3][3];
    // This stores three possible captions for the clip.
    const char *replies[3];
    int width, height;
} Action3D;

// This stores the extra text and opponent for a particular clip.
typedef struct ActionScene {
    // This holds the speaker's name and words when there is dialogue.
    const char *speaker;
    const char *line;
    // This holds the health and item lines to show with the picture.
    const char *health;
    const char *items;
    // This holds the character to draw for the opponent.
    char opponent;
} ActionScene;

// This returns the action table and its size if requested.
const Action3D *actionDictionary(int *count);
// This finds an action by number after checking its range.
const Action3D *actionById(int id);
// This works out a repeatable score from the action, seed, and turn.
int  actionLiquidScore(const Action3D *a, unsigned seed, unsigned turn);

// This chooses the highest-scoring action from slash through torch.
int  actionChoose(const char *seedText, unsigned turn);

// This chooses either the slash or stab picture.
int  actionChooseCombat(const char *seedText, unsigned turn);

// This picks an action picture from the keywords in a line of text.
int  actionForSentence(const char *sentence, unsigned turn);

// This chooses a stored caption for the action and turn.
const char *actionReply(int id, unsigned turn);
// This prints a plain action as three pictures in order.
void actionShow(int id, unsigned turn);
// This prints a strike with a goblin shown in the picture.
void actionShowGoblinStrike(int id, unsigned turn);
// This plays an action with health and item information.
void actionPlay(int id, unsigned turn, const char *health, const char *items);
// This plays an action with the dialogue and status information in the scene.
void actionPlayScene(int id, unsigned turn, const ActionScene *scene);

#endif
