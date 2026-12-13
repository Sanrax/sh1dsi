#ifndef SH1_FIELD_CONTROLS_H
#define SH1_FIELD_CONTROLS_H

#include <nds.h>
#include "settings.h"

// Settings_RestoreControlDefaults has three layouts. The DSi combines
// stepping with view on one shoulder and has one field item shortcut.
static inline unsigned fieldKeys(unsigned keys, const Settings *settings)
{
    if (!settings->controller) return keys;
    unsigned first = settings->controller == 1 ? KEY_L : KEY_X;
    unsigned second = settings->controller == 1 ? KEY_R : KEY_SELECT;
    return !!(keys & first) != !!(keys & second) ? keys ^ (first|second) : keys;
}

#endif
