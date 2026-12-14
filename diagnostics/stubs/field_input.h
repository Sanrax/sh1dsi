#include <nds.h>
enum { KEY_A = 1, KEY_SELECT = 4, KEY_START = 8 };
static inline void setBrightness(int screen, int amount) { (void)screen; (void)amount; }
static inline void bgHide(int bg) { (void)bg; }
