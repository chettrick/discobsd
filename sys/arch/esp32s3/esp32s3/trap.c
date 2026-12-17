/*
 * Traps on the ESP32-S3: system calls, the level-1 interrupts (CCOMPARE0
 * timer) and exceptions.  Called from locore.S with the saved trap frame.
 */
#include <sys/param.h>
#include <sys/signalvar.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/vm.h>
#include <sys/kernel.h>
#include <machine/frame.h>

#define	EXCCAUSE_SYSCALL	1
#define	EXCCAUSE_LEVEL1INT	4
#define	TIMER0_INTR		6	/* CCOMPARE0, level 1 */

extern u_int ccount_per_tick;
#ifdef DEBUG_HANG
u_int minsp = 0xffffffff;
#endif
#include <sys/tty.h>
extern struct tty uartttys[];
void uart_poll(void);
void syscall(struct trapframe *frame);

static inline u_int rsr_interrupt(void) { u_int v; __asm volatile ("rsr.interrupt %0" : "=a"(v)); return v; }
static inline u_int rsr_intenable(void) { u_int v; __asm volatile ("rsr.intenable %0" : "=a"(v)); return v; }
static inline u_int rsr_ccompare0(void) { u_int v; __asm volatile ("rsr.ccompare0 %0" : "=a"(v)); return v; }
static inline u_int rsr_ccount(void) { u_int v; __asm volatile ("rsr.ccount %0" : "=a"(v)); return v; }
static inline void wsr_ccompare0(u_int v) { __asm volatile ("wsr.ccompare0 %0; rsync" :: "a"(v)); }

static void
clockintr(struct trapframe *frame)
{
	u_int next = rsr_ccompare0() + ccount_per_tick;

	/* Do not fall behind by more than a tick (e.g. under a debugger). */
	if ((int)(next - rsr_ccount()) < 0)
		next = rsr_ccount() + ccount_per_tick;
	wsr_ccompare0(next);
	uart_poll();
#ifdef DEBUG_HANG
	{
		static int idleticks;
		extern int noproc;
		if (1) {
			if (++idleticks % 500 == 0 && idleticks <= 1500) {
				struct proc *p;
				for (p = proc; p < proc + NPROC; p++)
					if (p->p_stat)
						printf("hang? pid %d stat %d flag %x wchan %x pri %d comm %s\n",
						    p->p_pid, p->p_stat, p->p_flag, (u_int)p->p_wchan, p->p_pri,
						    p == u.u_procp ? u.u_comm : "");
				printf("outq %d state %x noproc %d minsp %x\n", uartttys[0].t_outq.c_cc, uartttys[0].t_state, noproc, minsp);
			}
		}
	}
#endif
	hardclock((caddr_t)frame->tf_pc, frame->tf_ps);
}

void
trap(struct trapframe *frame)
{
#ifdef DEBUG_HANG
	if ((u_int)frame < minsp && (u_int)frame > 0x3FCA0000) {
		minsp = (u_int)frame;
		if (minsp < (u_int)&u + sizeof(struct user) + 256)
			printf("LOW STACK %x (u end %x)\n", minsp, (u_int)&u + sizeof(struct user));
	}
#endif
	u_int cause = frame->tf_exccause;
	int psig;
	time_t syst;

	if (cause == EXCCAUSE_SYSCALL) {
		frame->tf_pc += INSN_SZ;
		syscall(frame);
		return;
	}
	if (cause == EXCCAUSE_LEVEL1INT) {
		u_int pend = rsr_interrupt() & rsr_intenable();

		if (pend & (1u << TIMER0_INTR))
			clockintr(frame);
		if (USERMODE(frame->tf_ps)) {
			syst = u.u_ru.ru_stime;
			(void)spl0();
			userret(frame->tf_pc, syst);
		}
		return;
	}
	if (!USERMODE(frame->tf_ps)) {
		{	/* raw dump first: printf may be what faulted; straight to the UART0 FIFO */
#define RAWPUT(ch) do { while (((*(volatile u_int *)0x6000001C) >> 16 & 0x3ff) > 120) ; *(volatile u_int *)0x60000000 = (ch); } while (0)
			static int depth;
			u_int v[5]; int i, j;
			__asm__ volatile("rsr.exccause %0" : "=r"(v[0])); __asm__ volatile("rsr.epc1 %0" : "=r"(v[1]));
			__asm__ volatile("rsr.excvaddr %0" : "=r"(v[2])); v[3] = (u_int)frame; __asm__ volatile("rsr.ps %0" : "=r"(v[4]));
			RAWPUT('!'); RAWPUT('0' + depth);
			for (i = 0; i < 5; i++) {
				RAWPUT(' ');
				for (j = 28; j >= 0; j -= 4)
					{ u_int h = (v[i] >> j) & 15; RAWPUT(h < 10 ? 48 + h : 87 + h); }
			}
			RAWPUT(13); RAWPUT(10);
			if (depth++)
				for (;;) ;
		}
		printf("kernel trap: cause %u pc %08x vaddr %08x sp %08x a0 %08x\n",
		    cause, frame->tf_pc, frame->tf_excvaddr, frame->tf_sp, frame->tf_a[0]);
		panic("kernel trap");
	}
	syst = u.u_ru.ru_stime;
	u.u_frame = frame;
	u.u_code = frame->tf_excvaddr;
	printf("pid %d (%s): user trap cause %u pc %08x vaddr %08x\n",
	    u.u_procp->p_pid, u.u_comm, cause, frame->tf_pc, frame->tf_excvaddr);
	switch (cause) {
	case 0:				/* illegal instruction */
		psig = SIGILL;
		break;
	case 6:				/* integer divide by zero */
		psig = SIGFPE;
		break;
	case 9:				/* unaligned load/store */
		psig = SIGBUS;
		break;
	default:			/* fetch/load/store errors, prohibited access */
		psig = SIGSEGV;
		break;
	}
	(void)spl0();
	psignal(u.u_procp, psig);
	userret(frame->tf_pc, syst);
}

/*
 * System call.  Number in a8, arguments in a2-a7.  Result in a2 (second
 * value in a3); a9 = 0 on success, 1 on error with the errno in a2.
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

	code = frame->tf_a[8] & 0377;
	const struct sysent *callp = &sysent[0];
	if (code < nsysent)
		callp += code;
	u.u_arg[0] = frame->tf_a[2];
	u.u_arg[1] = frame->tf_a[3];
	u.u_arg[2] = frame->tf_a[4];
	u.u_arg[3] = frame->tf_a[5];
	u.u_arg[4] = frame->tf_a[6];
	u.u_arg[5] = frame->tf_a[7];
	u.u_rval = 0;
#ifdef SYSCALL_TRACE
	printf("[%d] sys %d (%x, %x, %x) pc %x\n", u.u_procp->p_pid, code, u.u_arg[0], u.u_arg[1], u.u_arg[2], frame->tf_pc);
#endif
	if (setjmp(&u.u_qsave) == 0)
		(*callp->sy_call)();

	switch (u.u_error) {
	case 0:
		frame->tf_a[9] = 0;
		frame->tf_a[2] = u.u_rval;
		break;
	case ERESTART:
		frame->tf_pc -= INSN_SZ;
		break;
	case EJUSTRETURN:
		break;
	default:
		frame->tf_a[9] = 1;
		frame->tf_a[2] = u.u_error;
		break;
	}
	goto out;
bad:
	psignal(u.u_procp, psig);
out:
	userret(frame->tf_pc, syst);
}
