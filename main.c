#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "actionAnimation.h"
#include "canvasCode.h"
#include "gen.h"
#include "objectGame.h"
#include "saveGame.h"

#ifndef BITSCENE_TEST  // This builds the game when we are not running the tests.

// These names keep the health, damage and distance settings together.
enum {
    HEALTH_BAR_WIDTH = 20,  // Each mark covers one twentieth of a full bar
    HUD_LINE_SIZE = 48,     // Space for one line of text and the last zero
    TALK_RADIUS = 4,        // How far away a bee can hear the player
    STAR_HEALTH = 5         // How much health a falling star gives back
};

// This keeps track of the chest and the torch even after the player uses them.
typedef struct Landmarks {
    const Dictionary3D *chest;  // The chest on the map
    const Dictionary3D *torch;  // The torch on the map
} Landmarks;

// This finds the chest and the torch by name so we can show their status.
static Landmarks gameLandmarks(const GameState *game) {
    Landmarks landmarks = {NULL, NULL};  // We haven't found either item yet

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // The item we are checking
        if (strcmp(object->word, "chest") == 0)
            landmarks.chest = object;
        else if (strcmp(object->word, "torch") == 0)
            landmarks.torch = object;
    }
    return landmarks;
}

// This uses the same width for a player with 100 health and an opponent with 30.
static void formatHealthBar(const char *name, int health, int maximum, char line[HUD_LINE_SIZE]) {
    char bar[HEALTH_BAR_WIDTH + 1];  // Space for the bar and its ending zero

    // We round up so the bar still shows one mark if the player has only 1 HP.
    int filled = (health * HEALTH_BAR_WIDTH + maximum - 1) / maximum;

    for (int i = 0; i < HEALTH_BAR_WIDTH; i++)
        bar[i] = i < filled ? '#' : '.';
    bar[HEALTH_BAR_WIDTH] = '\0';
    snprintf(line, HUD_LINE_SIZE, "%s [%s] %d/%d", name, bar, health, maximum);
}

// This numbers each bee and goblin so we can see which one we are talking to.
static void opponentBar(const GameState *game, ChatKind kind, int index, int lost,
                        char line[HUD_LINE_SIZE]) {
    char name[20];  // The same goblin number we use beside the map
    if (kind == BEE_DIALOGUE) {
        snprintf(name, sizeof name, "Bee %d", index + 1);
        formatHealthBar(name, game->swarm[index].health + lost, NPC_MAX_HEALTH, line);
    } else {
        int number = 0;  // Count just the goblins up to this place in the object list
        for (int i = 0; i <= index; i++) {
            if (objectIsGoblin(&game->objects[i])) number++;
        }
        snprintf(name, sizeof name, "Goblin %d", number);
        formatHealthBar(name, game->objects[index].health + lost, GOBLIN_MAX_HEALTH, line);
    }
}

// This puts both health bars on every frame of a live conversation or fight.
static void playFight(const GameState *game, ChatKind kind, int index, int action,
                      const char *speaker, const char *reply, const CombatResult *hit) {
    char health[HUD_LINE_SIZE], target[HUD_LINE_SIZE];  // The bars at the end of this action
    char oldHealth[HUD_LINE_SIZE], oldTarget[HUD_LINE_SIZE];  // The bars before it landed
    int after = game->player.health;  // Health after both the hit and any drop
    int gained = 0;  // Only show the health we gained in this picture
    int lost = 0;    // Only show the damage once

    // The drop has its own picture after the attack. A charm can heal us in both.
    if (hit != NULL) {
        if (action == ACTION_DROP) {
            gained = hit->recovered;
        } else {
            after -= hit->recovered;
            gained = hit->drained;
            lost = hit->damage;
        }
    }
    formatHealthBar("You", after - gained, PLAYER_MAX_HEALTH, oldHealth);
    formatHealthBar("You", after, PLAYER_MAX_HEALTH, health);
    opponentBar(game, kind, index, lost, oldTarget);
    opponentBar(game, kind, index, 0, target);
    const ActionScene scene = {
        .speaker = speaker, .line = reply, .health = health, .target = target,
        .beforeHealth = oldHealth, .beforeTarget = oldTarget,
        .opponent = kind == GOBLIN_DIALOGUE ? 'g' : '\0'
    };
    actionPlayScene(action, game->turn, &scene);
}

// This shows the player's health, the items and how each goblin is doing.
static void showHud(const GameState *game) {
    Landmarks landmarks = gameLandmarks(game);  // The chest and torch for this game
    char health[HUD_LINE_SIZE];  // The health bar and the number beside it
    int goblin = 0;  // How many goblins we have shown so far

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // Check if this object is a goblin
        if (objectIsGoblin(object))
            printf("Goblin %d: %s\n", ++goblin,
                   object->health == 0 ? "defeated" :
                   object->alive ? "waiting" : "encountered");
    }
    formatHealthBar("Health", game->player.health, PLAYER_MAX_HEALTH, health);
    puts(health);
    if (landmarks.chest != NULL) {
        const Dictionary3D *chest = landmarks.chest;  // We check if the chest is still closed
        printf("Chest: %s\n", chest->alive ? "closed" : "open");
    }
    if (landmarks.torch != NULL) {
        const Dictionary3D *torch = landmarks.torch;  // We check if the torch is still there
        printf("t Torch: %s\n", torch->alive ? "available" : "collected");
    }
}

// This shows the player's details on the map and just the name during chat.
static void showPrompt(const GameState *game, const char *prompt) {
    putchar('\n');
    if (prompt == NULL) showHud(game);
    fputs(prompt == NULL ? "> " : prompt, stdout);
    // Show the prompt before we wait for the player to type.
    fflush(stdout);
}

