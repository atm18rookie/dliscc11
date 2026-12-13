#include <stdio.h>
#include "canvasCode.h"

// This clears old marks before drawing the next map.
void wipeCanvas(char grid[ROWS][COLS]) {
    int r, c;
    for (r = 0; r < ROWS; r++)
        for (c = 0; c < COLS; c++)
            grid[r][c] = ' ';
}

// This prints the map one row at a time.
void printCanvas(const char grid[ROWS][COLS]) {
    int r, c;
    // The grid stores individual characters, so each row needs its own newline.
    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++)
            putchar(grid[r][c]);
        putchar('\n');
    }
}

// This draws one character at a given row and column.
void stampChar(char grid[ROWS][COLS], int row, int col, char symbol) {
    // Check both indexes before writing so the mark stays inside the map.
    if (row >= 0 && row < ROWS && col >= 0 && col < COLS)
        grid[row][col] = symbol;
}

// This turns a brightness value into one ASCII shade.
char intensityToChar(int intensity) {
    // The marks go from a dense @ to an empty space.
    const char gradient[] = "@%#*+=-:. ";
    int levels = (int)sizeof(gradient) - 1;
    // Keep the input in range so the shade index is always valid.
    if (intensity < 0) intensity = 0;
    if (intensity > 255) intensity = 255;
    return gradient[intensity * (levels - 1) / 255];
}