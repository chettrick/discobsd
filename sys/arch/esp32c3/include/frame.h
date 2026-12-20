/*
 * ESP32-C3 (RV32IMC) trap frame: x1..x31 (tf_x[0] is unused), then the
 * CSRs saved at trap entry.  Layout is shared with locore.S.
 */
#ifndef _MACHINE_FRAME_H_
#define _MACHINE_FRAME_H_

#define	INSN_SZ		4	/* size of the ecall instruction */

struct	trapframe {
	u_int	tf_x[32];	/* x0 slot unused; x1 = ra, x2 = sp, x10-x17 = a0-a7 */
	u_int	tf_pc;		/* mepc */
	u_int	tf_status;	/* mstatus at the time of the trap */
	u_int	tf_cause;	/* mcause */
	u_int	tf_tval;	/* mtval */
};

#define	tf_ra		tf_x[1]
#define	tf_sp		tf_x[2]
#define	tf_t0		tf_x[5]
#define	tf_a0		tf_x[10]
#define	tf_a1		tf_x[11]
#define	tf_a2		tf_x[12]
#define	tf_a7		tf_x[17]
#define	tf_ps		tf_status	/* for the MI code (hardclock) */
#define	clockframe	trapframe
#define	TRAPFRAME_SIZE	(36 * 4)

#endif /* !_MACHINE_FRAME_H_ */