// This adds the player's health and items to all three pictures in the animation.
static void playScene(const GameState *game, int action, const char *speaker,
                      const char *line, char opponent) {
    Landmarks landmarks = gameLandmarks(game);  // Which items the player has found
    char health[HUD_LINE_SIZE], items[HUD_LINE_SIZE];  // The two lines below the picture

    formatHealthBar("Health", game->player.health, PLAYER_MAX_HEALTH, health);
    snprintf(items, sizeof items, "Chest %s | t Torch %s",
             landmarks.chest != NULL && !landmarks.chest->alive ? "open" : "closed",
             landmarks.torch != NULL && !landmarks.torch->alive ? "collected" : "available");
    // We put the words, the health bar and the item details together for this scene.
    const ActionScene scene = {
        .speaker = speaker, .line = line, .health = health, .items = items, .opponent = opponent
    };
    actionPlayScene(action, game->turn, &scene);
}

// This structure keeps track of which bees and goblins are close to the player.
typedef struct EncounterView {
    unsigned nearbyBees;  // Each bit tells us if one bee can hear the player
    int nearestBee;  // The closest bee, or -1 if none can hear the player
    int arrival;  // The nearest new bee, or -1 if there isn't one
    int goblin;  // The goblin we can reach, or -1 if there isn't one
} EncounterView;

_Static_assert(NPC_COUNT <= sizeof(unsigned) * CHAR_BIT, "One bit is needed per bee");

// This checks which bees can hear the player and which goblin is in reach.
static EncounterView gameEncounterView(const GameState *game, unsigned previousBees) {
    const Player *player = &game->player;  // We measure from the player's position

    const int rangeSquared = TALK_RADIUS * TALK_RADIUS;  // The hearing distance squared
    int nearestDistanceSquared = rangeSquared + 1;  // Start just outside the hearing distance
    int arrivalDistance = rangeSquared + 1;  // We check new bees separately
    // First check for a goblin. We haven't looked for any bees yet.
    EncounterView view = {
        .nearestBee = -1, .arrival = -1,
        .goblin = goblinInReach(game->objects, game->objectCount, player->x, player->y)
    };

    for (int index = 0; index < NPC_COUNT; index++) {
        const Npc *bee = &game->swarm[index];  // The bee we are checking
        int dx = player->x - bee->x;  // How many columns apart they are
        int dy = player->y - bee->y;  // How many rows apart they are
        int distanceSquared = dx * dx + dy * dy;  // The distance squared

        if (!bee->alive || distanceSquared > rangeSquared) continue;

        // Each bee has its own bit. We check the same bit from last time to spot a new bee.
        view.nearbyBees |= 1u << index;
        if (!(previousBees & (1u << index)) && distanceSquared < arrivalDistance) {
            arrivalDistance = distanceSquared;
            view.arrival = index;
        }
        if (distanceSquared < nearestDistanceSquared) {
            nearestDistanceSquared = distanceSquared;
            view.nearestBee = index;
        }
    }
    return view;
}

// This shows the enemy's own three frames. The player's health falls on frame three.
static void enemyTurn(GameState *game, ChatKind kind, int index) {
    int before = game->player.health;  // The player's health before this enemy takes its turn
    int lost = enemyAttack(game, kind, index);  // A defeated character does nothing
    if (!lost) return;

    int bee = kind == BEE_DIALOGUE;  // Bees sting and goblins bite
    char oldBar[HUD_LINE_SIZE], newBar[HUD_LINE_SIZE];  // Player health before and after the hit
    char attacker[HUD_LINE_SIZE];  // The number and remaining health of this opponent
    char reply[HUD_LINE_SIZE];     // What this opponent says while attacking
    const char *line = bee ? "I sting back!" :
                       game->player.torch ? "Fire weakens me!" : "I bite back!";
    snprintf(reply, sizeof reply, "%s You lose %d HP.", line, lost);
    formatHealthBar("You", before, PLAYER_MAX_HEALTH, oldBar);
    formatHealthBar("You", game->player.health, PLAYER_MAX_HEALTH, newBar);
    opponentBar(game, kind, index, 0, attacker);
    const ActionScene scene = {
        .speaker = bee ? "bee" : "goblin", .line = reply,
        .beforeHealth = oldBar, .health = newBar, .target = attacker
    };
    printf("Turn %u - Enemy attack.\n", game->turn);
    actionPlayScene(bee ? ACTION_STING : ACTION_BITE, game->turn, &scene);
}

// This checks what happens when the player lands on an object.
static void applyEncounter(GameState *game, int fighting) {
    Player *player = &game->player;  // We use the player's current position

    // If two pictures share a space, we use the last one that still has an effect.
    Dictionary3D *object = lookupObject(game->objects, game->objectCount,
                                        player->x, player->y);

    if (object == NULL) {
        return;
    }

    // During a fight the goblin gets its bite in the enemy turn, never twice.
    if (objectIsGoblin(object)) {
        if (!fighting) {
            int index = (int)(object - game->objects);  // The goblin under the player
            int lost = enemyAttack(game, GOBLIN_DIALOGUE, index);  // This uses its first bite
            playScene(game, ACTION_BITE, "goblin",
                      player->torch ? "The torch weakens my bite!" : "I strike!", '\0');
            printf("A goblin bites you (-%d).\n", lost);
        }
        return;
    }

    // This stops the same object from giving the player its effect twice.
    object->alive = 0;

    if (strcmp(object->relation, "heal") == 0) {
        int before = player->health;  // How much health the player had before opening the chest
        healHealth(&player->health, object->effect);
        playScene(game, ACTION_HEAL, NULL, NULL, '\0');
        printf("The chest heals you (+%d).\n", player->health - before);
    } else if (strcmp(object->relation, "torch") == 0) {
        player->torch = 1;
        playScene(game, ACTION_TORCH, NULL, NULL, '\0');
        puts("You pick up the torch. It repels nearby bees and halves goblin bites.");
    } else if (strcmp(object->relation, "action") == 0) {
        // The torch picture here only plays an animation. The real torch is a separate item.
        actionShow(object->effect, game->turn);
        printf("The %s shows you its action.\n", object->word);
    }
}

