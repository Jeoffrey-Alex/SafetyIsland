/*
 *  vectors - Generic ARM exception table code
 *
 *  (c) Copyright (c) 2019-2024 Axera Semiconductor, Inc.
 *      Copyright 2019-2024 AXERA.
 *  All Rights Reserved.
 */

#include "common_spl.h"

/*
 * A macro to allow insertion of an ARM exception vector either
 * for the non-boot0 case or by a boot0-header.
 */
	.macro ARM_VECTORS
	ldr pc, _reset
	ldr	pc, _undefined_instruction
	ldr	pc, _software_interrupt
	ldr	pc, _prefetch_abort
	ldr	pc, _data_abort
	ldr	pc, _not_used
	ldr	pc, _irq
	ldr	pc, _fiq

	.endm


/*
 *************************************************************************
 *
 * Symbol _start is referenced elsewhere, so make it global
 *
 *************************************************************************
 */

	.globl _start

/*
 *************************************************************************
 *
 * Vectors have their own section so linker script can map them easily
 *
 *************************************************************************
 */

	.section ".vectors", "ax"

/*
 *************************************************************************
 *
 * Exception vectors as described in ARM reference manuals
 *
 * Uses indirect branch to allow reaching handlers anywhere in memory.
 *
 *************************************************************************
 */

_start:
	ARM_VECTORS
/*
 *************************************************************************
 *
 * Indirect vectors table
 *
 * Symbols referenced here must be defined somewhere else
 *
 *************************************************************************
 */

	.globl  _reset
	.globl	_undefined_instruction
	.globl	_software_interrupt
	.globl	_prefetch_abort
	.globl	_data_abort
	.globl	_not_used
	.globl	_irq
	.globl	_fiq


_reset:			.word reset
_undefined_instruction:	.word undefined_instruction
_software_interrupt:	.word tpl_primary_syscall_handler	/* Trampoline system call (svc #0) */
_prefetch_abort:	.word prefetch_abort
_data_abort:		.word data_abort
_not_used:		.word not_used
_irq:			.word tpl_primary_irq_handler	/* Trampoline IRQ entry (was MCAL irq, which cannot switch tasks) */
_fiq:			.word fiq

	.balignl 16,0xdeadbeef

/*
 *************************************************************************
 *
 * Interrupt handling
 *
 *************************************************************************
 */

	.align	5
undefined_instruction:
software_interrupt:
prefetch_abort:
data_abort:
not_used:
fiq:
1:
	b	1b			/* hang and never return */

	.align	5
irq:
	/* 满减栈手动转存 */
	sub	lr, lr, #4
	str	r0, [sp, #-12]!
	str	lr, [sp, #4]
	mrs	r0, spsr
	str	r0, [sp, #8]
	add	sp, sp, #12
	/* 模式切换：CPSR.M = SVC模式 */
	mrs	r0, cpsr
	eor	r0, r0, #(0x12 ^ 0x13)
	msr	spsr_cxsf, r0
	sub	r0, sp, #12
	mov	lr, pc
	movs	pc, lr

	/* 通用寄存器（R1~R12）--> 当前内核栈 pt_regs 下的 uregs[1~12] 即 ARM_r1~ARM_r12*/
	sub sp, sp, #(72-4)
	stmia	sp, {r1 - r12}
	/* 中断栈 存的 R0--> 当前内核栈 pt_regs 下的 uregs[0] 即 ARM_r0 */
	/* 当前内核态 栈帧 sp, lr_svc 及 中断栈 lr_irq, spsr_irq 及 -1 --> 当前 内核栈下 pt_regs 下的 uregs[13~17] 即 ARM_sp / ARM_lr / ARM_pc /ARM_cpsr / ARM_ORIG_r0 */
	ldmia	r0, {r3 - r5}
	add	r7, sp, #(52-4)
	mov	r6, #-1
	add	r2, sp, #(72-4)
	str	r3, [sp, #-4]!
	mov	r3, lr
	stmia	r7, {r2 - r6}

	/*调用 gic_handle_irq(struct pt_regs *regs)  */
	mov	r0, sp
	bl gic_handle_irq

	/* 现场恢复: 当前sp指向存的 ARM_r0~ARM_r12 ARM_sp ARM_lr， ARM_pc  --赋给-->   r0~r12    sp_svc  lr_svc    pc ;    并 同时   cpsr = 中断栈 里保存的 spsr_irq */
	msr	spsr_cxsf, r5
	ldmia	sp, {r0 - pc}^

