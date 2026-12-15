#ifndef ACTIONANIMATION_H
#define ACTIONANIMATION_H  // Read these action types only once

// The first eight numbers also tell us which picture to show on an action tile.
#define ACTION_SLASH             0  // The player swings
#define ACTION_STAB              1  // The player lunges
#define ACTION_STING             2  // A bee stings the player
#define ACTION_BITE              3  // A goblin bites the player
#define ACTION_HEAL              4  // The chest gives back health
#define ACTION_GUARD             5  // A shield appears
#define ACTION_FLEE              6  // The escape scene
#define ACTION_TORCH             7  // The torch lights up
#define ACTION_BEE_ENCOUNTER     8  // A bee comes closer
#define ACTION_BEE_TALK          9  // A bee talks
#define ACTION_GOBLIN_ENCOUNTER 10  // A goblin comes closer
#define ACTION_GOBLIN_TALK      11  // A goblin talks
#define ACTION_CHARM            12  // A heart moves across the screen
#define ACTION_SPELL            13  // A spark moves across the screen
#define ACTION_MOVE             14  // The player follows the trail
#define ACTION_NEGOTIATE        15  // Each side gets a turn to speak
#define ACTION_PEACE            16  // Both sides meet by a white flag
#define ACTION_ATTACK           17  // The other character dodges an attack
#define ACTION_LUMA             18  // The light spreads across the path
#define ACTION_DROP             19  // A health bar falls and moves to the player
#define ACTION_COUNT            20  // How many actions the game can show

// This structure keeps the pictures and captions for one action together.
typedef struct Action3D {
    int id;                   // The action's number in the list
    const char *name;         // The action name shown on screen
    const char *frames[3][3]; // Three frames with three rows each
    const char *replies[3];   // Three captions to choose from
    int width;                // How many characters fit across the picture
    int height;               // How many rows each frame has
} Action3D;

// This structure holds the extra details that can change from one scene to the next.
typedef struct ActionScene {
    const char *speaker; // Who is speaking
    const char *line;    // The words to show with the picture
    const char *health;  // The player's health bar, if shown
    const char *target;  // The health bar of the bee or goblin in the fight
    const char *beforeHealth;  // The player's bar before a hit, charm or drop
    const char *beforeTarget;  // The opponent's bar before the hit lands
    const char *items;   // The chest and torch details, if shown
    char opponent;       // Which letter replaces 'b', or zero to keep it
} ActionScene;

// Get the list of actions and its size if needed.
const Action3D *actionDictionary(int *count);

// Find an action by number, or return NULL if it is missing.
const Action3D *actionById(int id);

// Score one action for this seed and turn, or return -1 for a bad action.
int actionLiquidScore(const Action3D *a, unsigned seed, unsigned turn);

// Pick a map action using the text and turn, or return -1 for missing text.
int actionChoose(const char *seedText, unsigned turn);

// Choose slash or stab for this turn, or return -1 for missing text.
int actionChooseCombat(const char *seedText, unsigned turn);

// Find an action in a sentence, or return -1 if no words match.
int actionForSentence(const char *sentence, unsigned turn);

// Get the caption for this action and turn.
const char *actionReply(int id, unsigned turn);

// Print the three pictures for an action in order.
void actionShow(int id, unsigned turn);

// Play the action with any extra details from the scene.
void actionPlayScene(int id, unsigned turn, const ActionScene *scene);

// Show the speaker's reply and the three pictures for the chosen action.
void actionChatReplay(int id, const char *speaker, const char *reply);

#endif