// This moves the falling stars and gives the player health for each one they catch.
static void moveStars(GameState *game) {
    Player *player = &game->player;  // The player who can catch a star

    for (int index = 0; index < STAR_COUNT; index++) {
        Sprite *star = &game->stars[index];  // The star we are moving
        int dx;  // How far across the star is from the player
        int dy;  // How far up or down it is from the player

        spritePhysics(star);
        dx = star->x - player->x;
        dy = star->y - player->y;
        if (dx >= -2 && dx <= 2 && dy >= -1 && dy <= 1) {
            int before = player->health;  // Health before catching the star
            healHealth(&player->health, STAR_HEALTH);
            printf("You catch a falling star (+%d health).\n", player->health - before);
            // Put the star back at the top so the player can catch it again later.
            star->y = 1;
            star->vy = 0;
            star->x = (star->x * 7 + 3) % (COLS - 2) + 1;
        }
    }
}

// Walking uses one picture for all the stings. In a fight each attacker gets its own turn.
static void swarmSting(GameState *game) {
    Player *player = &game->player;  // The player can be next to several bees
    int count = npcCountAdjacent(game->swarm, NPC_COUNT, player->x, player->y);
    if (count == 0) return;
    int damage = STING_DAMAGE * count;  // Total damage from the swarm while walking
    damageHealth(&player->health, damage);
    playScene(game, ACTION_STING, "swarm", "We sting together!", '\0');
    printf("The swarm stings you for %d (%d x %d bees)!\n", damage, STING_DAMAGE, count);
}

// One bit per bee tells us who we hit. Those bees can answer before they fly away.
static void gameAdvance(GameState *game, int fighting, unsigned hitBees) {
    Player *player = &game->player;  // We check the player's health throughout the turn

    game->turn++;
    applyEncounter(game, fighting);
    if (player->health <= 0) return;

    if (fighting) {
        // A nearby goblin can join a bee fight. A defeated goblin is out of reach.
        int goblin = goblinInReach(game->objects, game->objectCount, player->x, player->y);
        if (goblin >= 0) enemyTurn(game, GOBLIN_DIALOGUE, goblin);
        // Live chat allows a bee to answer across the same distance as the player's spell.
        for (int i = 0; i < NPC_COUNT && player->health > 0; i++) {
            if (hitBees & (1u << i)) enemyTurn(game, BEE_DIALOGUE, i);
        }
        if (player->health <= 0) return;
    }

    // Picking up the torch can change what the bees do on this same turn.
    for (int index = 0; index < NPC_COUNT; index++) {
        npcThink(&game->swarm[index], player->x, player->y, player->torch);
        npcMove(&game->swarm[index]);
    }
    if (fighting) {
        // Only bees that did not already answer can sting after moving into reach.
        for (int i = 0; i < NPC_COUNT && player->health > 0; i++) {
            if (!(hitBees & (1u << i)) && npcInReach(&game->swarm[i], player->x, player->y))
                enemyTurn(game, BEE_DIALOGUE, i);
        }
    } else {
        swarmSting(game);
    }
    if (player->health > 0) moveStars(game);
}

// This shows the bar the player picked up when an opponent reached zero health.
static void showDrop(const GameState *game, ChatKind kind, int index, const CombatResult *hit) {
    int recovered = hit->recovered;  // How much of the drop fit on the bar
    char message[HUD_LINE_SIZE];  // A full player bar leaves no room for extra health
    if (recovered == 0)
        snprintf(message, sizeof message, "Health bar dropped. Already at full health.");
    else
        snprintf(message, sizeof message, "Health bar dropped! Restored %d HP.", recovered);
    puts(kind == BEE_DIALOGUE ? "Bee defeated." : "Goblin defeated.");
    playFight(game, kind, index, ACTION_DROP, "drop", message, hit);
}

// This labels the player's action with the same turn number as the enemy replies.
static void announceAttack(const GameState *game, int action) {
    printf("Turn %u - You use %s.\n", game->turn + 1u, actionById(action)->name);
}

// This lets the player fight the goblin in reach with the map key f.
static int gameFightGoblin(GameState *game, int index) {
    if (index < 0) {
        puts("No goblin is in reach.");
        return 0;
    }

    int action = actionChooseCombat("player attack", game->turn);  // Slash or stab
    CombatResult hit = combatHit(game, GOBLIN_DIALOGUE, index, action);
    char result[HUD_LINE_SIZE];  // Show only the health the goblin actually lost
    if (!hit.damage) return 0;
    announceAttack(game, action);
    snprintf(result, sizeof result, "The goblin lost %d HP.", hit.damage);
    playFight(game, GOBLIN_DIALOGUE, index, action, "you", result, &hit);
    printf("Goblin health: %d/%d.\n", hit.remaining, GOBLIN_MAX_HEALTH);
    if (hit.remaining == 0)
        showDrop(game, GOBLIN_DIALOGUE, index, &hit);
    return 1;
}

