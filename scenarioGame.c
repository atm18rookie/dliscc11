#include <stdio.h>
#include <string.h>
#include "scenarioGame.h"
#include "gen.h"
#include "dreamSprite.h"

// Each scene combines matching words, a caption, a spot count, and a sideways drift.
static const Scenario3D scenarios[SCEN_COUNT] = {
    { SCEN_BATTLE,  "battle",
      { "fight", "attack", "sword", "hit" },
      "steel answers first.", 14, 3 },
    { SCEN_HEAL,    "healing",
      { "heal", "chest", "potion", "rest" },
      "the light pours back in.", 8, 1 },
    { SCEN_TALK,    "conversation",
      { "hello", "hi", "talk", "chat" },
      "words become weather.", 10, 2 },
    { SCEN_ESCAPE,  "escape",
      { "run", "flee", "escape", "go" },
      "the exit learns your name.", 9, 5 },
    { SCEN_DANGER,  "danger",
      { "bee", "sting", "goblin", "bite" },
      "small wings, sharp math.", 12, 4 },
    { SCEN_MYSTERY, "mystery",
      { "dream", "magic", "secret", "why" },
      "the map dreams back.", 11, 2 },
    { SCEN_EXPLORE, "explore",
      { "map", "walk", "north", "look" },
      "every step redraws the world.", 10, 2 },
    { SCEN_VICTORY, "victory",
      { "win", "gold", "treasure", "done" },
      "the chest opens like a sunrise.", 13, 1 },
};

// This gives callers the catalog and its size if they ask for it.
const Scenario3D *scenarioDictionary(int *count) {
    if (count != NULL) *count = SCEN_COUNT;
    return scenarios;
}

// This checks a scene ID before looking it up.
const Scenario3D *scenarioById(int id) {
    if (id < 0 || id >= SCEN_COUNT) return NULL;
    return &scenarios[id];
}

// This uses the first keyword match in general chat or picks a fallback from the seed.
const Scenario3D *scenarioForSentence(const char *sentence, unsigned seed) {
    int i, k;
    for (i = 0; i < SCEN_COUNT; i++)
        for (k = 0; k < 4; k++)
            if (strstr(sentence, scenarios[i].keys[k]) != NULL)
                return &scenarios[i];
    // Use the remainder to get a valid scene index even when no keyword matched.
    return &scenarios[seed % SCEN_COUNT];
}

// Space is the lightest mark and @ has the highest ink weight.
static const char INK[] = " .:-=+*#%@";

// This finds the number that belongs to an ASCII mark.
static int weightOf(char c) {
    int i;
    for (i = 0; i < 10; i++)
        if (INK[i] == c) return i;
    return 0;
}

// This turns a weight back into a mark without leaving the range of the ink list.
static char charOf(int w) {
    if (w < 0) w = 0;
    if (w > 9) w = 9;
    return INK[w];
}

// This mixes the seed bits in a repeatable way.
static unsigned mixN(unsigned h) { return h * 2654435761u; }

// This paints one possible scene on a blank picture.
void scenarioGenerate(const Scenario3D *sc, unsigned seed, int frame,
                      char img[SCEN_ROWS][SCEN_COLS]) {
    int i, r, c, dy, dx;
    // Limit and wrap the sideways drift so spot centers stay within the drawing area.
    int span = SCEN_COLS - 4;
    int offset = ((frame % span) * (sc->drift % span)) % span;
    if (offset < 0) offset += span;

    // Fill the picture with spaces before any spot is drawn.
    for (r = 0; r < SCEN_ROWS; r++)
        for (c = 0; c < SCEN_COLS; c++)
            img[r][c] = ' ';

    // Vary the seed for each spot so it can get a different center and radius.
    for (i = 0; i < sc->density; i++) {
        unsigned h = mixN(seed + (unsigned)i * 97u);
        int cx  = 2 + ((int)(h % (unsigned)span) + offset) % span;
        int cy  = 1 + (int)((h >> 8) % (SCEN_ROWS - 2));
        int rad = 1 + (int)((h >> 16) % 3);
        int near = (int)((h >> 24) & 1);

        // Only draw offsets inside the radius and fade the marks toward the edge.
        for (dy = -rad; dy <= rad; dy++)
            for (dx = -rad; dx <= rad; dx++) {
                int d2 = dx * dx + dy * dy;
                int w, rr, cc;
                if (d2 > rad * rad) continue;
                w = (rad * rad - d2 + 1) * 9 / (rad * rad + 1);
                if (near) w += 3;
                if (w > 9) w = 9;
                rr = cy + dy; cc = cx + dx;
                if (rr < 0 || rr >= SCEN_ROWS || cc < 0 || cc >= SCEN_COLS)
                    continue;
                // Keep the brighter mark when two spots overlap.
                if (w > weightOf(img[rr][cc]))
                    img[rr][cc] = charOf(w);
            }
    }
}

