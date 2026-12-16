/*
 * os_app.c - Trampoline side of mcal_tpl.
 * Only Trampoline headers in this file (MCAL's uint32 typedef clashes with Trampoline's).
 * MCAL work is done by helper functions in main.c.
 */
#include "tpl_os.h"

/* Implemented in main.c (MCAL side) */
extern void App_PrintPin(unsigned int count);
extern void App_DelayMs(unsigned int ms);
extern void App_SoftwareReset(void);

/* Implemented in port/tpl_machine_m57si.c (Trampoline side, uses TMR32_6) */
extern void M57_WaitMs(unsigned int ms);

/* Time between two reads: now set by Alarm_1s (CYCLETIME = 1000) in app/app.oil */
#define SW_RESET_DELAY_MS   10000u  /* CFLUX: reset test - software reset after ~10 s */

/* Called from main() after the MCAL init */
void App_StartOS(void)
{
  StartOS(std);
}

/* Reads GPIO3_A17 and prints it ONCE, then ends.
   Trampoline starts it at boot (AUTOSTART) and again every 1 s (Alarm_1s in app.oil),
   so there is no loop and no wait in here any more. */
TASK(Read_GPIO3_A17)
{
  static unsigned int count = 0u;   /* static: keeps its value between activations */

  /* App_DelayMs(SW_RESET_DELAY_MS); */  /* CFLUX: reset test paused for TMR32_6 tick work */
  /* App_SoftwareReset();            */  /* CFLUX: reset test paused for TMR32_6 tick work */

  App_PrintPin(count++);
  TerminateTask();                  /* give the CPU back; Alarm_1s wakes us in 1000 ticks */
}