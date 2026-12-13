#ifndef SCENARIOGAME_H
#define SCENARIOGAME_H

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

