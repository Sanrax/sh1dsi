#ifndef SH1_OPTIONS_H
#define SH1_OPTIONS_H

#include "settings.h"

void optionsUnlockEndings(const char *dir, unsigned endings);
void optionsLoad(const char *dir);
typedef enum { OptionsFailed, OptionsDone, OptionsTitle } OptionsResult;
OptionsResult optionsMenu(const char *dir, bool inGame);
const Settings *optionsCurrent(void);

#endif
