#include <stdio.h>
#include <string.h>
#include "scenarioGame.h"
#include "gen.h"
#include "dreamSprite.h"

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

const Scenario3D *scenarioDictionary(int *count) {
    if (count != NULL) *count = SCEN_COUNT;
    return scenarios;
}

const Scenario3D *scenarioById(int id) {
    if (id < 0 || id >= SCEN_COUNT) return NULL;
    return &scenarios[id];
}

const Scenario3D *scenarioForSentence(const char *sentence, unsigned seed) {
    int i, k;
    for (i = 0; i < SCEN_COUNT; i++)
        for (k = 0; k < 4; k++)
            if (strstr(sentence, scenarios[i].keys[k]) != NULL)
                return &scenarios[i];
    return &scenarios[seed % SCEN_COUNT];
}

static const char INK[] = " .:-=+*#%@";

static int weightOf(char c) {
    int i;
    for (i = 0; i < 10; i++)
        if (INK[i] == c) return i;
    return 0;
}

static char charOf(int w) {
    if (w < 0) w = 0;
    if (w > 9) w = 9;
    return INK[w];
}

static unsigned mixN(unsigned h) { return h * 2654435761u; }

void scenarioGenerate(const Scenario3D *sc, unsigned seed, int frame,
                      char img[SCEN_ROWS][SCEN_COLS]) {
    int i, r, c, dy, dx;
    int span = SCEN_COLS - 4;
    int offset = ((frame % span) * (sc->drift % span)) % span;
    if (offset < 0) offset += span;

    for (r = 0; r < SCEN_ROWS; r++)
        for (c = 0; c < SCEN_COLS; c++)
            img[r][c] = ' ';

    for (i = 0; i < sc->density; i++) {
        unsigned h = mixN(seed + (unsigned)i * 97u);
        int cx  = 2 + ((int)(h % (unsigned)span) + offset) % span;
        int cy  = 1 + (int)((h >> 8) % (SCEN_ROWS - 2));
        int rad = 1 + (int)((h >> 16) % 3);
        int near = (int)((h >> 24) & 1);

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
                if (w > weightOf(img[rr][cc]))
                    img[rr][cc] = charOf(w);
            }
    }
}

int scenarioCritic(const char img[SCEN_ROWS][SCEN_COLS]) {
    int r, c, inked = 0, contrast = 0, score;
    for (r = 0; r < SCEN_ROWS; r++)
        for (c = 0; c < SCEN_COLS; c++) {
            if (img[r][c] != ' ') inked++;
            if (c + 1 < SCEN_COLS && weightOf(img[r][c]) != weightOf(img[r][c + 1]))
                contrast++;
        }
    score = 100 - (inked > 120 ? inked - 120 : 120 - inked) / 2;
    if (score < 0) score = 0;
    return score + contrast / 8;
}

void scenarioGenerateBest(const Scenario3D *sc, unsigned seed, int frame,
                          char img[SCEN_ROWS][SCEN_COLS]) {
    char cand[SCEN_ROWS][SCEN_COLS];
    int salt, bestScore = -1, bestSalt = 0;
    for (salt = 0; salt < 3; salt++) {
        int sc2;
        scenarioGenerate(sc, seed + (unsigned)(salt * 7919), frame, cand);
        sc2 = scenarioCritic(cand);
        if (sc2 > bestScore) { bestScore = sc2; bestSalt = salt; }
    }
    scenarioGenerate(sc, seed + (unsigned)(bestSalt * 7919), frame, img);
}

void scenarioMorph(const char prev[SCEN_ROWS][SCEN_COLS],
                   const char next[SCEN_ROWS][SCEN_COLS],
                   int step, int steps,
                   char out[SCEN_ROWS][SCEN_COLS]) {
    int r, c;
    if (steps <= 0 || step >= steps) {
        memmove(out, next, SCEN_ROWS * SCEN_COLS);
        return;
    }
    if (step <= 0) {
        memmove(out, prev, SCEN_ROWS * SCEN_COLS);
        return;
    }

    for (r = 0; r < SCEN_ROWS; r++)
        for (c = 0; c < SCEN_COLS; c++) {
            long long wp = weightOf(prev[r][c]);
            long long wn = weightOf(next[r][c]);
            int w = (int)((wp * (steps - step) + wn * step) / steps);
            out[r][c] = charOf(w);
        }
}

static void renderScenarioVideo(ScenarioMemory *memory, const Scenario3D *sc, unsigned seed) {
    char target[SCEN_ROWS][SCEN_COLS], frame[SCEN_ROWS][SCEN_COLS];
    char row[SCEN_COLS + 1], buf[64], title[48];
    int f, r, c;

    panelTop("AGENTIC SCENARIO VIDEO");
    snprintf(buf, sizeof buf, "scenario: %s (adaptive pick)", sc->name);
    panelLine(buf);
    snprintf(buf, sizeof buf, "%s", sc->voice);
    panelLine(buf);
    snprintf(buf, sizeof buf, "seed %u, critic picks best of 3", seed % 1000);
    panelLine(buf);

    for (f = 0; f < 3; f++) {
        scenarioGenerateBest(sc, seed, f, target);
        if (memory->available)
            scenarioMorph(memory->image, target, f + 1, 3, frame);
        else
            memcpy(frame, target, sizeof frame);

        snprintf(title, sizeof title, "FRAME %d/3 - %s", f + 1, sc->name);
        panelTop(title);
        for (r = 0; r < SCEN_ROWS; r++) {
            for (c = 0; c < SCEN_COLS; c++)
                row[c] = frame[r][c];
            row[SCEN_COLS] = '\0';
            panelLine(row);
        }
        panelBot();
        memcpy(memory->image, target, sizeof memory->image);
    }
    memory->available = 1;
    panelLine("every reply becomes a scene; scenes morph, never jump");
    panelLine("words, turn and prior scene set the frames");
    panelBot();
}

void scenarioVideoShow(ScenarioMemory *memory, const char *sentence, unsigned turn) {
    unsigned seed = hashWord(sentence) + turn * 17u;
    renderScenarioVideo(memory, scenarioForSentence(sentence, seed), seed);
}

void scenarioVideoShowById(ScenarioMemory *memory, int scenarioId, const char *keyword, unsigned turn) {
    const Scenario3D *scenario = scenarioById(scenarioId);
    if (memory == NULL || scenario == NULL || keyword == NULL)
        return;
    renderScenarioVideo(memory, scenario, hashWord(keyword) + turn * 17u);
}
