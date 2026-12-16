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

// These scene types and functions are shared with scenarioGame.c.
#define SCEN_ROWS 12     // Rows in each picture
#define SCEN_COLS 40     // Characters in each row
#define SCEN_COUNT 8     // Number of scenes

// These numbers let the chat and the drawing code use the same scene names.
#define SCEN_BATTLE   0  // Fights and attacks
#define SCEN_HEAL     1  // Chests, rest and healing
#define SCEN_TALK     2  // Greetings and chat
#define SCEN_ESCAPE   3  // Running away
#define SCEN_DANGER   4  // Bees, goblins and fire
#define SCEN_MYSTERY  5  // Dreams and magic
#define SCEN_EXPLORE  6  // Walking and directions
#define SCEN_VICTORY  7  // Winning and treasure

// This structure stores the words and drawing rules for one scene.
typedef struct Scenario3D {
    int id;                 // The scene number
    const char *name;       // The name above each frame
    const char *keys[12];   // Words that can pick this scene
    const char *voice;      // The line that introduces the scene
    int density;            // How many spots to draw
    int drift;              // How many columns the spots move each frame
} Scenario3D;

// This structure keeps the last picture so the next scene can start from it.
typedef struct ScenarioMemory {
    char image[SCEN_ROWS][SCEN_COLS];  // The last picture shown
    int available;                     // 1 means there is a picture to use
} ScenarioMemory;

// Return the list of scenes and give its size if count is supplied.
const Scenario3D *scenarioDictionary(int *count);

// Find a scene by number, or return NULL if the number is out of range.
const Scenario3D *scenarioById(int id);

// Find a matching scene, or return NULL if no word matches.
const Scenario3D *scenarioForSentence(const char *sentence, unsigned seed);

// Draw one picture from the seed and frame number.
void scenarioGenerate(const Scenario3D *sc, unsigned seed, int frame,
                      char img[SCEN_ROWS][SCEN_COLS]);

// Score the picture, or return -1 if there is no picture.
int scenarioCritic(const char img[SCEN_ROWS][SCEN_COLS]);

// Draw three pictures and keep the one with the highest score.
void scenarioGenerateBest(const Scenario3D *sc, unsigned seed, int frame,
                          char img[SCEN_ROWS][SCEN_COLS]);

// Blend the old and new pictures for this step.
void scenarioMorph(const char prev[SCEN_ROWS][SCEN_COLS],
                   const char next[SCEN_ROWS][SCEN_COLS], int step, int steps,
                   char out[SCEN_ROWS][SCEN_COLS]);

// Show a matching scene and leave the last picture alone if no words match.
void scenarioVideoShow(ScenarioMemory *memory, const char *sentence, unsigned turn);

// Show the scene chosen by an NPC for this topic and turn.
void scenarioVideoShowById(ScenarioMemory *memory, int scenarioId,
                           const char *keyword, unsigned turn);

#endif

