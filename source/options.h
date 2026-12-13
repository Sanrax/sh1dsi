#ifndef SH1_OPTIONS_H
#define SH1_OPTIONS_H

#include "settings.h"

void optionsLoad(const char *dir);
bool optionsMenu(const char *dir);
const Settings *optionsCurrent(void);

#endif
