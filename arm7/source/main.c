// SPDX-License-Identifier: CC0-1.0
// Adapted from the BlocksDS minimal ARM7 and CC0 ARM7 examples
// by Antonio Niño Díaz.
#include <nds.h>

static volatile bool powerPressed;

static void requestReboot(void)
{
    powerPressed = true;
}

int main(void)
{
    enableSound();
    readUserSettings();
    ledBlink(LED_ALWAYS_ON);
    touchInit();
    irqInit();
    fifoInit();
#ifndef LIBNDS_DEFAULT_TIMER_RTC
    systemCounterSetup();
#endif
    installSoundFIFO();
    installSystemFIFO();
    if (isDSiMode()) installCameraFIFO();
    setPowerButtonCB(requestReboot);
#ifdef LIBNDS_DEFAULT_TIMER_RTC
    initClockIRQTimer(LIBNDS_DEFAULT_TIMER_RTC);
#else
    initClockIRQSystemTask();
#endif
    irqSet(IRQ_VBLANK, inputGetAndSend);
    irqEnable(IRQ_VBLANK);

    // A normal exit can transfer control to a flashcart's bootstub. Keep
    // that path for the key chord. Power requests a console restart directly,
    // outside the interrupt handler and independently of the ARM9 menu loop.
    const unsigned exitKeys = KEY_SELECT | KEY_START | KEY_L | KEY_R;
    while (!powerPressed) {
        if (!(REG_KEYINPUT & exitKeys)) return 0;
        swiWaitForVBlank();
    }
    systemReboot();
    return 0;
}
