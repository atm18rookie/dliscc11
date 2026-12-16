#include <stdio.h>
#include <string.h>

#include "actionAnimation.h"
#include "dreamSprite.h"
#include "gen.h"

// Keep the scenes in number order so each ID finds the right picture.
static const Scenario3D scenarios[SCEN_COUNT] = {
    {SCEN_BATTLE, "battle",
     {"fight", "attack", "sword", "hit", "attacks", "fighting", "slash", "stab",
      "attacking", "thrust"},
     "You prepare to fight.", 14, 3},
    {SCEN_HEAL, "healing",
     {"heal", "chest", "potion", "rest", "healing", "health", "heals"},
     "You rest to recover your health.", 8, 1},
    {SCEN_TALK, "conversation",
     {"hello", "hi", "talk", "chat", "talking", "hey", "charm", "charms",
      "negotiate", "peace", "truce"},
     "You start a conversation.", 10, 2},
    {SCEN_ESCAPE, "escape",
     {"run", "flee", "escape", "go", "running", "fleeing"},
     "You look for a way out.", 9, 5},
    {SCEN_DANGER, "danger",
     {"bee", "sting", "goblin", "bite", "bees", "goblins", "stings", "bites",
      "swarm", "torch", "fire"},
     "You check for danger nearby.", 12, 4},
    {SCEN_MYSTERY, "mystery",
     {"dream", "magic", "secret", "why", "spell", "spells", "luma", "luna", "spark", "cast"},
     "A spell lights up the cave.", 11, 2},
    {SCEN_EXPLORE, "explore",
     {"map", "walk", "north", "look", "east", "west", "south", "walking",
      "move", "moving", "moves"},
     "You explore the path ahead.", 10, 2},
    {SCEN_VICTORY, "victory",
     {"win", "gold", "treasure", "done", "victory"},
     "You find the treasure.", 13, 1}
};

// Start with a blank space and use darker marks as the shade goes up.
static const char sceneInk[] = " .:-=+*#%@";

enum {
    DARKEST = sizeof sceneInk - 2,          // The last mark before the final zero
    TARGET_INK = SCEN_ROWS * SCEN_COLS / 4,  // Aim to fill one quarter of the picture
    SCENE_TRIALS = 3,                  // Pictures to try for each frame
    SCENE_FRAMES = 3                   // Frames to show for each scene
};

// This returns the shared list of scenes and, if asked, the number of scenes.
const Scenario3D *scenarioDictionary(int *count) {
    if (count != NULL) {
        *count = SCEN_COUNT;
    }
    return scenarios;
}

// This finds a scene by number, or returns NULL if the number is out of range.
const Scenario3D *scenarioById(int id) {
    if (id < 0 || id >= SCEN_COUNT) {
        return NULL;
    }
    return &scenarios[id];
}

// This finds a scene by matching whole words in the player's message.
const Scenario3D *scenarioForSentence(const char *sentence, unsigned seed) {
    (void)seed;  // The seed only affects how the picture looks
    if (sentence == NULL) return NULL;

    // In "move towards the bee", use the action even though "bee" also matches.
    const Scenario3D *danger = NULL;  // Use this scene if no other word matches
    for (int id = 0; id < SCEN_COUNT; id++) {
        const Scenario3D *scene = &scenarios[id];    // The scene to check
        const size_t limit = sizeof scene->keys / sizeof scene->keys[0];  // Keyword slots
        for (size_t key = 0; key < limit && scene->keys[key] != NULL; key++) {
            if (hasWord(sentence, scene->keys[key])) {
                if (id == SCEN_DANGER) {
                    danger = scene;
                    break;
                }
                return scene;
            }
        }
    }
    return danger;
}

// This finds how dark a mark is and treats unknown marks as blank spaces.
static int weightOf(char mark) {
    for (int weight = 0; weight <= DARKEST; weight++) {
        if (sceneInk[weight] == mark) {
            return weight;
        }
    }
    return 0;
}

// This draws a round spot with a dark centre and a lighter edge.
// Where two spots meet, keep the darker mark.
static void drawSpot(char img[SCEN_ROWS][SCEN_COLS], int centreX, int centreY,
                     int radius, int boost) {
    const int limit = radius * radius;    // The radius squared

    // Check a square around the centre and skip parts outside the circle or picture.
    for (int dy = -radius; dy <= radius; dy++) {
        const int row = centreY + dy;     // The row to draw on
        if (row < 0 || row >= SCEN_ROWS) continue;

        for (int dx = -radius; dx <= radius; dx++) {
            const int col = centreX + dx;             // The column to draw in
            const int distance = dx * dx + dy * dy;   // Squared distance from the centre
            if (col < 0 || col >= SCEN_COLS || distance > limit) continue;

            // Use a lighter mark as the distance from the centre grows.
            int weight = (limit - distance + 1) * DARKEST / (limit + 1) + boost;
            if (weight > DARKEST) weight = DARKEST;
            if (weight > weightOf(img[row][col])) {
                img[row][col] = sceneInk[weight];
            }
        }
    }
}

// This draws a picture from a seed and shifts the spots sideways each frame.
void scenarioGenerate(const Scenario3D *sc, unsigned seed, int frame,
                      char img[SCEN_ROWS][SCEN_COLS]) {
    if (img == NULL) return;
    memset(img, ' ', SCEN_ROWS * sizeof img[0]);
    if (sc == NULL || sc->density <= 0 || sc->density > SCEN_ROWS * SCEN_COLS) {
        return;
    }

    const int span = SCEN_COLS - 4;    // Leave two columns on each side
    int offset = ((frame % span) * (sc->drift % span)) % span;    // How far to move the spots
    if (offset < 0) offset += span;

    // Use different bits of the same number to choose the size and shade of each spot.
    for (int spot = 0; spot < sc->density; spot++) {
        unsigned bits = (seed + (unsigned)spot * 97u) * 2654435761u;  // The number for this spot
        int x = 2 + ((int)(bits % (unsigned)span) + offset) % span; // The centre column
        int y = 1 + (int)((bits >> 8) % (SCEN_ROWS - 2));           // The centre row
        int radius = 1 + (int)((bits >> 16) % 3);                   // A radius from 1 to 3
        int boost = ((bits >> 24) & 1u) ? 3 : 0;                    // Extra shade for darker spots
        drawSpot(img, x, y, radius, boost);
    }
}