// This uses one swing for every bee in reach. Each bee gets its own roll and bar.
static unsigned gameAttack(GameState *game) {
    unsigned hitBees = 0;  // Each bit marks a bee hit by this swing
    int action = actionChooseCombat("player attack", game->turn);  // Slash or stab
    announceAttack(game, action);
    playScene(game, action, "you", "I swing at the nearby bees.", '\0');

    for (int index = 0; index < NPC_COUNT; index++) {
        if (!npcInReach(&game->swarm[index], game->player.x, game->player.y)) continue;
        CombatResult hit = combatHit(game, BEE_DIALOGUE, index, action);
        char bar[HUD_LINE_SIZE];  // Show the new health even if two bees share a space
        hitBees |= 1u << index;
        printf("You hit bee %d with a %s for %d HP.\n",
               index + 1, actionById(action)->name, hit.damage);
        opponentBar(game, BEE_DIALOGUE, index, 0, bar);
        puts(bar);
        if (!hit.remaining) showDrop(game, BEE_DIALOGUE, index, &hit);
    }
    if (!hitBees) printf("Your %s cuts empty air.\n", actionById(action)->name);
    return hitBees;
}

// These directions are used when we show the exits or give the player a hint.
static const struct {
    int dx;             // Moving east adds 1 to the column
    int dy;             // Moving south adds 1 to the row
    const char *label;  // The direction and the key to press
} directions[] = {
    {0, -1, "north (w)"}, {-1, 0, "west (a)"},
    {0,  1, "south (s)"}, { 1, 0, "east (d)"}
};

// This shows which ways the player can move from this space.
static void showExits(const Player *player) {
    int available = 0;  // How many directions we have printed

    fputs("Exits:", stdout);
    for (size_t i = 0; i < sizeof directions / sizeof directions[0]; i++) {
        if (!isWall(player->x + directions[i].dx, player->y + directions[i].dy)) {
            printf("%s%s", available == 0 ? " " : ", ", directions[i].label);
            available++;
        }
    }
    if (available == 0) fputs(" none", stdout);
    puts(".");
}

// This tells the player when a new bee or goblin comes close enough to talk.
static void announceEncounters(const GameState *game, EncounterView before,
                               EncounterView view) {
    const Player *player = &game->player;  // Where the player is and how much health they have
    if (player->health <= 0) return;

    if (view.arrival >= 0) {
        const Npc *bee = &game->swarm[view.arrival];  // The closest bee that just came near
        // A bee can hear us from further away than the j key reaches.
        if (npcCountAdjacent(game->swarm, NPC_COUNT, player->x, player->y) > 0) {
            puts("Bee encounter! Use t to talk or fight, or j to hit nearby bees.");
        } else {
            puts("Bee encounter! Use t to fight in chat. Move closer to use j.");
        }
        playScene(game, ACTION_BEE_ENCOUNTER, "bee", npcTalk(bee, game->turn), '\0');
    }
    if (view.goblin >= 0 && view.goblin != before.goblin) {
        const Dictionary3D *goblin = &game->objects[view.goblin];  // The goblin now in reach
        puts("Goblin encounter! Use g to talk or fight, or f to attack on the map.");
        playScene(game, ACTION_GOBLIN_ENCOUNTER, "goblin",
                  goblinReply(goblin, NULL, player->torch), '\0');
    }
}

// This draws the map and counts how many bees are following each plan.
static void drawMap(const GameState *game, char grid[ROWS][COLS], int goals[]) {
    const Player *player = &game->player;  // We draw the player last
    const Dictionary3D *torch = gameLandmarks(game).torch;  // Where the torch started
    char playerSymbol = player->symbol;  // The player's usual map symbol

    // We draw the floor first. The items and goblins go over the action pictures.
    for (int row = 0; row < ROWS; row++) {
        for (int column = 0; column < COLS; column++) {
            grid[row][column] = isWall(column, row)
                ? '#' : floorChar(column, row, (int)(game->turn % 2));
        }
    }
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // Check for an action picture
        if (strcmp(object->relation, "action") == 0) stampObject(grid, object);
    }

    for (int i = 0; i < STAR_COUNT; i++)
        stampSprite(grid, &game->stars[i], player->x, player->y);
    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *bee = &game->swarm[i];  // Only living bees show up on the map
        if (bee->alive) {
            stampChar(grid, bee->y, bee->x, npcSymbol(bee, player->x, player->y));
            goals[bee->goal]++;
        }
    }

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // Check for an item or a goblin
        if (strcmp(object->relation, "action") != 0) stampObject(grid, object);
    }

    // Use & so we can tell when the player is standing on the torch space.
    if (torch != NULL && player->x == torch->x && player->y == torch->y)
        playerSymbol = '&';
    stampChar(grid, player->y, player->x, playerSymbol);
}

// This prints the map, the player's position and what the nearby enemies are doing.
static void gameRender(const GameState *game, EncounterView before) {
    char grid[ROWS][COLS];  // This holds one character for each map space
    const Player *player = &game->player;  // We use the player's position to show the exits
    // Check who is nearby now and who was already here.
    EncounterView view = gameEncounterView(game, before.nearbyBees);
    int goals[GOAL_WANDER + 1] = {0};  // A separate count for each bee plan

    announceEncounters(game, before, view);
    drawMap(game, grid, goals);

    putchar('\n');
    printCanvas(grid);
    puts("Map: @ you  # wall  ## closed chest  () open chest  g goblin");
    puts("     t torch spot  & you at the torch  * + : swarm and stars");
    puts("     G defeated goblin  Other patterns preview actions once.");
    printf("Turn: %u   Position: (%d, %d)\n", game->turn, player->x, player->y);
    showExits(player);
    printf("Swarm: %d chase, %d flee, %d guard, %d wander\n",
           goals[GOAL_CHASE], goals[GOAL_FLEE], goals[GOAL_GUARD], goals[GOAL_WANDER]);

    if (player->health > 0 && view.nearestBee >= 0) {
        const Npc *bee = &game->swarm[view.nearestBee];  // The closest bee the player can talk to
        printf("A bee says: \"%s\" (%s)\n",
               npcTalk(bee, game->turn), npcGoalName(bee->goal));
    }
    if (player->health > 0 && view.goblin >= 0)
        printf("A goblin is in reach with %d/%d health. Enter f to fight or g to talk.\n",
               game->objects[view.goblin].health, GOBLIN_MAX_HEALTH);
}

