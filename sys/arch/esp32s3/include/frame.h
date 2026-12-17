/*
 * Trap frame of the ESP32-S3 port (call0 ABI): saved by locore.S on every
 * exception and interrupt.  Layout is shared with locore.S (TF_* offsets).
 */
#ifndef _MACHINE_FRAME_H_
#define _MACHINE_FRAME_H_

#define	INSN_SZ		3	/* size of the syscall instruction */

struct	trapframe {
	u_int	tf_a[16];	/* a0 = return address, a1 = sp, a2-a7 args */
	u_int	tf_pc;		/* EPC1 */
	u_int	tf_ps;		/* PS at the time of the trap */
	u_int	tf_sar;
	u_int	tf_lbeg;
	u_int	tf_lend;
	u_int	tf_lcount;
	u_int	tf_exccause;
	u_int	tf_excvaddr;
};

#define	tf_sp		tf_a[1]
#define	clockframe	trapframe
#define	TRAPFRAME_SIZE	(24 * 4)

#endif /* !_MACHINE_FRAME_H_ */
