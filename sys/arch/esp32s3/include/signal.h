#ifndef _MACHINE_SIGNAL_H_
#define _MACHINE_SIGNAL_H_
struct	sigcontext {
	int	sc_onstack;	/* sigstack state to restore */
	long	sc_mask;	/* signal mask to restore */
	u_int	sc_a[16];
	u_int	sc_pc;
	u_int	sc_ps;
	u_int	sc_sar;
	u_int	sc_lbeg;
	u_int	sc_lend;
	u_int	sc_lcount;
};
#define	sc_sp	sc_a[1]
#endif /* !_MACHINE_SIGNAL_H_ */