// This structure stores the information we need to give the player a hint.
typedef struct Hint {
    const char *item;       // The name of the closest item we can reach
    const char *direction;  // Which way to move first
    int distance;           // How many steps it takes to get there
} Hint;

// This checks if we can reach an item in fewer steps than the last one.
static void considerPickup(Hint *hint, const Dictionary3D *item, const Player *player) {
    // The chest covers four spaces. We can open it from any one of them.
    for (int row = 0; row < item->height; row++) {
        for (int col = 0; col < item->width; col++) {
            if (item->stamp[row][col] == ' ') continue;

            int nextX, nextY;  // The first space to move to
            // The distance tells us how many steps we need. A value of -1 means there's no path.
            int distance = shortestPath(player->x, player->y, item->x + col,
                                        item->y + row, &nextX, &nextY);
            // If two paths take the same number of steps, keep the first one.
            if (distance < 0 || distance >= hint->distance) continue;

            hint->item = item->word;
            hint->distance = distance;
            hint->direction = NULL;
            // Match the first step to a direction so we can tell the player which key to press.
            for (size_t i = 0; i < sizeof directions / sizeof directions[0]; i++) {
                if (player->x + directions[i].dx == nextX &&
                    player->y + directions[i].dy == nextY) {
                    hint->direction = directions[i].label;
                    break;
                }
            }
        }
    }
}

// This tells the player how to get to the nearest chest or torch without using a turn.
static void gameShowHint(const GameState *game) {
    Hint hint = {NULL, NULL, ROWS * COLS};  // Start with more steps than any path needs
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *item = &game->objects[i];  // The object we are checking
        if (item->alive && (strcmp(item->relation, "heal") == 0 ||
                            strcmp(item->relation, "torch") == 0)) {
            considerPickup(&hint, item, &game->player);
        }
    }
    if (hint.item == NULL) {
        puts("No reachable chest or torch remains.");
    } else if (hint.distance == 0) {
        printf("You are at the %s.\n", hint.item);
    } else if (hint.direction != NULL) {
        printf("Shortest route to the %s: %d step%s. First move: %s.\n",
               hint.item, hint.distance, hint.distance == 1 ? "" : "s", hint.direction);
    }
}

// These names tell the game what to do with each command.
typedef enum Command {
    UNKNOWN_COMMAND, COMMAND_HANDLED,
    NORTH, SOUTH, WEST, EAST,
    ATTACK, FIGHT, NPC_CHAT, GOBLIN_CHAT, CHAT, VIDEO,
    SAVE, LOAD, HISTORY, HINT, WORDS, HELP, QUIT
} Command;

// This structure lets the player use a single key or type the whole command.
typedef struct CommandName {
    char key;  // The shortcut key
    const char *word;  // The full command
    Command command;  // What the game does for either one
} CommandName;

// For example, typing w or north moves the player the same way.
static const CommandName commands[] = {
    {'w', "north", NORTH},
    {'s', "south", SOUTH},
    {'a', "west", WEST},
    {'d', "east", EAST},
    {'j', "attack", ATTACK},
    {'f', "fight", FIGHT},
    {'t', "talk", NPC_CHAT},
    {'g', "talk goblin", GOBLIN_CHAT},
    {'c', "chat", CHAT},
    {'v', "video", VIDEO},
    {'o', "save", SAVE},
    {'l', "load", LOAD},
    {'h', "history", HISTORY},
    {'m', "hint", HINT},
    {'k', "words", WORDS},
    {'?', "help", HELP},
    {'q', "quit", QUIT}
};

// This copies the part of the text we need and changes the letters to lowercase.
static int copyLowercase(char word[COMMAND_LINE_SIZE], const char *text, size_t length) {
    if (length >= COMMAND_LINE_SIZE) return 0;
    for (size_t i = 0; i < length; i++)
        word[i] = (char)tolower((unsigned char)text[i]);
    word[length] = '\0';
    return 1;
}

// This checks if the player typed a shortcut or a full command.
static Command readCommand(const char *input) {
    char word[COMMAND_LINE_SIZE];  // What the player typed in lowercase
    if (!copyLowercase(word, input, strlen(input))) return UNKNOWN_COMMAND;

    if (!strcmp(word, "talk bee") || !strcmp(word, "talk bees")) return NPC_CHAT;
    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++) {
        if ((word[0] == commands[i].key && word[1] == '\0') ||
            strcmp(word, commands[i].word) == 0)
            return commands[i].command;
    }
    return UNKNOWN_COMMAND;
}

// This shows the commands and explains which ones use a turn.
static void showHelp(void) {
    puts("Move: w north, a west, s south, d east. j attack bees.");
    puts("Bees hear you within four tiles. The j key hits your tile and its neighbours.");
    puts("Use f to fight or g to talk to a goblin on this tile or one step away.");
    puts("m shortest route to a chest or torch. t talk to a nearby bee.");
    puts("c chat anywhere. Name a nearby bee or goblin to fight. Distant chat is a preview.");
    puts("Live chat: attack, fight, slash, stab, charm, spell, luna or luma.");
    puts("Survivors strike back, even after charm. Defeated enemies drop health.");
    puts("k lists NPC words and aliases. In chat, use /words.");
    puts("v replay chat. o save. l load. h last 10 commands. ? help. q quit.");
    puts("A valid move, j, an in-range f or a live chat hit costs one turn.");
    puts("Save includes recent commands and chat. Keep personal details out of the game.");
}

