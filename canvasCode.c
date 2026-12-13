#include <stdio.h>
#include "canvasCode.h"

void wipeCanvas(char grid[ROWS][COLS]) {
    int r, c;
    for (r = 0; r < ROWS; r++)
        for (c = 0; c < COLS; c++)
            grid[r][c] = ' ';
}

void printCanvas(const char grid[ROWS][COLS]) {
    int r, c;
    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++)
            putchar(grid[r][c]);
        putchar('\n');
    }
}

void stampChar(char grid[ROWS][COLS], int row, int col, char symbol) {
    if (row >= 0 && row < ROWS && col >= 0 && col < COLS)
        grid[row][col] = symbol;
}

char intensityToChar(int intensity) {
    const char gradient[] = "@%#*+=-:. ";
    int levels = (int)sizeof(gradient) - 1;
    if (intensity < 0) intensity = 0;
    if (intensity > 255) intensity = 255;
    return gradient[intensity * (levels - 1) / 255];
}