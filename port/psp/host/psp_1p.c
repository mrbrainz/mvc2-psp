/* Single-player PSP (P61-P64): player 2 is never connected
 * (plat_pad_connected, slot 0 only), so the game already keeps P2 out and
 * its main-menu cursor skips VS (func_00128CA0 needs both pads). What is
 * left are the empty side's debug-text prompts, blanked here before boot:
 *   PRESS START BUTTON / NO CHALLENGER (residual_00172B70, func_003D7350)
 * An empty string still takes a text record but draws nothing. */
extern char gPressStartLabel_004B5640[];
extern char gNoChallengerLabel_004B5630[];

void psp_1p_init(void)
{
    gPressStartLabel_004B5640[0] = 0;
    gNoChallengerLabel_004B5630[0] = 0;
}

/* Main menu (P62): the cursor skips VS when func_00128CA0 != 0, which the
 * game returns unless both D_004F8010 and D_004F8014 are 1. Those read 1 on
 * PSP, so report "not both" always (the game's own skip; only caller is
 * func_00128CD0). */
int __wrap_func_00128CA0(void)
{
    return 1;
}