// This tells the player whether the game was saved to the file.
static void saveProgress(const GameState *game) {
    if (saveGame(game)) {
        puts("Saved to save.txt.");
    } else {
        puts("Save failed. Check the folder permissions, file type and free space.");
    }
}

// This links the words in alphabetical order without moving them in the dictionary.
typedef struct TopicLink {
    const ChatWord *topic;    // The word and other ways to say it
    struct TopicLink *next;  // The next word, or NULL at the end of the list
} TopicLink;

// This puts a new word in the right place in the alphabetical list.
static void insertTopic(TopicLink **place, TopicLink *entry) {
    // We skip the words that come before the new word.
    // We keep track of the link to change in case the new word goes first.
    while (*place != NULL && strcmp((*place)->topic->keyword, entry->topic->keyword) < 0) {
        place = &(*place)->next;
    }
    // Link the new word to the rest of the list before we change the previous link.
    entry->next = *place;
    *place = entry;
}

// This prints the words in alphabetical order with the other phrases we can use.
static void showWordIndex(void) {
    size_t count;  // How many words are in the dictionary
    const ChatWord *words = chatDictionary(&count);  // The words used in chat
    TopicLink links[CHAT_WORD_LIMIT];  // One link for each word in the list
    TopicLink *first = NULL;           // The list starts empty
    for (size_t i = 0; i < count; i++) {
        links[i].topic = &words[i];
        insertTopic(&first, &links[i]);
    }

    puts("Chat words. In c, try goblin or bees, then one of these words.");
    for (const TopicLink *p = first; p != NULL; p = p->next) {
        const ChatWord *topic = p->topic;  // The word we are printing
        printf("  %-10s", topic->keyword);
        for (size_t i = 0; i < sizeof topic->aliases / sizeof topic->aliases[0]; i++) {
            if (topic->aliases[i] == NULL) break;
            printf("%s%s", i == 0 ? " " : ", ", topic->aliases[i]);
        }
        putchar('\n');
    }
}

// This records the command and handles the ones we can use on the map and in chat.
static Command processCommand(GameState *game, const char *line, int inChat) {
    Command action = readCommand(inChat ? line + 1 : line);  // Skip the first slash in chat

    if (action == LOAD) {
        CommandHistory previous = game->history;  // Commands we typed before loading
        EncounterView before = gameEncounterView(game, 0);  // Who was nearby before loading
        int loaded = loadGame(game);  // This is 1 if the game loaded

        // If load is our first command, we use the saved history. Otherwise we keep our own.
        if (loaded && previous.count > 0) game->history = previous;
        addHistory(&game->history, line);
        if (!loaded) {
            puts("Load failed. save.txt is missing, unreadable, or invalid.");
            return COMMAND_HANDLED;
        }
        puts("Loaded from save.txt.");
        gameRender(game, before);
        return LOAD;
    }

    // Print the last ten commands before adding this history request to the list.
    if (action == HISTORY) printHistory(&game->history);
    addHistory(&game->history, line);

    switch (action) {
    case HISTORY:
        break;
    case SAVE:
        saveProgress(game);
        break;
    case WORDS:
        showWordIndex();
        break;
    case VIDEO:
        chatVideoShow(&game->chat);
        break;
    case UNKNOWN_COMMAND:
        puts(inChat ? "Enter /help for chat commands." : "Enter ? for help.");
        break;
    default:
        return action;
    }
    return COMMAND_HANDLED;
}

// This tells the player which words work and how to leave the chat.
static void showNpcWords(int freeChat) {
    if (freeChat) {
        panelLine("Type goblin or bees to pick a speaker.");
        panelLine("You can also say: charm goblin");
    }
    panelLine("talk   move   attack   charm   spell");
    panelLine("One turn per attack, including replies.");
    panelLine("Attack, fight, stab or slash: 10 or 20.");
    panelLine("Charm drains 5. Survivors fight back.");
    panelLine("Sting: 5. Bite: 10, or 5 with a torch.");
    panelLine("Spell hits for 10. Luna or Luma for 15.");
    panelLine("Chant charm spell luna for one Luna hit.");
    panelLine("A defeat restores up to 15 health.");
    if (freeChat) panelLine("No nearby target? Preview only.");
    panelLine("Try negotiate, then yes or no.");
    panelLine("/words  /scene  /video  /help  /quit");
    panelLine("Talk and replay use no turns.");
}

// This gets the name we show and save with each reply.
static const char *speakerName(ChatKind kind) {
    if (kind == BEE_DIALOGUE) return "bee";
    if (kind == GOBLIN_DIALOGUE) return "goblin";
    return "bot";
}

// This lets a nearby character react to the torch or its own health.
static const char *nearbyReply(const GameState *game, ChatKind kind, int index,
                               const char *keyword) {
    if (kind == BEE_DIALOGUE)
        return npcReply(&game->swarm[index], keyword, game->turn);
    return goblinReply(&game->objects[index], keyword, game->player.torch);
}

// This starts a chat on the map or lets us pick a character from anywhere.
static void openConversation(GameState *game, ChatKind kind, int index) {
    panelTop(kind == GENERAL_CHAT ? "CHAT" : kind == BEE_DIALOGUE ? "BEE CHAT" : "GOBLIN CHAT");
    showNpcWords(kind == GENERAL_CHAT);
    panelBot();
    if (kind != GENERAL_CHAT) {
        const char *name = speakerName(kind);  // The character in reach
        const char *greeting = nearbyReply(game, kind, index, NULL);  // The opening line
        int action = kind == BEE_DIALOGUE ? ACTION_BEE_TALK : ACTION_GOBLIN_TALK;  // Who talks
        chatLogLine(&game->chat, name, greeting);
        playFight(game, kind, index, action, name, greeting, NULL);
    }
}

