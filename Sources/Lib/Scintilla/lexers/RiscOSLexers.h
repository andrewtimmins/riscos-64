// Copyright 2026 RISC OS Developments Ltd
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Our Lexilla lexers for RISC OS languages: BBC BASIC and Obey/Command
// files (Doc.Plans.DevTools 1.1, 2.3).  Lexilla has neither.  They are
// lexer modules like Lexilla's own; RiscOSLexersRegister adds them to
// Lexilla's catalogue, after which CreateLexer("bbcbasic") and
// CreateLexer("obey") work as for any other.
//
// RISC OS makefiles and Messages files need no lexer of ours: Lexilla's
// "makefile" and "props" suit them (ReadMe has what was checked).

#ifndef RISCOSLEXERS_H
#define RISCOSLEXERS_H

// Lexer numbers.  Lexilla's own stop well short of SCLEX_AUTOMATIC (1000);
// ours start above it so a new Lexilla release cannot take them.
#define SCLEX_BBCBASIC 1101
#define SCLEX_OBEY 1102

// BBC BASIC ("bbcbasic").  Word lists, each replacing the built-in one when
// not empty: 0 ARM mnemonics (bases: conditions and suffixes are added by
// the lexer), 1 AArch64 mnemonics, 2 assembler directives, 3 registers.
#define SCE_BBCBASIC_DEFAULT 0
#define SCE_BBCBASIC_LINENUMBER 1	// at the start of a line, and after GOTO, GOSUB, RESTORE, THEN, ELSE
#define SCE_BBCBASIC_COMMENT 2		// REM to the end of the line
#define SCE_BBCBASIC_KEYWORD 3		// statements, commands, AND OR EOR DIV MOD NOT
#define SCE_BBCBASIC_FUNCTION 4		// built-in functions and pseudo-variables: ABS, CHR$, TIME
#define SCE_BBCBASIC_STRING 5
#define SCE_BBCBASIC_STRINGEOL 6	// a string with no closing quote
#define SCE_BBCBASIC_NUMBER 7
#define SCE_BBCBASIC_HEXNUMBER 8	// &FF
#define SCE_BBCBASIC_BINNUMBER 9	// %1010
#define SCE_BBCBASIC_OPERATOR 10
#define SCE_BBCBASIC_IDENTIFIER 11	// variables: name, name%, name$, name#, @%
#define SCE_BBCBASIC_PROCFN 12		// the name after PROC or FN
#define SCE_BBCBASIC_STARCOMMAND 13	// * to the end of the line, at the start of a statement
#define SCE_BBCBASIC_DATA 14		// what follows DATA
#define SCE_BBCBASIC_ASM_MNEMONIC 15	// inside [ ]
#define SCE_BBCBASIC_ASM_DIRECTIVE 16	// EQUD, DCB, ALIGN, OPT
#define SCE_BBCBASIC_ASM_REGISTER 17
#define SCE_BBCBASIC_ASM_LABEL 18	// .name
#define SCE_BBCBASIC_ASM_COMMENT 19	// ; or \ to the colon or the end of the line

// Obey and Command files ("obey").  Word list 0: the commands shown as
// keywords, replacing the built-in list when not empty.
#define SCE_OBEY_DEFAULT 0
#define SCE_OBEY_COMMENT 1		// a line starting |
#define SCE_OBEY_COMMAND 2		// the command a line (or Then, Else) starts with
#define SCE_OBEY_KEYWORD 3		// Set, SetMacro, If, Then, Else, Run and the list
#define SCE_OBEY_VARIABLE 4		// <Obey$Dir>
#define SCE_OBEY_PARAMETER 5		// %0 to %9, %*0 to %*9
#define SCE_OBEY_STRING 6
#define SCE_OBEY_NUMBER 7		// 10, &FFB
#define SCE_OBEY_OPERATOR 8
#define SCE_OBEY_VARNAME 9		// the name Set, SetMacro, SetEval and Unset are given
#define SCE_OBEY_ESCAPE 10		// GSTrans: |M, |", |<; and %%

#ifdef __cplusplus
// Adds both to Lexilla's catalogue.  Once, before the first CreateLexer;
// more calls do nothing.
void RiscOSLexersRegister();
#endif

#endif
