# Override the default port with:
# $ make MACHINE=pic32 MACHINE_ARCH=mips
#
MACHINE?=	stm32
MACHINE_ARCH?=	arm

unix=		We run DiscoBSD.
OSMAJOR=	2
OSMINOR=	7
OSREV=		${OSMAJOR}.${OSMINOR}
OSRev=		${OSMAJOR}_${OSMINOR}
OSrev=		${OSMAJOR}${OSMINOR}

DESTDIR?=	${TOPSRC}/distrib/obj/destdir.${MACHINE}
RELEASE=	${OSREV}
BUILD!=		git rev-list HEAD --count
VERSION=	${RELEASE}-${BUILD}

TOOLDIR?=	${TOPSRC}/tools
TOOLBINDIR?=	${TOOLDIR}/bin

HOST_CC?=	cc

_HOST_OSNAME!=	uname -s

# libbsd-dev package on Linux in overlay mode.
_LIBBSD_CFLAGS!=if [ x"${_HOST_OSNAME}" = x"Linux" ] ; then \
			pkg-config libbsd-overlay --cflags ; \
		else \
			echo "" ; \
		fi

_LIBBSD_LIBS!=	if [ x"${_HOST_OSNAME}" = x"Linux" ] ; then \
			pkg-config libbsd-overlay --libs ; \
		else \
			echo "" ; \
		fi

GCCPREFIX!=if [ x"${MACHINE_ARCH}" = x"xtensa" ] ; then \
		echo "$${HOME}/.platformio/packages/toolchain-xtensa-esp-elf/bin/xtensa-esp32s3-elf" ; \
	elif [ x"${MACHINE_ARCH}" = x"riscv" ] ; then \
		echo "$${HOME}/.platformio/packages/toolchain-riscv32-esp/bin/riscv32-esp-elf" ; \
	elif [ x"${MACHINE_ARCH}" = x"arm" ] ; then \
		if [ x"${_HOST_OSNAME}" = x"OpenBSD" ] ; then \
			echo "/usr/local/bin/arm-none-eabi" ; \
		elif [ x"${_HOST_OSNAME}" = x"FreeBSD" ] ; then \
			echo "/usr/local/gcc-arm-embedded/bin/arm-none-eabi" ; \
		elif [ x"${_HOST_OSNAME}" = x"Linux" ] ; then \
			echo "/usr/bin/arm-none-eabi" ; \
		else \
			echo "/does/not/exist" ; \
		fi \
	elif [ x"${MACHINE_ARCH}" = x"mips" ] ; then \
		if [ x"${_HOST_OSNAME}" = x"OpenBSD" ] ; then \
			echo "/usr/local/bin/mips-elf" ; \
		elif [ x"${_HOST_OSNAME}" = x"FreeBSD" ] ; then \
			echo "/usr/local/mips-elf/bin/mips-elf" ; \
		elif [ x"${_HOST_OSNAME}" = x"Linux" ] ; then \
			echo "/usr/local/mips-gcc-4.8.1/bin/mips-elf" ; \
		else \
			echo "/does/not/exist" ; \
		fi \
	else \
		echo "/does/not/exist" ; \
	fi

CC!=	if [ x"${MACHINE_ARCH}" = x"xtensa" ] ; then \
		echo "${GCCPREFIX}-gcc -std=gnu17 -mabi=call0 -mtext-section-literals -fno-jump-tables -nostdinc -I${TOPSRC}/include ${INCLUDES}" ; \
	elif [ x"${MACHINE_ARCH}" = x"riscv" ] ; then \
		echo "${GCCPREFIX}-gcc -std=gnu17 -march=rv32imc_zicsr_zifencei -mabi=ilp32 -mno-relax -msmall-data-limit=0 -nostdinc -I${TOPSRC}/include ${INCLUDES}" ; \
	elif [ x"${MACHINE_ARCH}" = x"arm" ] ; then \
		echo "${GCCPREFIX}-gcc -mcpu=cortex-m4 -mabi=aapcs -mlittle-endian -mthumb -mfloat-abi=soft -nostdinc -I${TOPSRC}/include ${INCLUDES}" ; \
	elif [ x"${MACHINE_ARCH}" = x"mips" ] ; then \
		echo "${GCCPREFIX}-gcc -mips32r2 -EL -msoft-float -nostdinc -I${TOPSRC}/include ${INCLUDES}" ; \
	else \
		echo "/does/not/exist" ; \
	fi