// This gives a picture a score based on how much ink and contrast it has.
int scenarioCritic(const char img[SCEN_ROWS][SCEN_COLS]) {
    int r, c, inked = 0, contrast = 0, score;
    for (r = 0; r < SCEN_ROWS; r++)
        for (c = 0; c < SCEN_COLS; c++) {
            if (img[r][c] != ' ') inked++;
            if (c + 1 < SCEN_COLS && weightOf(img[r][c]) != weightOf(img[r][c + 1]))
                contrast++;
        }
    // Favor pictures with about 120 marked cells and add points for changes between neighbors.
    score = 100 - (inked > 120 ? inked - 120 : 120 - inked) / 2;
    if (score < 0) score = 0;
    return score + contrast / 8;
}

// This tries three pictures and uses the one with the highest score.
void scenarioGenerateBest(const Scenario3D *sc, unsigned seed, int frame,
                          char img[SCEN_ROWS][SCEN_COLS]) {
    char cand[SCEN_ROWS][SCEN_COLS];
    int salt, bestScore = -1, bestSalt = 0;
    // Each trial adds a different amount to the seed to get a different picture.
    for (salt = 0; salt < 3; salt++) {
        int sc2;
        scenarioGenerate(sc, seed + (unsigned)(salt * 7919), frame, cand);
        sc2 = scenarioCritic(cand);
        if (sc2 > bestScore) { bestScore = sc2; bestSalt = salt; }
    }
    // Draw the winner again from its seed so we only need to store one trial picture.
    scenarioGenerate(sc, seed + (unsigned)(bestSalt * 7919), frame, img);
}

// This blends the old and new pictures using their ink weights.
void scenarioMorph(const char prev[SCEN_ROWS][SCEN_COLS],
                   const char next[SCEN_ROWS][SCEN_COLS],
                   int step, int steps,
                   char out[SCEN_ROWS][SCEN_COLS]) {
    int r, c;
    // Copy the target when the blend is over or there are no steps to draw.
    if (steps <= 0 || step >= steps) {
        memmove(out, next, SCEN_ROWS * SCEN_COLS);
        return;
    }
    // Before the first step, keep the previous picture as it was.
    if (step <= 0) {
        memmove(out, prev, SCEN_ROWS * SCEN_COLS);
        return;
    }

    // Give the new weight more of the result as the transition moves forward.
    for (r = 0; r < SCEN_ROWS; r++)
        for (c = 0; c < SCEN_COLS; c++) {
            long long wp = weightOf(prev[r][c]);
            long long wn = weightOf(next[r][c]);
            int w = (int)((wp * (steps - step) + wn * step) / steps);
            out[r][c] = charOf(w);
        }
}

// This prints three frames for an already chosen scene.
static void renderScenarioVideo(ScenarioMemory *memory, const Scenario3D *sc, unsigned seed) {
    char target[SCEN_ROWS][SCEN_COLS], frame[SCEN_ROWS][SCEN_COLS];
    char row[SCEN_COLS + 1], buf[64], title[48];
    int f, r, c;

    panelTop("AGENTIC SCENARIO VIDEO");
    snprintf(buf, sizeof buf, "scenario: %s (adaptive pick)", sc->name);
    panelLine(buf);
    snprintf(buf, sizeof buf, "%s", sc->voice);
    panelLine(buf);
    // The small seed label is just the last three digits of the number used to draw.
    snprintf(buf, sizeof buf, "seed %u, critic picks best of 3", seed % 1000);
    panelLine(buf);

    // Make a target for each frame and blend it only when an earlier image exists.
    for (f = 0; f < 3; f++) {
        scenarioGenerateBest(sc, seed, f, target);
        if (memory->available)
            scenarioMorph(memory->image, target, f + 1, 3, frame);
        else
            memcpy(frame, target, sizeof frame);

        snprintf(title, sizeof title, "FRAME %d/3 - %s", f + 1, sc->name);
        panelTop(title);
        // Copy one row at a time and end it with a zero so the panel can print it as text.
        for (r = 0; r < SCEN_ROWS; r++) {
            for (c = 0; c < SCEN_COLS; c++)
                row[c] = frame[r][c];
            row[SCEN_COLS] = '\0';
            panelLine(row);
        }
        panelBot();
        // Save the target rather than the blended frame so the next transition starts from it.
        memcpy(memory->image, target, sizeof memory->image);
    }
    memory->available = 1;
    panelLine("every reply becomes a scene; scenes morph, never jump");
    panelLine("words, turn and prior scene set the frames");
    panelBot();
}

// This picks a scene in general chat and uses the whole message to set its seed.
void scenarioVideoShow(ScenarioMemory *memory, const char *sentence, unsigned turn) {
    unsigned seed = hashWord(sentence) + turn * 17u;
    renderScenarioVideo(memory, scenarioForSentence(sentence, seed), seed);
}

// This draws the selected scene using the keyword that the chat rules already matched.
void scenarioVideoShowById(ScenarioMemory *memory, int scenarioId, const char *keyword, unsigned turn) {
    const Scenario3D *scenario = scenarioById(scenarioId);
    // Stop before drawing if the ID or required input is missing.
    if (memory == NULL || scenario == NULL || keyword == NULL)
        return;
    // For this scene, the same canonical word and turn give the same target picture.
    renderScenarioVideo(memory, scenario, hashWord(keyword) + turn * 17u);
}
