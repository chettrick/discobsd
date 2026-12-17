/*
 * Signal delivery for the ESP32-C3 port (RV32 ilp32 user ABI).
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/signalvar.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <machine/frame.h>

void
sendsig(sig_t p, int sig, long mask)
{
	struct sigframe {
		int	sf_space[4];
		struct	sigcontext sf_sc;
	};
	struct trapframe *regs = u.u_frame;
	struct sigframe *sfp;
	int oonstack, i;

	oonstack = u.u_sigstk.ss_flags & SA_ONSTACK;
	if ((u.u_psflags & SAS_ALTSTACK) && !(u.u_sigstk.ss_flags & SA_ONSTACK) &&
	    (u.u_sigonstack & sigmask(sig))) {
		sfp = (struct sigframe *)(u.u_sigstk.ss_base + u.u_sigstk.ss_size);
		u.u_sigstk.ss_flags |= SA_ONSTACK;
	} else
		sfp = (struct sigframe *)(regs->tf_sp & ~15);
	sfp--;
	if (!(u.u_sigstk.ss_flags & SA_ONSTACK)) {
		if ((caddr_t)sfp < (caddr_t)u.u_procp->p_daddr + u.u_dsize) {
			fatalsig(SIGILL);
			return;
		}
		if (u.u_procp->p_ssize < (size_t)__user_data_end - (u_int)sfp) {
			u.u_procp->p_ssize = (size_t)__user_data_end - (u_int)sfp;
			u.u_procp->p_saddr = (u_int)sfp;
			u.u_ssize = u.u_procp->p_ssize;
		}
	}
	sfp->sf_sc.sc_onstack = oonstack;
	sfp->sf_sc.sc_mask = mask;
	for (i = 0; i < 32; i++)
		sfp->sf_sc.sc_x[i] = regs->tf_x[i];
	sfp->sf_sc.sc_pc = regs->tf_pc;

	regs->tf_x[10] = sig;
	regs->tf_x[11] = u.u_code;
	regs->tf_x[12] = (int)&sfp->sf_sc;
	regs->tf_ra = (int)u.u_sigtramp;	/* handler returns into the trampoline */
	regs->tf_sp = (int)sfp;
	regs->tf_pc = (int)p;
}

/*
 * The trampoline calls sigreturn with sp pointing at the sigframe.
 */
void
sigreturn(void)
{
	struct trapframe *regs = u.u_frame;
	struct sigcontext *scp = (struct sigcontext *)(regs->tf_sp + 16);
	int i;

	if (baduaddr((caddr_t)scp) || baduaddr((caddr_t)scp + sizeof(*scp))) {
		u.u_error = EFAULT;
		return;
	}
	u.u_error = EJUSTRETURN;
	if (scp->sc_onstack & SA_ONSTACK)
		u.u_sigstk.ss_flags |= SA_ONSTACK;
	else
		u.u_sigstk.ss_flags &= ~SA_ONSTACK;
	u.u_procp->p_sigmask = scp->sc_mask & ~sigcantmask;
	for (i = 1; i < 32; i++)
		regs->tf_x[i] = scp->sc_x[i];
	regs->tf_pc = scp->sc_pc;
	regs->tf_status = MSTATUS_MPIE;		/* back to U-mode, interrupts on */
}