# Enable mips16e instruction set by default
COPTS!=if [ x"${MACHINE_ARCH}" = x"xtensa" ] ; then \
		echo "-Os -fcommon -DNO_FLOAT -Wno-implicit-function-declaration -Wno-int-conversion -Wno-incompatible-pointer-types" ; \
	elif [ x"${MACHINE_ARCH}" = x"riscv" ] ; then \
		echo "-Os -fcommon -Wno-implicit-function-declaration -Wno-int-conversion -Wno-incompatible-pointer-types" ; \
	elif [ x"${MACHINE_ARCH}" = x"arm" ] ; then \
		echo "-Os -fcommon" ; \
	elif [ x"${MACHINE_ARCH}" = x"mips" ] ; then \
		echo "-Os -fcommon -mips16" ; \
	else \
		echo "" ; \
	fi

LDWARN!=if [ x"${MACHINE_ARCH}" = x"arm" ] ; then \
		if [ x"${_HOST_OSNAME}" = x"FreeBSD" ] ; then \
			echo "" ; \
		else \
			echo "-Wl,--no-warn-rwx-segments" ; \
		fi \
	else \
		echo "-Wl,--no-warn-rwx-segments" ; \
	fi

CFLAGS=	${COPTS}

AFLAGS=	${ASFLAGS}

LDFLAGS=-N -nostartfiles -fno-dwarf2-cfi-asm \
	${LDWARN} \
	-T${TOPSRC}/lib/elf32-${MACHINE_ARCH}.ld \
	${TOPSRC}/lib/crt0.o -L${TOPSRC}/lib

LIBS!=	if [ x"${MACHINE_ARCH}" = x"xtensa" ] ; then \
		echo "-nodefaultlibs -lc" ; \
	elif [ x"${MACHINE_ARCH}" = x"riscv" ] ; then \
		echo "-nodefaultlibs -lc -lgcc -lc" ; \
	else \
		echo "-lc" ; \
	fi
LDLIBS=	${LIBS}

OBJDUMP!=if [ x"${MACHINE_ARCH}" = x"xtensa" ] || [ x"${MACHINE_ARCH}" = x"riscv" ] ; then \
		echo "${GCCPREFIX}-objdump" ; \
	elif [ x"${MACHINE_ARCH}" = x"arm" ] ; then \
		echo "${GCCPREFIX}-objdump -marm -M force-thumb" ; \
	elif [ x"${MACHINE_ARCH}" = x"mips" ] ; then \
		echo "${GCCPREFIX}-objdump -mmips:isa32r2" ; \
	else \
		echo "/does/not/exist" ; \
	fi

YACC!=	if [ x"${_HOST_OSNAME}" = x"Linux" ] ; then \
		echo "byacc" ; \
	else \
		echo "yacc" ; \
	fi

YFLAGS=	-d

LD=		${GCCPREFIX}-ld
AR=		${GCCPREFIX}-ar
RANLIB=		${GCCPREFIX}-ranlib
SIZE=		${GCCPREFIX}-size
AS=		${CC} -x assembler-with-cpp -c

LEX=		flex
INSTALL=	${TOOLBINDIR}/binstall -U

TAGSFILE=	tags

#MANROFF=	nroff -man -h -Tascii
MANROFF=	mandoc -Tascii -Ios="DiscoBSD ${OSREV}"

ELF2AOUT!=if [ x"${MACHINE_ARCH}" = x"xtensa" ] || [ x"${MACHINE_ARCH}" = x"riscv" ] ; then \
		echo "cp" ; \
	else \
		echo "${TOOLBINDIR}/elf2aout" ; \
	fi

AOUT_AOUT=	${TOOLBINDIR}/aout
AOUT_AR=	${TOOLBINDIR}/ar
AOUT_AS=	${TOOLBINDIR}/as
AOUT_LD=	${TOOLBINDIR}/ld
AOUT_NM=	${TOOLBINDIR}/nm
AOUT_RANLIB=	${TOOLBINDIR}/ranlib
AOUT_SIZE=	${TOOLBINDIR}/size
AOUT_STRIP=	${TOOLBINDIR}/strip
