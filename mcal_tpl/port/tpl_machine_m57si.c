/*
 * tpl_machine_m57si.c - board functions for Trampoline on M57 Safety Island core 0
 */
#include "tpl_machine.h"
#include "tpl_machine_interface.h"
#include "tpl_os_definitions.h"

/* ---- TMR32_6 = Trampoline OS tick. MCAL Gpt is NOT used; Trampoline drives the registers. ---- */
#define REG32(a)               (*(volatile unsigned int *)(a))

/* Clock/reset controller WRAP_CK_RST (base 0x00600000) */
#define CK_RST_CLK_G_EB_2_SET  0x00600448u
#define CK_RST_SW_RST_3_CLR    0x0060092Cu
#define TMR32_6_PCLK_EB        0x00200000u   /* bit 21: register bus clock */
#define TMR32_6_TCLK_EB        0x20000000u   /* bit 29: 24 MHz count clock */
#define TMR32_6_PRST           0x00000001u   /* bit 0 : bus reset          */
#define TMR32_6_TRST           0x00000100u   /* bit 8 : timer reset        */

/* TMR32_6 registers (base 0x006C9000) */
#define TMR32_6_BASE           0x006C9000u
#define TMR32_CFG_VAL          (TMR32_6_BASE + 0x04u)
#define TMR32_CFG_UPDATE       (TMR32_6_BASE + 0x10u)
#define TMR32_TMR_EN           (TMR32_6_BASE + 0x14u)
#define TMR32_INT_EN           (TMR32_6_BASE + 0x20u)
#define TMR32_INT_CLR          (TMR32_6_BASE + 0x38u)
#define TMR32_INT_RAW          (TMR32_6_BASE + 0x3Cu)

#define TICK_COUNTS            24000u        /* 24 MHz / 24000 = 1 ms */

/* MCAL GIC dispatcher (Irq.c): acks the GIC, calls the handler registered with Irq_Request,
   ends the interrupt. Its argument is only checked for NULL, so any pointer will do. */
extern void gic_handle_irq(void *regs);

/* +1 on every TMR32_6 interrupt (1 ms). Read by M57_WaitMs and M57_GetTicks. */
static volatile unsigned int m57_tick_count = 0u;


#define OS_START_SEC_CODE
#include "tpl_memmap.h"

/* Called by StartOS. */
FUNC(void, OS_CODE) tpl_init_machine(void)
{
  /* Tasks run with IRQ enabled (CPSR 0x1F). There is no OS interrupt yet, so stop the
     GIC from signalling any IRQ to this core (one left pending by the SBL would hang us). */
  tpl_init_machine_generic();
}

/* Called by tpl_init_machine_generic() during StartOS: start the 1 ms tick timer TMR32_6 */
FUNC(void, OS_CODE) tpl_set_systick_timer(void)
{
  REG32(CK_RST_SW_RST_3_CLR)   = TMR32_6_PRST | TMR32_6_TRST;       /* out of reset */
  REG32(CK_RST_CLK_G_EB_2_SET) = TMR32_6_PCLK_EB | TMR32_6_TCLK_EB; /* clocks on    */

  REG32(TMR32_TMR_EN)     = 0u;                /* stop while configuring */
  REG32(TMR32_CFG_VAL)    = TICK_COUNTS - 1u;  /* count 0..23999         */
  REG32(TMR32_CFG_UPDATE) = 1u;                /* load CFG_VAL           */
  REG32(TMR32_INT_CLR)    = 1u;                /* clear any old flag     */
  REG32(TMR32_INT_EN)     = 1u;                /* flag may raise IRQ (GIC still blocks ID 63) */
  REG32(TMR32_TMR_EN)     = 1u;                /* start                  */
}

/* Called by tpl_primary_irq_handler (tpl_irq.S) for every IRQ, in IRQ mode, inside the kernel.
   MCAL's dispatcher calls the registered handler; for GIC ID 63 that is ARM_TIMER_Handler.
   On return, tpl_irq.S switches task if the tick made a higher-priority task ready. */
void tpl_arm_subarch_irq_handler(void)
{
  static unsigned int dummy_regs;
  gic_handle_irq(&dummy_regs);
}

/* Called by the generated ARM_TIMER_Handler() after Trampoline's SystemCounter tick */
FUNC(void, OS_CODE) ARM_TIMER_ClearFlag(void)
{
  REG32(TMR32_INT_CLR) = 1u;   /* clear the TMR32_6 flag, or the IRQ fires again at once */
  m57_tick_count++;
}

/* Step 2 test: wait 'ms' milliseconds by counting TMR32_6 interrupts (replaces step 1 polling) */
void M57_WaitMs(unsigned int ms)
{
  unsigned int start = m57_tick_count;
  while ((m57_tick_count - start) < ms) { }
}

/* Number of 1 ms ticks since StartOS */
unsigned int M57_GetTicks(void)
{
  return m57_tick_count;
}

/* Called by ShutdownOS. */
FUNC(void, OS_CODE) tpl_shutdown(void)
{
  DISABLE_FIQ();
  DISABLE_IRQ();
  while (1) { }
}

/* Idle task: runs when no task is ready. */
FUNC(void, OS_CODE) tpl_sleep(void)
{
  while (1) { __asm__ volatile ("wfi"); }
}

#define OS_STOP_SEC_CODE
#include "tpl_memmap.h"