#ifndef SH1_MOVIE_H
#define SH1_MOVIE_H

#include <stdbool.h>
#include <stdio.h>

const char *movieError(void);
bool moviePlay(FILE *file);
bool moviePlayIntro(FILE *file, void (*onVBlank)(void));

#endif
