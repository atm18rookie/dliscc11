#ifndef SCENARIOGAME_H
#define SCENARIOGAME_H

// The generated picture has 12 rows.
#define SCEN_ROWS 12
// Each picture row has 40 visible characters.
#define SCEN_COLS 40
// The catalog contains eight scene categories.
#define SCEN_COUNT 8

// These IDs choose the entries in the scene catalog.
#define SCEN_BATTLE   0
#define SCEN_HEAL     1
#define SCEN_TALK     2
#define SCEN_ESCAPE   3
#define SCEN_DANGER   4
#define SCEN_MYSTERY  5
#define SCEN_EXPLORE  6
#define SCEN_VICTORY  7

// This stores the settings for one kind of generated scene.
typedef struct Scenario3D {
    // This number identifies the template in the catalog.
    int id;
    // This name appears in the video heading.
    const char *name;
    // These words can choose this scene from a general-chat sentence.
    const char *keys[4];
    // This is the short line shown under the scene name.
    const char *voice;
    // This is how many round spots the generator paints.
    int density;
    // This is how far spot centers shift sideways per frame.
    int drift;
} Scenario3D;

// This stores the picture used when the next frame is blended.
typedef struct ScenarioMemory {
    // These cells hold the previous target image.
    char image[SCEN_ROWS][SCEN_COLS];
    // A value of one means the stored image is ready to use.
    int available;
} ScenarioMemory;

// This gives the scene catalog and can also write its size.
const Scenario3D *scenarioDictionary(int *count);
// This finds a scene with a valid ID.
const Scenario3D *scenarioById(int id);
// This picks a scene from a sentence or uses a seeded fallback.
const Scenario3D *scenarioForSentence(const char *sentence, unsigned seed);

// This draws one candidate picture into the supplied grid.
void scenarioGenerate(const Scenario3D *sc, unsigned seed, int frame,
                      char img[SCEN_ROWS][SCEN_COLS]);
// This scores a picture's detail and spacing.
int  scenarioCritic(const char img[SCEN_ROWS][SCEN_COLS]);
// This draws the highest-scoring of three candidate pictures.
void scenarioGenerateBest(const Scenario3D *sc, unsigned seed, int frame,
                          char img[SCEN_ROWS][SCEN_COLS]);
// This blends the old and next pictures for one step.
void scenarioMorph(const char prev[SCEN_ROWS][SCEN_COLS],
                   const char next[SCEN_ROWS][SCEN_COLS],
                   int step, int steps,
                   char out[SCEN_ROWS][SCEN_COLS]);
// This chooses and prints a scene from a whole message.
void scenarioVideoShow(ScenarioMemory *memory, const char *sentence, unsigned turn);
// This prints a selected scene using the canonical keyword as part of its seed.
void scenarioVideoShowById(ScenarioMemory *memory, int scenarioId, const char *keyword, unsigned turn);

#endif