// This remembers which real character answered, even if another bee moves closer.
typedef struct LiveChat {
    Conversation chat;    // The speaker, the offer and whether we are friends
    int index;            // A place in the swarm or object list, or -1 for a preview
    int locked;           // The t and g keys keep us with the same speaker
    const ChatWord *last; // The last word we can show again with /scene
} LiveChat;

// This looks for a real speaker when we name a character in general chat.
static int findSpeaker(const GameState *game, ChatKind kind) {
    EncounterView view = gameEncounterView(game, 0);  // Characters in hearing or fighting range
    if (kind == BEE_DIALOGUE) return view.nearestBee;
    if (kind == GOBLIN_DIALOGUE) return view.goblin;
    return -1;
}

// This plays a reply once. Replaying the words later cannot cause another hit.
static void showReply(GameState *game, const LiveChat *live, const char *line,
                      const char *reply, const CombatResult *hit) {
    ChatKind kind = live->chat.speaker;  // The character shown in the picture
    const char *name = speakerName(kind);  // The same name goes in the chat log
    int action = chatAction(live->last, kind);  // The three pictures for this reply
    chatLogLine(&game->chat, "you", line);
    chatLogLine(&game->chat, name, reply);
    if (live->index >= 0)
        playFight(game, kind, live->index, action, name, reply, hit);
    else
        actionChatReplay(action, name, reply);
}

// This tells the player what the hit did before the rest of the swarm moves.
static void fightReply(char reply[CHAT_TEXT_CAPACITY], ChatKind kind, int action,
                       const CombatResult *hit) {
    if (!hit->remaining) {
        snprintf(reply, CHAT_TEXT_CAPACITY, "You took my last %d HP! I dropped a health bar.",
                 hit->damage);
    } else if (action == ACTION_CHARM) {
        snprintf(reply, CHAT_TEXT_CAPACITY, "You drained %d HP! I can still %s.",
                 hit->damage, kind == BEE_DIALOGUE ? "sting" : "bite");
    } else {
        const char *move = action == ACTION_LUMA ? "Luna" :
                           action == ACTION_SPELL ? "Your spell" : "Your hit";
        snprintf(reply, CHAT_TEXT_CAPACITY, "%s took %d HP! I have %d left.",
                 move, hit->damage, hit->remaining);
    }
}

// This takes one turn for a real hit, including any bite, stings and falling stars.
// Return zero when the fight ends so we cannot hit a defeated character again.
static int chatFight(GameState *game, const LiveChat *live, const char *line) {
    ChatKind kind = live->chat.speaker;  // Only the character in this chat takes the hit
    int index = live->index;  // Keep the same opponent for the whole turn
    int action = live->last->action;  // The attack or spell we chose
    CombatResult hit = combatHit(game, kind, index, action);
    char reply[CHAT_TEXT_CAPACITY];  // The character's answer saved with the command

    if (!hit.damage) return 0;
    announceAttack(game, action);
    fightReply(reply, kind, action, &hit);
    showReply(game, live, line, reply, &hit);
    if (action == ACTION_CHARM) printf("Charm restored %d HP.\n", hit.drained);
    if (hit.remaining == 0)
        showDrop(game, kind, index, &hit);

    // Pick the same bee that was attacked, even when another bee is closer.
    unsigned hitBees = kind == BEE_DIALOGUE ? 1u << index : 0u;
    gameAdvance(game, 1, hitBees);
    if (game->player.health == 0 || !hit.remaining) return 0;

    // A wounded bee can fly away while the player is talking to it.
    if (kind == BEE_DIALOGUE) {
        EncounterView view = gameEncounterView(game, 0);  // Check this bee, not just the nearest
        if (!(view.nearbyBees & (1u << index))) {
            puts("The bee flew out of hearing range.");
            return 0;
        }
        printf("Bee %d now plans to %s.\n", index + 1, npcGoalName(game->swarm[index].goal));
    }
    // The player may have lost health after the attack picture finished.
    char bar[HUD_LINE_SIZE];  // The two bars after all the changes this turn
    printf("Turn %u after the fight:\n", game->turn);
    formatHealthBar("You", game->player.health, PLAYER_MAX_HEALTH, bar);
    puts(bar);
    opponentBar(game, kind, index, 0, bar);
    puts(bar);
    return 1;
}

// This checks the speaker and reply before changing a deal or spending a turn.
static int replyToChat(GameState *game, LiveChat *live, const char *line) {
    ChatKind target;  // The character named in the message
    const ChatWord *word = chatFindWord(line, &target);  // One action from the guide
    if (word == NULL) {
        puts("Try one word: talk, move, attack, charm, spell, luna or negotiate.");
        return 1;
    }

    LiveChat next = *live;  // An invalid answer must not cancel an offer
    if (target != GENERAL_CHAT && target != next.chat.speaker) {
        if (live->locked) {
            printf("You are talking to the %s. Use /quit then c to switch.\n",
                   speakerName(live->chat.speaker));
            return 1;
        }
        next.chat = (Conversation){.speaker = target};
        next.index = findSpeaker(game, target);
    }

    const char *reply = chatAnswer(&next.chat, word);  // The answer and any change of mood
    if (reply == NULL) {
        puts("Say negotiate to a bee or goblin before answering yes or no.");
        return 1;
    }
    next.last = word;
    *live = next;
    if (combatAction(word->action)) {
        if (live->index >= 0) return chatFight(game, live, line);
        puts("Preview only. Move near a bee or goblin and use t or g to fight.");
    }
    if (live->index >= 0 && word->action == ACTION_TORCH) {
        reply = nearbyReply(game, live->chat.speaker, live->index, word->keyword);
    }
    showReply(game, live, line, reply, NULL);
    return 1;
}

