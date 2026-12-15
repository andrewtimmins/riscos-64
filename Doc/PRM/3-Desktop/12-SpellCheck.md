# 12. Spelling (SpellCheck)

## Introduction

**New in RiscOS-64.** 5.30 has no spelling service. The SpellCheck module
(`Sources/Desktop/SpellCheck`, SWI chunk &82780, SMP-safe) checks words for any
program; the Configure Spelling page chooses the language and keeps each person's words. Design: `Doc/Plans/SpellCheck`.

## Technical details

- **Dictionaries** are Hunspell `.aff` and `.dic` pairs in `<Dictionaries$Dir>`
  (`!Boot.Resources.!Dictionaries`, whose `!Boot` sets it), named `<lang>/aff` and
  `<lang>/dic` (`en_GB.dic` as a POSIX name).
- **Each person's settings** are read from `Choices:` and written to `<Choices$Write>`:
  `SpellCheck.Language` (one line, the language; else `SpellCheck$Language`) and
  `SpellCheck.Words` (their own words, one a line).
- Every call first checks whether `Choices$Write` has changed (a log-in or log-off) and
  reads the person's files again if so, then loads the language's dictionary if it is
  not the one loaded. One lock covers it all; a check is quick.

## SWI calls

Generated from `Sources/Lib/OSLib-upstream/riscos64/swi/SpellCheck.swi` by
`Doc/PRM/Tools/swi2md.py`.

### SpellCheck_Check (SWI &82780)

*Checks a word.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to Data | the word |
| On entry | R2 | Int | its length, or -1 |
| On exit | R0 | Bool | whether it is spelt right |

### SpellCheck_Suggest (SWI &82781)

*Suggests spellings for a word, as zero-ended strings one after another.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to Data | the word |
| On entry | R2 | Int | its length, or -1 |
| On entry | R3 | Ref .Data | where to put them, or 0 to only count |
| On entry | R4 | Int | its size |
| On exit | R0 | Int | how many suggestions fitted (with no buffer: how many there are) |
| On exit | R4 | Int | the bytes all of them need |

### SpellCheck_AddWord (SWI &82782)

*Adds a word to the personal dictionary.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Bits | SpellCheck_ADD_SESSION: for this session only, not saved |
| On entry | R1 | pointer to Data | the word |
| On entry | R2 | Int | its length, or -1 |

### SpellCheck_RemoveWord (SWI &82783)

*Removes a word from the personal dictionary.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to Data | the word |
| On entry | R2 | Int | its length, or -1 |

### SpellCheckLanguage_Read (SWI &82784)

*Reads the language in use.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 0 |
| On entry | R1 | Ref .Data | where to put its name, or 0 to only get the length |
| On entry | R2 | Int | its size |
| On exit | R2 | Int | the bytes its name needs, with its end |

### SpellCheckLanguage_Set (SWI &82784)

*Sets the language for this session.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 1 |
| On entry | R1 | pointer to String | its name |

### SpellCheckLanguage_Save (SWI &82784)

*Sets the language and keeps it as the choice.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | | value 2 |
| On entry | R1 | pointer to String | its name |

### SpellCheck_EnumLanguages (SWI &82785)

*Steps through the languages.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 for the first |
| On entry | R1 | Ref .Data | where to put the name |
| On entry | R2 | Int | its size |
| On exit | R0 | Int | the next index, or -1 after the last |

### SpellCheck_EnumWords (SWI &82786)

*Steps through the personal dictionary's words.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R0 | Int | 0 for the first |
| On entry | R1 | Ref .Data | where to put the word |
| On entry | R2 | Int | its size |
| On exit | R0 | Int | the next index, or -1 after the last |

### SpellCheck_FindError (SWI &82787)

*Finds the first misspelt word in a text.*

| | Register | Type | Meaning |
|---|---|---|---|
| On entry | R1 | pointer to Data | the text |
| On entry | R2 | Int | its length, or -1 |
| On exit | R0 | Int | where the word starts, or -1 if none is wrong |
| On exit | R1 | Int | its length |


## * Commands

| Command | Syntax | Effect |
|---|---|---|
| `*Spell` | `*Spell <word> ...` | Checks each word against the chosen language's dictionary and the person's own words, and shows suggestions for any it does not know |
| `*SpellLanguage` | `*SpellLanguage [<language>]` | With no argument lists the dictionaries and shows the language in use; with one, uses it and saves it in `Choices:SpellCheck.Language` |
| `*SpellAdd` | `*SpellAdd <word>` | Adds a word to the person's own list |
| `*SpellRemove` | `*SpellRemove <word>` | Takes a word off it |
| `*SpellWords` | `*SpellWords` | Lists it |

## Related

[Configure pages](10-Configure.md) (Spelling), `Sources/Desktop/SpellCheck/cmhg/SpellCheckHdr`.
