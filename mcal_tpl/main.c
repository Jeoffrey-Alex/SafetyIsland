#include "Mcu.h"
#include "Port.h"
#include "Dio.h"
#include "Uart.h"
#include "Irq.h"
#include "McalLib.h" /* Debug Printf */

/* Trampoline side, in os_app.c */
extern void App_StartOS(void);

/* Trampoline side: generated tick handler (app/app/tpl_app_config.c) and tick count (port/tpl_machine_m57si.c) */
extern void ARM_TIMER_Handler(void);
extern unsigned int M57_GetTicks(void);

/* UART Call backs */
void Uart_TrasmitCompleteCbk(Uart_ErrorIdType ErrorId) { (void)ErrorId; }
void Uart_ReceiveNotif(Uart_ErrorIdType ErrorId)       { (void)ErrorId; }

/* Busy-wait delay. Touches no hardware. Not calibrated: 1 "ms" is only roughly 1 ms. */
/* CFLUX: was 10000u (10 s request came out ~1 s). Estimate: R5F on safe_rpll_996m, ~8-10 cycles per loop */
#define LOOPS_PER_MS  70000u
void App_DelayMs(unsigned int ms)
{
    volatile unsigned int i;
    while (ms-- > 0u)
    {
        for (i = 0u; i < LOOPS_PER_MS; i++) { }
    }
}

/* Called by the Trampoline task Read_GPIO3_A17 */
void App_PrintPin(unsigned int count)
{
    Dio_LevelType level = Dio_ReadChannel(DioConf_DioChannel_DioChannel_GPIO3_A17); /* Read GPIO3_A17 pin level */
    printf("[%u] tick=%u GPIO3_A17 (Dio channel 0x%x) = %s\r\n",
           count,
           M57_GetTicks(),
           (unsigned int)DioConf_DioChannel_DioChannel_GPIO3_A17,
           (level == STD_HIGH) ? "HIGH" : "LOW");
}

/* CFLUX: reset test - called by the Trampoline task, performs MCAL software reset */
void App_SoftwareReset(void)
{
    printf("MCAL: software reset now\r\n");
    Mcu_PerformReset();   /* sets SAFETY_RST_CTRL bit 7 (CHIP_RST_SW); should not return */
    for (;;) { }          /* stay here if the reset did not happen */
}

int main(void)
{
    Mcu_Init(&McuModuleConfiguration);              /* Initialize MCU */
    (void)Mcu_InitClock(McuClockSettingConfig_0);   /* Configure MCU clock */
    Port_Init(&PortConfigSet);                      /* Initialize Port using EB configuration */
    Uart_Init(&Uart_Config);                        /* Initialize UART_0, 921600 baud, 8N1 */
    (void)Irq_Init();                               /* GIC: all interrupts off/cleared (tasks run with IRQ enabled) */
    (void)Irq_Request(IRQ_NUM_SAFETY_TMR32_6, ARM_TIMER_Handler); /* GIC ID 63 -> Trampoline tick */
    Irq_Enable(IRQ_NUM_SAFETY_TMR32_6);             /* let ID 63 through; TMR32_6 starts in StartOS */

    printf("MCAL running\r\n");
    printf("MCAL reset\r\n");
    printf("Trampoline: StartOS\r\n");

    App_StartOS();                                  /* never returns */

    for (;;) { }
}