// This keeps asking for input until we get a usable line or the input ends.
static int nextLine(GameState *game, const char *prompt, char line[COMMAND_LINE_SIZE]) {
    for (;;) {
        showPrompt(game, prompt);
        // The result tells us if we got a line, a bad entry or the end of the input.
        InputResult result = readInputLine(stdin, line, COMMAND_LINE_SIZE);
        if (result == INPUT_END) return 0;
        if (result == INPUT_INVALID) {
            addHistory(&game->history, "(invalid input)");
            printf("Invalid input. Use up to %d printable ASCII bytes or tabs.\n",
                   COMMAND_LINE_SIZE - 1);
        } else if (line[0] != '\0') {
            return 1;
        }
    }
}

// This lets the player keep talking or fighting until they leave or the fight ends.
static void runChat(GameState *game, ChatKind kind, int index) {
    char line[COMMAND_LINE_SIZE];  // One message or command
    LiveChat live = {.chat.speaker = kind, .index = index, .locked = index >= 0};
    EncounterView before = gameEncounterView(game, 0);  // Who was nearby before the fight
    unsigned start = game->turn;  // Only redraw the map if something moved

    openConversation(game, kind, index);
    while (game->player.health > 0) {
        const char *prompt = live.chat.speaker == BEE_DIALOGUE ? "bee> " :
                             live.chat.speaker == GOBLIN_DIALOGUE ? "goblin> " : "chat> ";
        if (!nextLine(game, prompt, line)) break;

        // Handle scene controls here and record them just once in the command history.
        if (!strcmp(line, "/scene") || !strcmp(line, "animate") || !strcmp(line, "action")) {
            addHistory(&game->history, line);
            if (live.last == NULL)
                puts("Try a chat word first, then /scene.");
            else
                scenarioVideoShowById(&game->scenario, live.last->scenario, live.last->keyword, 0);
            continue;
        }
        if (line[0] != '/') {
            addHistory(&game->history, line);
            if (!replyToChat(game, &live, line)) {
                if (game->player.health > 0) puts("Back on the map. Use v to replay.");
                break;
            }
            continue;
        }

        Command command = processCommand(game, line, 1);  // Slash commands share the map rules
        if (command == LOAD) return;  // The load already drew the restored map
        if (command == QUIT) break;
        if (command == HELP) {
            panelTop("CHAT HELP");
            showNpcWords(!live.locked);
            panelLine("/scene shows a larger picture.");
            panelLine("/video replays the last few messages.");
            panelLine("/history shows the last ten commands.");
            panelLine("/save and /load use save.txt.");
            panelLine("/quit returns to the map.");
            panelBot();
        } else if (command != COMMAND_HANDLED) {
            puts("Enter /help for chat commands.");
        }
    }
    if (game->turn != start) gameRender(game, before);
}

// This moves the player one space and tells us if the move worked.
static int move(GameState *game, Command action) {
    Player *player = &game->player;  // The player we are moving
    int x = player->x;  // The column before the move
    int y = player->y;  // The row before the move

    int dx = (action == EAST) - (action == WEST);  // 1 for east, -1 for west, 0 otherwise
    int dy = (action == SOUTH) - (action == NORTH);  // 1 for south, -1 for north, 0 otherwise

    playerMove(player, dx, dy);
    if (player->x == x && player->y == y) {
        puts("A wall blocks the way.");
        return 0;
    }
    return 1;
}

// This handles a map command and returns 1 if the player used a turn.
static int mapCommand(GameState *game, Command action, EncounterView before, unsigned *hitBees) {
    switch (action) {
    case NORTH:
    case SOUTH:
    case WEST:
    case EAST:
        return move(game, action);
    case ATTACK:
        *hitBees = gameAttack(game);
        return 1;
    case FIGHT:
        return gameFightGoblin(game, before.goblin);
    case NPC_CHAT:
        if (before.nearestBee < 0) {
            puts("No bee is close enough to hear you.");
        } else {
            runChat(game, BEE_DIALOGUE, before.nearestBee);
        }
        break;
    case GOBLIN_CHAT:
        if (before.goblin < 0) {
            puts("No goblin is close enough to hear you.");
        } else {
            runChat(game, GOBLIN_DIALOGUE, before.goblin);
        }
        break;
    case CHAT:
        runChat(game, GENERAL_CHAT, -1);
        break;
    case HINT:
        gameShowHint(game);
        break;
    case HELP:
        showHelp();
        break;
    default:
        break;
    }
    return 0;
}

// This starts the game and keeps asking the player what to do until the game ends.
int main(void) {
    GameState game;                 // The player's progress in this game
    char line[COMMAND_LINE_SIZE];   // One command at a time

    gameInit(&game);
    puts("BitScene adventure");
    showHelp();
    gameRender(&game, (EncounterView){.nearestBee = -1, .goblin = -1});

    while (game.player.health > 0 && !feof(stdin) && !ferror(stdin)) {
        if (!nextLine(&game, NULL, line)) break;

        Command action = processCommand(&game, line, 0);  // Check the commands that also work in chat
        if (action == QUIT) break;
        if (action == LOAD || action == COMMAND_HANDLED) continue;

        EncounterView before = gameEncounterView(&game, 0);  // Who was close before this turn
        // The bees and stars only move if the player's command used a turn.
        unsigned hitBees = 0;  // New turn, so no bee has taken a hit yet
        if (mapCommand(&game, action, before, &hitBees)) {
            gameAdvance(&game, action == ATTACK || action == FIGHT, hitBees);
            gameRender(&game, before);
        }
    }

    if (game.player.health == 0) {
        showHud(&game);
        puts("Game over. You ran out of health.");
    }
    puts("Thanks for playing.");
    return ferror(stdin) ? 1 : 0;
}

#endif

