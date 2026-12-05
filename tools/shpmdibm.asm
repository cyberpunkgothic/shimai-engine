; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
;
; Builds KAJA's PMDIBM 4.6a (third_party\pmdibm, unchanged) with JWasm in place of SLR
; Systems' OPTASM, which KAJA used and which is no longer sold (tools\build_pmdibm.bat).
; OPTASM and JWasm differ in four places, and this file bridges them:
;  - a label named "option" (a JWasm keyword): the keyword is renamed;
;  - quoted texts given with EQU (ver, date, resmes, grph): declared as texts first, so
;    KAJA's EQUs redefine texts;
;  - "jc dword ptr cs:[...]", which no x86 has and which OPTASM writes as
;    jnc $+7 / jmp dword ptr cs:[...]: jc is a macro doing the same (a plain jc is jb,
;    the same instruction);
;  - "add ax,3" (the random numbers): OPTASM uses the accumulator's own form (05 03 00),
;    JWasm the short one (83 C0 03); add is a macro choosing OPTASM's form for AX.
; The result is byte for byte the PMDIBM.COM the three games ship.

ver	textequ	<>
date	textequ	<>
resmes	textequ	<>
grph	textequ	<>

	option	renamekeyword:<jc>=sh_jc_
	option	renamekeyword:<add>=sh_add_

jc	macro	t:vararg
	local	skip
	if	@InStr(1, <t>, <dword>) or @InStr(1, <t>, <DWORD>)
	jnc	skip
	jmp	t
skip:
	else
	jb	t
	endif
	endm

add	macro	d, s
	ifidni	<d>, <ax>
	if	(opattr (s)) and 4
	db	05h
	dw	s
	exitm
	endif
	endif
	sh_add_	d, s
	endm

	option	m510
	option	renamekeyword:<option>=sh_option_

	include	PMDIBM.ASM
