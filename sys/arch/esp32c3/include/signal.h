#ifndef _MACHINE_SIGNAL_H_
#define _MACHINE_SIGNAL_H_
struct	sigcontext {
	int	sc_onstack;	/* sigstack state to restore */
	long	sc_mask;	/* signal mask to restore */
	u_int	sc_x[32];	/* x1..x31, sc_x[0] unused */
	u_int	sc_pc;
};
#define	sc_sp	sc_x[2]
#endif /* !_MACHINE_SIGNAL_H_ */
