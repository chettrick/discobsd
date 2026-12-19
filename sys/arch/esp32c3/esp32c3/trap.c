/*
 * Traps on the ESP32-C3: system calls (ecall from U-mode), the system
 * timer interrupt and exceptions.  Called from locore.S with the frame.
 */
#include <sys/param.h>
#include <sys/signalvar.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/vm.h>
#include <sys/kernel.h>
#include <sys/tty.h>
#include <machine/frame.h>

#define	MCAUSE_INTR		0x80000000u
#define	CAUSE_ECALL_U		8
#define	TICK_CPU_INT		1		/* CPU interrupt the systimer is routed to */
#define	SYSTIMER_INT_CLR	(*(volatile u_int *)0x6002306c)

void uart_poll(void);
void syscall(struct trapframe *frame);

/* Raw dump straight to the UART0 FIFO: printf may be what faulted. */
#define	RAWPUT(ch) do { while (((*(volatile u_int *)0x6000001C) >> 16 & 0x3ff) > 120) ; \
			*(volatile u_int *)0x60000000 = (ch); } while (0)
static void
rawhex(u_int v)
{
	int j;

	RAWPUT(' ');
	for (j = 28; j >= 0; j -= 4) {
		u_int h = (v >> j) & 15;
		RAWPUT(h < 10 ? 48 + h : 87 + h);
	}
}

/*
 * Ticks are counted from the SYSTIMER counter, not from interrupts: while
 * interrupts are off (a flash erase can take 50 ms or more) several periods
 * pass but only one interrupt is taken.  Catch up so the time of day keeps
 * pace with the crystal.
 */
#define	TICK_PERIOD	(16000000 / HZ)
static u_int tick_last;
static int tick_started;

static void
clockintr(struct trapframe *frame)
{
	u_int now, n;

	SYSTIMER_INT_CLR = 1;		/* target 0 */
	*(volatile u_int *)0x60023004 = 1u << 30;	/* UNIT0_OP: update */
	while ((*(volatile u_int *)0x60023004 & (1u << 29)) == 0)
		;
	now = *(volatile u_int *)0x60023044;
	if (!tick_started) {
		tick_started = 1;
		tick_last = now - TICK_PERIOD;
	}
	n = (now - tick_last) / TICK_PERIOD;
	if (n == 0)
		return;
	if (n > 10 * HZ)		/* something odd: do not spin here */
		n = 10 * HZ;
	tick_last += n * TICK_PERIOD;
	uart_poll();
	while (n--)
		hardclock((caddr_t)frame->tf_pc, frame->tf_status);
}

void
trap(struct trapframe *frame)
{
	u_int cause = frame->tf_cause;
	int psig;
	time_t syst;

	if (cause & MCAUSE_INTR) {
		if ((cause & 31) == TICK_CPU_INT)
			clockintr(frame);
		if (USERMODE(frame->tf_status)) {
			syst = u.u_ru.ru_stime;
			(void)spl0();
			userret(frame->tf_pc, syst);
		}
		return;
	}
	if (cause == CAUSE_ECALL_U) {
		frame->tf_pc += INSN_SZ;
		syscall(frame);
		return;
	}
	if (!USERMODE(frame->tf_status)) {
		static int depth;

		RAWPUT('!'); RAWPUT('0' + depth);
		rawhex(cause); rawhex(frame->tf_pc); rawhex(frame->tf_tval);
		rawhex((u_int)frame); rawhex(frame->tf_ra);
		RAWPUT(13); RAWPUT(10);
		if (depth++)
			for (;;)
				;
		printf("kernel trap: cause %u pc %08x tval %08x sp %08x ra %08x\n",
		    cause, frame->tf_pc, frame->tf_tval, frame->tf_sp, frame->tf_ra);
		panic("kernel trap");
	}
	syst = u.u_ru.ru_stime;
	u.u_frame = frame;
	u.u_code = frame->tf_tval;
#ifdef TRAP_DEBUG
	printf("pid %d (%s): user trap cause %u pc %08x tval %08x\n",
	    u.u_procp->p_pid, u.u_comm, cause, frame->tf_pc, frame->tf_tval);
#endif
	switch (cause) {
	case 2:				/* illegal instruction */
		psig = SIGILL;
		break;
	case 3:				/* breakpoint */
		psig = SIGTRAP;
		break;
	case 0:				/* misaligned fetch */
	case 4:				/* misaligned load */
	case 6:				/* misaligned store */
		psig = SIGBUS;
		break;
	default:			/* access faults (PMP) */
		psig = SIGSEGV;
		break;
	}
	(void)spl0();
	psignal(u.u_procp, psig);
	userret(frame->tf_pc, syst);
}

/*
 * System call.  Number in a7, arguments in a0-a5.  Result in a0 (second
 * value in a1); t0 = 0 on success, 1 on error with the errno in a0.
 */
void
syscall(struct trapframe *frame)
{
	int psig, code;
	time_t syst;
	u_int sp;

	syst = u.u_ru.ru_stime;
	if ((u_int)frame < (u_int)&u + sizeof(u) - USIZE + 512)
		panic("stack overflow");
#ifdef UCB_METER
	cnt.v_trap++;
	cnt.v_syscall++;
#endif
	(void)spl0();
	u.u_error = 0;
	u.u_frame = frame;
	u.u_code = frame->tf_pc - INSN_SZ;

	sp = frame->tf_sp;
	if (sp < u.u_procp->p_daddr + u.u_dsize) {
		psig = SIGSEGV;
		goto bad;
	}
	if (u.u_procp->p_ssize < (size_t)__user_data_end - sp) {
		u.u_procp->p_ssize = (size_t)__user_data_end - sp;
		u.u_procp->p_saddr = sp;
		u.u_ssize = u.u_procp->p_ssize;
	}

	code = frame->tf_a7 & 0377;
	const struct sysent *callp = &sysent[0];
	if (code < nsysent)
		callp += code;
	u.u_arg[0] = frame->tf_x[10];
	u.u_arg[1] = frame->tf_x[11];
	u.u_arg[2] = frame->tf_x[12];
	u.u_arg[3] = frame->tf_x[13];
	u.u_arg[4] = frame->tf_x[14];
	u.u_arg[5] = frame->tf_x[15];
	u.u_rval = 0;
#ifdef SYSCALL_TRACE
	printf("[%d] sys %d (%x, %x, %x) pc %x\n", u.u_procp->p_pid, code, u.u_arg[0], u.u_arg[1], u.u_arg[2], frame->tf_pc);
#endif
	if (setjmp(&u.u_qsave) == 0)
		(*callp->sy_call)();

	switch (u.u_error) {
	case 0:
		frame->tf_t0 = 0;
		frame->tf_a0 = u.u_rval;
		break;
	case ERESTART:
		frame->tf_pc -= INSN_SZ;
		break;
	case EJUSTRETURN:
		break;
	default:
		frame->tf_t0 = 1;
		frame->tf_a0 = u.u_error;
		break;
	}
	goto out;
bad:
	psignal(u.u_procp, psig);
out:
	userret(frame->tf_pc, syst);
}
