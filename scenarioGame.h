#ifndef SCENARIOGAME_H
#define SCENARIOGAME_H

#define SCEN_ROWS 12
#define SCEN_COLS 40
#define SCEN_COUNT 8

#define SCEN_BATTLE   0
#define SCEN_HEAL     1
#define SCEN_TALK     2
#define SCEN_ESCAPE   3
#define SCEN_DANGER   4
#define SCEN_MYSTERY  5
#define SCEN_EXPLORE  6
#define SCEN_VICTORY  7

typedef struct Scenario3D {
    int id;
    const char *name;
    const char *keys[4];
    const char *voice;
    int density;
    int drift;
} Scenario3D;

typedef struct ScenarioMemory {
    char image[SCEN_ROWS][SCEN_COLS];
    int available;
} ScenarioMemory;

const Scenario3D *scenarioDictionary(int *count);
const Scenario3D *scenarioById(int id);
const Scenario3D *scenarioForSentence(const char *sentence, unsigned seed);

void scenarioGenerate(const Scenario3D *sc, unsigned seed, int frame,
                      char img[SCEN_ROWS][SCEN_COLS]);
int  scenarioCritic(const char img[SCEN_ROWS][SCEN_COLS]);
void scenarioGenerateBest(const Scenario3D *sc, unsigned seed, int frame,
                          char img[SCEN_ROWS][SCEN_COLS]);
void scenarioMorph(const char prev[SCEN_ROWS][SCEN_COLS],
                   const char next[SCEN_ROWS][SCEN_COLS],
                   int step, int steps,
                   char out[SCEN_ROWS][SCEN_COLS]);
void scenarioVideoShow(ScenarioMemory *memory, const char *sentence, unsigned turn);
void scenarioVideoShowById(ScenarioMemory *memory, int scenarioId, const char *keyword, unsigned turn);

#endif