// This scores a picture by how much space it fills and how often the shade changes.
int scenarioCritic(const char img[SCEN_ROWS][SCEN_COLS]) {
    int inked = 0;        // How many spaces have a mark
    int contrast = 0;     // Shade changes along the rows

    if (img == NULL) return -1;
    for (int row = 0; row < SCEN_ROWS; row++) {
        int previous = -1;    // The first column has no mark to its left
        for (int col = 0; col < SCEN_COLS; col++) {
            const int shade = weightOf(img[row][col]);    // The shade at this spot
            if (img[row][col] != ' ') inked++;
            if (col > 0 && previous != shade) contrast++;
            previous = shade;
        }
    }

    int difference = inked - TARGET_INK;    // How far the mark count is from the target
    if (difference < 0) difference = -difference;
    int score = 100 - difference / 2;       // Lose one point for every two marks off target
    if (score < 0) score = 0;
    return score + contrast / 8;
}

// This tries three pictures and keeps the first one with the highest score.
void scenarioGenerateBest(const Scenario3D *sc, unsigned seed, int frame,
                          char img[SCEN_ROWS][SCEN_COLS]) {
    char candidate[SCEN_ROWS][SCEN_COLS];    // The picture being scored
    int bestScore = -1;                      // Start below the lowest valid score

    if (img == NULL) return;
    for (unsigned trial = 0; trial < SCENE_TRIALS; trial++) {
        scenarioGenerate(sc, seed + trial * 7919u, frame, candidate);
        int score = scenarioCritic(candidate);    // The score for this picture
        if (score > bestScore) {
            bestScore = score;
            memcpy(img, candidate, sizeof candidate);
        }
    }
}

// This blends each pair of shades as one picture fades into the next.
// Use long long so multiplying a shade by a large step count stays in range.
void scenarioMorph(const char prev[SCEN_ROWS][SCEN_COLS],
                   const char next[SCEN_ROWS][SCEN_COLS], int step, int steps,
                   char out[SCEN_ROWS][SCEN_COLS]) {
    if (out == NULL || next == NULL) return;
    if (prev == NULL || steps <= 0 || step >= steps) {
        memmove(out, next, SCEN_ROWS * sizeof out[0]);
        return;
    }
    if (step <= 0) {
        memmove(out, prev, SCEN_ROWS * sizeof out[0]);
        return;
    }

    // Read both marks first so we can write the result back into either picture.
    for (int row = 0; row < SCEN_ROWS; row++) {
        for (int col = 0; col < SCEN_COLS; col++) {
            long long from = weightOf(prev[row][col]);    // The old shade
            long long to = weightOf(next[row][col]);      // The new shade
            int mix = (int)((from * (steps - step) + to * step) / steps);  // The shade to show
            out[row][col] = sceneInk[mix];
        }
    }
}

// This shows three frames and saves the last picture for the next scene.
static void renderScenarioVideo(ScenarioMemory *memory, const Scenario3D *sc, unsigned seed) {
    char target[SCEN_ROWS][SCEN_COLS];    // The best picture for this frame
    char frame[SCEN_ROWS][SCEN_COLS];     // The picture to show after blending
    char line[SCEN_COLS + 1];             // One row and its final zero
    char title[64];                       // The text for a heading

    panelTop("AGENTIC SCENARIO VIDEO");
    snprintf(title, sizeof title, "scenario: %s", sc->name);
    panelLine(title);
    panelLine(sc->voice);
    panelBot();

    for (int index = 0; index < SCENE_FRAMES; index++) {
        scenarioGenerateBest(sc, seed, index, target);
        if (memory->available) {
            scenarioMorph(memory->image, target, index + 1, SCENE_FRAMES, frame);
        } else {
            memcpy(frame, target, sizeof frame);
        }

        snprintf(title, sizeof title, "FRAME %d/%d - %s", index + 1, SCENE_FRAMES, sc->name);
        panelTop(title);
        for (int row = 0; row < SCEN_ROWS; row++) {
            memcpy(line, frame[row], SCEN_COLS);
            line[SCEN_COLS] = '\0';
            panelLine(line);
        }
        panelBot();
    }
    memcpy(memory->image, target, sizeof memory->image);
    memory->available = 1;
}

// This shows a preview only when the message matches a scene.
void scenarioVideoShow(ScenarioMemory *memory, const char *sentence, unsigned turn) {
    if (memory == NULL || sentence == NULL) return;
    unsigned seed = hashWord(sentence) + turn * 17u;  // How to draw the picture
    const Scenario3D *scene = scenarioForSentence(sentence, seed);  // Which scene to show
    if (scene == NULL) return;
    renderScenarioVideo(memory, scene, seed);
}

// This shows the scene an NPC chose and uses the topic and turn to draw it.
void scenarioVideoShowById(ScenarioMemory *memory, int scenarioId,
                           const char *keyword, unsigned turn) {
    const Scenario3D *scene = scenarioById(scenarioId);    // The scene for this topic
    if (memory == NULL || scene == NULL || keyword == NULL) return;
    renderScenarioVideo(memory, scene, hashWord(keyword) + turn * 17u);
}

