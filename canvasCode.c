
    
  
#include <stdio.h>
#include <string.h>

#include "canvasCode.h"

// This clears the map by filling every row with spaces.
void wipeCanvas(char grid[ROWS][COLS]) {
    if (grid != NULL) {
        memset(grid, ' ', ROWS * sizeof grid[0]);
    }
}

// This prints the map one row at a time and stops if a write fails.
void printCanvas(const char grid[ROWS][COLS]) {
    if (grid == NULL) {
        return;
    }

    // Rows have no final zero, so print exactly COLS characters from each one.
    for (int row = 0; row < ROWS; row++) {
        if (fwrite(grid[row], 1, COLS, stdout) != COLS || putchar('\n') == EOF) {
            return;
        }
    }
}

// This draws a symbol only if its row and column are on the map.
void stampChar(char grid[ROWS][COLS], int row, int col, char symbol) {
    if (grid != NULL && row >= 0 && row < ROWS && col >= 0 && col < COLS) {
        grid[row][col] = symbol;
    }
}

// This picks one of ten symbols to show how bright a space is.
char intensityToChar(int intensity) {
    static const char shades[] = "@%#*+=-:. ";       // From darkest to lightest
    const int last = (int)sizeof shades - 2;         // The last shade before the final zero

    if (intensity <= 0) {
        return shades[0];
    }
    if (intensity >= 255) {
        return shades[last];
    }
    return shades[intensity * last / 255];
}

