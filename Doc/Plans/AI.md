# AI in RISC OS 8, and Oak

State at 17/12/2026 (evening): branch `tai`.  Built and running on the Pi 5
from disc (module loaded by !Boot.Resources.!AI, not yet in its ROM): the
engine, the module, 21 tools, !Oak, Configure's AI page, AIFetch, AIServe,
the Filer's "Ask Oak about this file".  The module is in Images/Common.mk
for every board's ROM.  Section 9 holds the numbers.

Andy, 17/12/2026, later rulings: the Pi 3 is not supported (1 GB): the
module is in its ROM for the API's sake and says "AI is not supported on
this machine: it needs at least 2 GB of memory and this one has N MB"
(decided by memory, never by board name); it never starts AIEngine.  No
Parity.exceptions line is possible or needed: nothing is left out of the
Pi 3's ROM or card (the Pi 5 boots the Pi 3's card), so a line would fail
the parity check.  Models: fetched from Hugging Face (the makers' own GGUF
repositories where they publish the file, else a well-known conversion,
recorded), SHA-256 checked, part file renamed when whole; a local .gguf can
be dragged onto the page.  Several permissive models offered (catalogue,
section 6); none under Llama or Gemma terms.  Stop the remaining model
comparisons and build (recorded as measured, the rest "not measured").

Andy, 17/12/2026 (naming, final): the assistant a person sees is **Oak**
("wise, mighty oak and a nod to Acorn"), the way Siri is the face of Apple
Intelligence: the desktop application !Oak, its window, its pop-up, its
menus and help, the confirmation boxes ("Oak wants to..."), and the model's
own identity ("You are Oak, the assistant built into RISC OS 8").
Everything underneath is plainly **AI**: !Boot.Resources.!AI (Models,
Tools, Prompts), the AI module, the AI_* SWIs, the *AI commands, the
AIEngine task, the Configure page "AI".

Andy's decisions (17/12/2026): build steps 0 to 6 in full; one small model
on every board (Pi 5 8 GB, Pinebook Pro 4 GB, Pi 3 1 GB) giving the same
usable experience everywhere, chosen by measurement (section 9); local
only, with an API a cloud backend can be added to later (off); tool
manifests MCP-compatible (JSON Schema parameters); models downloaded from
the Configure page with checksums, never in the image. Hot key: Andy asked
for Ctrl+Space if it is free; it is not (section 7.3), so Super+O is used
(Andy, 17/12/2026: "Super+O for Oak is fine. Keep it.").

Rules that apply (memory): native-apps-self-contained (static ELF, nothing
from !Unix), native-apps-use-native-threads (OS_Thread and OS_Futex, never
pthreads), drivers-are-smp-safe-modules, modules-carry-own-resources,
config-apps-for-new-features, native-apps-match-configure-look,
features-on-both-boards (every board), boot-shows-everything,
account-files-owned-by-account, iconbar-mouse-buttons, no GPL or LGPL code.


## 1. What it is

  +--------------------+     +-------------------+
  | !Oak (desktop app) |     | *AI, *AITools ... |   other programs
  +---------+----------+     +---------+---------+   (AI_Ask, messages)
            |   AI_* SWIs, Wimp messages |
  +---------v---------------------------v-------------------------+
  | AI module (ROM, SMP-safe): sessions, request queue, the tool  |
  | loop, the tool registry, permissions and confirmations,       |
  | history, settings, the engine's life                          |
  +---------+------------------------------------+----------------+
            | AI_Engine (the engine's link)      | starts tools as the
  +---------v----------+                         | asking user
  | AIEngine (task)    |                  +------v--------------------+
  | llama.cpp on the   |                  | !Boot.Resources.!AI.Tools |
  | CPU, its own       |                  | <Name>: Manifest + action |
  | OS_Threads         |                  +---------------------------+
  +--------------------+
            reads !Boot.Resources.!AI.Models.<model>

- The **AI module** owns the interface and the policy: what may be asked,
  what a tool may do, who confirms, what is remembered.  It never runs the
  model itself, so a fault in the model's code cannot take the ROM down.
- **AIEngine** is a native program (static ELF, C++ on CLib) that holds the
  model and turns a list of messages into a stream of tokens.  It is
  started when needed and stops when idle; the module restarts it if it
  dies.
- **Tools** are folders a person or a program can add to; each says, in an
  MCP-shaped manifest, what it does, what it takes (JSON Schema) and how
  risky it is, and names a * command, an Obey file, a BASIC program or a
  native program to run.
- **Oak** is the face: an icon bar application with a chat window, the
  Super+O pop-up, the "Oak wants to..." box and the Filer's "Ask Oak"
  entry.  The Configure page "AI" holds the settings.


## 2. The AI module's interface

SWI chunk &83540 (section 8), module title `AI`, SMP-safe, in the ROM of
every board (Images/Common.mk).  Strings are UTF-8, zero terminated.

### 2.1 SWIs

  AI_Session (&83540)
    R0 reason
      0 Open    R1 flags (bit 0: send Wimp messages to the task in R2,
                bit 1: keep no history), R2 Wimp task handle or 0,
                R3 a name for *AIStatus (or 0) -> R0 session handle
      1 Close   R1 session
      2 Clear   R1 session: forget its history (memory and file)
      3 Info    R1 session -> R0 requests asked, R1 turns kept,
                R2 pointer to the history file's name (read only)
    A session belongs to the task that opened it and to the user it runs
    as; it is closed when that task ends (Service_TaskEnded's
    equivalent, the kernel's task-ended notification).

  AI_Ask (&83541)
    R0 flags: bit 0 tools allowed, bit 1 do not add to history,
              bit 2 no streaming (one message at the end),
              bit 3 R3 is context to read (a file's text, a selection)
    R1 session, R2 the question, R3 context or 0, R4 its length
    -> R0 request id
    Queues the request and returns at once.  The answer arrives as
    Message_AIReply chunks (if the session asked for messages) and can be
    read at any time with AI_Read.

  AI_Read (&83542)
    R0 flags (bit 0: wait until there is something new or the request
         ends, up to R4 centiseconds), R1 request id, R2 buffer, R3 size
    -> R0 state (0 queued, 1 thinking, 2 answering, 3 waiting for a
          confirmation, 4 finished, 5 cancelled, 6 failed),
       R1 bytes of new text written to the buffer (not terminated if it
          filled the buffer; the rest stays for the next call),
       R2 pointer to the pending confirmation (state 3) or the error
          (state 6), read only until the next call
    The polling interface: *AI and programs that are not Wimp tasks use it.

  AI_Cancel (&83543)
    R1 request id (0: every request of the session in R2)

  AI_Status (&83544)
    R1 block (64 bytes) -> +0 flags (bit 0 enabled, bit 1 engine running,
       bit 2 model loaded, bit 3 busy), +4 queued requests, +8 the engine's
       task id, +12 memory the engine uses (KB), +16 the last answer's
       tokens per second x 100, +20 time to the first token (ms),
       +24 pointer to the model's name, +32 pointer to the model's file,
       +40 seconds until the idle stop, +44 sessions open, +48 tools
       registered, +52 engine restarts since boot

  AI_Embed (&83545)
    R1 text, R2 buffer for floats, R3 its size in bytes
    -> R0 dimensions, R1 bytes written.  The same model's embedding (mean
    of the last hidden layer); for search and "similar files".

  AI_RegisterTool (&83546)
    R0 flags (bit 0: the handler is a Wimp task, R2 its handle; else a
       module's: R2 entry, R3 its R12), R1 manifest (JSON text, as a
       Tools folder's Manifest file) -> R0 tool handle
    Tools a program brings while it runs (an application's own "export as
    PDF", say).  Its calls come as Message_AIToolCall (task) or a call
    of R2 with R0 a call block (module), and are answered with AI_ToolResult.

  AI_DeregisterTool (&83547)
    R1 tool handle.  Also done when the registering task ends.

  AI_Confirm (&83548)
    R1 request id, R2 0 deny, 1 allow once, 2 allow this tool for the rest
    of the session.  The answer to "Oak wants to...".

  AI_ToolResult (&83549)
    R1 call id, R2 result text (JSON or plain), R3 0 done, 1 failed.

  AI_Settings (&8354A)
    R0 0 read, 1 write (administrators only), 2 reload from Choices;
    R1 key, R2 value buffer, R3 size.  Keys in section 6.

  AI_Engine (&8354B)  (the engine's link; not for applications)
    R0 0 Hello (R1 capabilities block) -> R0 engine id; 1 Next (wait for
    work: R1 buffer, R2 size, R3 centiseconds) -> R0 job id, R1 length;
    2 Tokens (R1 job, R2 text, R3 length); 3 Done (R1 job, R2 statistics
    block); 4 Failed (R1 job, R2 error); 5 Goodbye.

### 2.2 Wimp messages

  Message_AIReply      &83540   +20 request id, +24 flags (bit 0 last,
                                bit 1 tool running, bit 2 error), +28
                                state, +32 text (to the end of the block)
  Message_AIConfirm    &83541   +20 request id, +24 risk (1 settings,
                                2 files, 3 network), +28 tool name (32
                                bytes), +60 what it will do, in words
  Message_AIToolCall   &83542   +20 call id, +24 tool handle, +28 the
                                arguments (JSON)
  Message_AIStatus     &83543   broadcast when the engine starts, stops,
                                loads a model or the settings change
  Message_AIAskOak     &83544   the "Ask Oak" protocol (section 7.5)

### 2.3 Errors

  &83540 AI_BadSession   Unknown AI session
  &83541 AI_BadRequest   Unknown AI request
  &83542 AI_Disabled     AI is turned off (Configure, AI)
  &83543 AI_NoModel      No AI model is installed: choose one in Configure, AI
  &83544 AI_EngineFailed The AI engine stopped: %0
  &83545 AI_Busy         The AI queue is full
  &83546 AI_Cancelled    Cancelled
  &83547 AI_ToolDenied   %0 was not allowed
  &83548 AI_ToolFailed   %0 failed: %1
  &83549 AI_BadManifest  The tool manifest is not valid: %0
  &8354A AI_TooLong      The question is too long for the model
  &8354B AI_NotOwner     That session belongs to another task
  &8354C AI_NoMemory     Not enough memory for the AI model (%0 MB needed)
  &8354D AI_NotAdmin     Only an administrator can change AI settings

### 2.4 * commands

  *AI [-tools] [-new] <question>   ask, and print the answer as it comes;
                                   confirmations are asked at the prompt
  *AITools [-all]                  the tools, their risk and whether they
                                   are allowed
  *AIStatus                        engine, model, memory, speed, queue,
                                   sessions
  *AIStop                          stop the engine now
  *AIConfigure <key> <value>       a setting (administrators)

Every step the module takes is logged (modlog_say: the serial lead and
*BootLog): its start, the settings read, each engine start and stop and
why, each tool call (tool, user, arguments, allowed or not, result size).


## 3. AIEngine

### 3.1 What it does

A native task, `!Boot.Resources.!AI.AIEngine` (static ELF, C++ on CLib;
llama.cpp 1.2.0 and ggml 1.3.0, MIT, CPU backend only: Sources.Lib.llama).
The module starts it (OS_Process Start, as the system, at time-shared
priority 0) when a request comes and nothing is running.  It:

1. reads the settings it is given (model file, threads, context size,
   memory limit) and checks the model fits in memory before loading it
   (the file's size plus the KV cache for the context; refuses with
   AI_NoMemory rather than letting the machine page);
2. says Hello on AI_Engine, then loops on AI_Engine Next;
3. for each job (a JSON list of messages, the tools, the most tokens,
   sampling settings) applies the model's chat template, reuses the KV
   cache for the part of the prompt that is the same as the last job's
   (the system prompt and tool list are always the same, so a question
   costs only its own tokens), and streams the answer back on AI_Engine
   Tokens, a few tokens at a time;
4. stops a job when AI_Engine Tokens returns "cancelled";
5. exits after the idle time (default 5 minutes) with nothing to do, or
   at once on Goodbye.  The module sees the task end either way.

### 3.2 Threads and memory

- The task's own thread runs llama.cpp; ggml's worker threads are OS_Thread
  (riscos64/ggml-threads.h forces ggml-cpu.c's pthread_create, mutexes and
  conditions onto CLib's h.osthread: OS_Thread and OS_Futex).  Workers
  compute into buffers the main thread made and call no malloc.
- Every thread runs at time-shared priority 0 (nice 10, Kernel c.sched):
  the desktop (priority 1) always comes first, and the scheduler's low
  share still gives the engine a tenth of a busy CPU.
- Threads: by default one fewer than the CPUs (Pi 3 and Pi 5: 3, Pinebook:
  the four A53s plus... see 9.3; the setting "speed or quality" changes it).
- The model is read into memory (not mapped: no file-backed mapping is
  needed and the load is one sequential read).
- Two builds of ggml's CPU backend: ARMv8.0 + NEON (every board) and
  ARMv8.2 + dot product + FP16 (Cortex-A76, the Pi 5); AIEngine is linked
  twice (AIEngine, AIEngine82) and the module starts the one the CPU can
  run (ID_AA64ISAR0_EL1 DP field via OS_Hardware's CPU features).

### 3.3 Cloud later

A job is "messages in, tokens out"; nothing above AI_Engine knows the
model is local.  A later backend (off, never the default) would be a
second engine program speaking the same link, chosen in Configure.


## 4. Tools

### 4.1 The folder

  !Boot.Resources.!AI.Tools.<Name>         e.g. Files.Find
    Manifest      JSON, MCP's tool shape plus a "riscos" member
    Run, Run,feb, Run,ffb or Run,ff8 ...    the action (or none: a command)

  {
    "name": "files_find",
    "title": "Find files",
    "description": "Finds files ... Use when the person wants to locate a file.",
    "inputSchema": { "type": "object",
                     "properties": { "name": { "type": "string", ... },
                                     "path": { "type": "string", ... } },
                     "required": ["name"] },
    "annotations": { "readOnlyHint": true, "destructiveHint": false,
                     "openWorldHint": false },
    "riscos": { "risk": "read",
                "action": { "type": "command",
                            "run": "AIFind -name {name} -path {path}" },
                "summary": "find files called {name}" }
  }

- `name`, `title`, `description`, `inputSchema`, `annotations` are MCP's
  (2025-06-18 "Tool" object): an MCP client or server can use the
  manifest as it is.  `riscos` is ours and an MCP reader ignores it.
- `risk`: `read` (looks, changes nothing), `settings` (changes a system
  or desktop setting), `files` (opens, starts, writes or deletes),
  `network` (talks to another machine).
- `action.type`: `command` (a * command line), `obey`, `basic`,
  `program` (the folder's Run file, whatever its type).  `{name}` is
  replaced by the argument, quoted for GSTrans and the command line (a
  value with a control character or `|` is refused).  The whole
  argument object is also in the system variable `AI$Args` (JSON) and,
  for longer input, the file named by `AI$ArgsFile`.
- Output: what the action writes to its output (captured), cut to 8 KB,
  is the result; a non-zero return code or an error is a failure, its
  text the result.
- `summary`: the words "Oak wants to ..." uses (section 5.2).

### 4.2 The first tools

  Files.Find      read      AIFind (the module's command): wildcard search
  Files.Read      read      AIRead: the first 8 KB of a text file
  Files.Open      files     Filer_Run
  System.Info     read      AIInfo: version, board, CPU, temperature,
                            memory, discs, uptime
  Tasks.List      read      *Tasks with memory
  Apps.Start      files     finds !<name> through Run$Path and the
                            boot's Apps, then Filer_Run
  Settings.Get    read      *Status <key>
  Settings.Set    settings  *Configure <key> <value>
  Display.Theme   settings  *WimpTheme (the Appearance page's command)
  Sound.Volume    settings  *Volume (0 to 100 mapped to SoundStream's)
  Network.Status  read      *IfConfig and *WiFiStatus
  Help.Search     read      *Help and the PRM's index in !AI.Prompts.PRMIndex

### 4.3 Safety

- Every tool has a risk; Configure's list turns each on or off.
- Confirmation (default): a `read` tool runs; any other asks first.  In the
  desktop the module sends Message_AIConfirm to Oak, which shows "Oak
  wants to <summary>" with Allow, Allow for this session and Don't allow;
  at the command line *AI asks "Oak wants to ...: allow? (Y/N/A)".  With no
  one to ask (a program with no task and no terminal) the call is denied.
  Settings can relax this per risk ("Ask before changing settings",
  "... opening and starting things", "... using the network").
- Tools run as the user who asked (Users_RunAs with the session's user),
  never as the system, in their own task, with a time limit (30 s).
- The tool loop stops after 5 tool calls in one answer (setting
  `max_steps`), and a call the model makes twice with the same arguments
  is answered from the first result.
- Every call is logged (module log and the session's history).
- The model's text is never run as a command; only a manifest's own
  template is, with the model's values quoted into it.

### 4.4 The loop

1. The module builds the messages: the system prompt
   (!AI.Prompts.System, with the tools of the session's permissions
   listed in the Qwen/Hermes `<tools>` format), the history kept for the
   session (up to the context's budget, oldest dropped first), any
   context (a file's text, a selection), and the question.
2. It queues a job for the engine and streams the answer to the asker.
3. If the answer has a `<tool_call>{"name": ..., "arguments": ...}</tool_call>`
   the call is checked against the manifest's schema (required members,
   types, enums, ranges); a bad call is given back to the model as an
   error once, then the loop stops.
4. Permission and confirmation as 4.3; the tool runs; its result goes
   back as a `tool` message, and the loop goes to 2 until the model
   answers in words or the step limit is reached.


## 5. History and settings

### 5.1 History

- In the asking user's own Choices: `<Choices$Write>.AI.History`, one file
  per login session (`S<session>`, JSON lines: time, role, text, tool,
  arguments, result size), owned by that account (the module writes it on
  the asking task's thread, so the file is the user's; checked by
  `find`-style walk in the test).
- A session's turns are kept in memory up to the context budget; the file
  is the record Oak shows when it opens again.
- "Clear history" (Oak's menu, the Configure page) removes the files of the
  person clicking, never another user's.

### 5.2 Settings

`<AI$Dir>.Settings` (!Boot.Resources.!AI.Settings: the machine's, written by
an administrator; Configure runs as root; not Choices:, which is each
person's own), one `key value` a line:

  enabled           yes | no                              (yes)
  model             the file in !AI.Models                 (by memory: 9.6)
  priority          the engine's level, 0 or 1             (1)
  threads           0 (automatic) or 1 to the CPUs         (0)
  quality           fast | balanced | best                 (balanced)
  context           tokens                                 (4096)
  idle              seconds before the engine stops        (300)
  confirm.settings  ask | allow                            (ask)
  confirm.files     ask | allow                            (ask)
  confirm.network   ask | allow | never                    (ask)
  tool.<name>       on | off                               (on)
  max_steps         1 to 10                                (5)
  hotkey            super-o | off                          (super-o)
  http              off | on (the 127.0.0.1 endpoint)      (off)
  http.port         port                                   (8780)


## 6. Models

- None in the image.  `!AI.Models.Catalogue` lists what can be fetched:
  name, file, size, SHA-256, URL, licence, minimum memory.
- The Configure page downloads the chosen model into `!AI.Models` with a
  new name, checks the SHA-256 and renames it on success (never a
  half-written model under its real name), shows the size and the
  licence, and removes a model on request.
- The default is the model section 9 chose: Qwen3-0.6B (Apache-2.0) in
  Q4_K_M; Qwen2.5-0.5B-Instruct (Apache-2.0) is the smaller choice.
  Models under the Llama or Gemma terms are not offered.


## 7. Oak

### 7.1 The application

`!Oak` in Apps (native, static ELF; Configure look: the DiscManager,
NetSetup and BTSetup templates and widget code in
Sources.SystemRes.DesktopBoot.Configure), right-hand icon bar icon
(sprite only, no text).  Select opens the chat window, Menu opens the menu
(Info >, Help..., New conversation, Clear history, Configure AI...,
Quit), Adjust does nothing.

### 7.2 The window

A scrolling transcript (the person's turns right, Oak's left, tool steps
as grey lines "Looked for files called Letter"), a writable line at the
bottom with a Send button; the answer appears as it streams.  The title
is "Oak".

### 7.3 The hot key

Ctrl+Space is taken: it opens the file search panel (Doc.Plans.FileSearch
9.5; USB c.keymap keymap_hot, the Filer's search, the Guide).  Oak uses
**Super+O** (the logo key with O: &14F, the same null-and-byte form as
Super+V's clipboard history, so it works from the USB, Bluetooth and VNC
keyboards with no change to them): a small window in the middle of the
screen with a writable line; Return asks and opens the chat window with the
answer.  The Configure page can turn it off.

### 7.4 "Oak wants to..."

A Configure-style dialogue: the tool's summary in words, the risk in plain
English ("This changes a system setting"), Don't allow (default, Escape),
Allow for this session, Allow (Return).

### 7.5 Integration

- The Filer's selection menu gets "Ask Oak about this file" (summarise a
  text file, explain a program or a setting file): the Filer sends
  Message_AIAskOak with the file's name; Oak reads it (through the
  Files.Read limit) and asks with it as context.
- Message_AIAskOak, the protocol for any application:
    +20 flags: bit 0 +28 is a file name, else text; bit 1 open the chat
        window (else answer in the pop-up)
    +24 action: 0 ask (the question is +28's text), 1 summarise,
        2 explain, 3 rewrite
    +28 the text or the file name (to the end of the block); a longer
        selection goes through the clipboard (Message_DataRequest) or a
        file in <Wimp$Scrap>.
  Sent to Oak by task handle (Message_TaskNameIs "Oak") or broadcast;
  Oak acknowledges.  An application adds "Ask Oak" to its menu when a
  broadcast is acknowledged.
- OpenAI-compatible endpoint (off by default): `POST /v1/chat/completions`
  on 127.0.0.1 only (setting `http`), streaming as server-sent events, so
  a Linux program in !Unix can use the same model.  The AI module's own
  socket listener (Internet module), no tools through it (tools stay with
  the desktop's confirmation).


## 8. Numbers

Checked free on 17/12/2026: 5.30's Programmer.HdrSrc hdr.SWIs (its &83xxx
chunks are &83000, &83180, &83340 and &838C0 up), every cmhg file's
swi-chunk-base-number in this tree and in every worktree's branch (highest
&83480, CPUEngine), Doc.Plans.Allocations (&83500 is AHCI's error block,
&83500 to &8353F) and the errors (&834C0 to &834C3 are the Bin's).

  SWI chunk &83540  AI: Session Ask Read Cancel Status Embed RegisterTool
                    DeregisterTool Confirm ToolResult Settings Engine
                    (0 to 11)
  Wimp messages     &83540 AIReply, &83541 AIConfirm, &83542 AIToolCall,
                    &83543 AIStatus, &83544 AIAskOak
  Errors            &83540 to &8354D (2.3)
  Module titles     AI; program AIEngine; application !Oak


## 9. Speed test and the model (step 1)

### 9.1 How it was measured

`aibench` (Sources.Desktop.AI Engine.aibench.cxx), the same llama.cpp
build as AIEngine, run on the board as a task: load, a 128-token prompt
(prompt processing), 64 tokens generated (generation), RSS from OS_Process
16, the 30-question tool set (test.toolset: question, expected tool and
arguments) with all 12 first tools' schemas in the system prompt (1032
tokens, cached after its first use), greedy decoding.  "Strict" counts
only calls in `<tool_call>` form; "pass" also takes a reply that is a
tool's bare name.  Context 2048, flash attention, KV cache in Q8_0.

### 9.2 Pi 5 (Cortex-A76 x4, 2.4 GHz, 8 GB), 17/12/2026

  Model (licence)                         file    RSS     prompt  generate  tools
  Qwen3-0.6B Q4_K_M (Apache-2.0)          373 MB  671 MB  106 t/s 17.5 t/s  24/30 (20 strict)
  Qwen2.5-0.5B-Instruct Q4_K_M (Apache-2.0) 463 MB 532 MB 70 t/s  18.0 t/s  21/30
  SmolLM2-360M-Instruct Q8_0 (Apache-2.0) 367 MB  486 MB  218 t/s 19.0 t/s  11/30
  Granite-3.1-1B-A400M Q4_K_M (Apache-2.0) 782 MB 861 MB  91 t/s  26.7 t/s  not measured (run stopped)
  Qwen3-1.7B, Qwen2.5-1.5B                not measured in this harness (Andy: stop)

  Build and threads (Qwen3-0.6B): ARMv8.0 build 55 t/s prompt, 15.4 t/s
  generation; ARMv8.2 + dot product 131 / 15.1 (4 threads), 111 / 17.6 (3
  threads).  The engine runs the v8.2 build where the CPU has the dot
  product (AIEngine82) and 3 threads on 4 CPUs.

### 9.3 Pinebook Pro (A72 x2 + A53 x4, 4 GB), 17/12/2026

  Qwen3-0.6B Q4_K_M, ARMv8.0 build: 2 threads 13.1 / 7.1 t/s, 4 threads
  18.1 / 7.8, 6 threads 22.9 / 7.5 (prompt / generation); RSS 552 MB;
  tools 23/30 (19 strict); the 1032-token tool prompt 52 s cold (saved to
  disc, loaded in under a second after); a question's first token 2.1 s.
  Its card has about 900 MB free, so 1 GB models were not tried there.

### 9.4 Pi 3

  Not measured: Andy ruled it unsupported (1 GB) before it came back.

### 9.5 Tool use end to end, and the change that made it work

Through the module and Oak's own path (test.aiask, every confirmation
denied, nothing changed on the machine), the 30 questions (test.toolset4:
the theme question asks for the dark look, as the theme tool names them):

  One prompt with every schema, free-form `<tool_call>`:   about 17/30
  Routing step + argument step, grammar-held (4.4):        27/30, 5.7 s a question
  The same with Qwen3-1.7B Q4_K_M (Pi 5):                  30/30, 13.2 s a question

The routing step lists the tools a line each with examples (Prompts.Route)
and the model's reply can only be a tool's name or "none" (a GBNF grammar
made from the registry); the argument step's reply can only be a JSON
object of that tool's schema (a grammar made from its inputSchema); both at
temperature 0, Qwen3 without thinking.  The routing prompt is kept in a
second KV sequence, so a question costs only its own tokens.

### 9.6 The model chosen

By memory, as Andy's rule ("one small model ... the same usable experience
everywhere", then "use Qwen3-0.6B; a bigger default on the Pi 5 if tool use
is still poor"): Qwen3-1.7B Q4_K_M (Apache-2.0, 1.1 GB) where there are 6 GB
or more (the Pi 5: 30/30, about 7 tokens a second), Qwen3-0.6B Q4_K_M
(Apache-2.0, 397 MB) below that (the Pinebook Pro: 27/30 on the Pi 5, three
times as quick).  Both are a setting (model), so a better one is a change
in Configure, not in code.  Licences checked from each model's own
repository (its LICENSE file or model card) on 17/12/2026 and recorded in
the catalogue; the texts are in !AI.Models.Licences.


## 10. PRM chapter outline (Doc/PRM/3-Desktop/13-AI.md)

1. Introduction: AI and Oak, what runs where, local only
2. Concepts: sessions, requests, streaming, the tool loop, risks and
   confirmation, history, the engine's life
3. Models: the catalogue, downloading, memory, choosing threads
4. Writing a tool: the folder, the manifest (MCP), actions, arguments,
   results, testing with *AI -tools
5. Asking from a program: AI_Session, AI_Ask, AI_Read, messages, example
   in C
6. The Ask Oak protocol (Message_AIAskOak) for applications
7. The HTTP endpoint for Linux programs
8. SWIs (each in the PRM's usual layout)
9. Wimp messages
10. * commands
11. Errors
12. Settings (Choices:AI.Settings)


## 11. As built (17/12/2026), where it differs from the plan above

- Errors: &8354E AI_Unsupported added; AI_Status +0 bit 4 "unsupported".
- AI_Engine reason 6, Config: the engine's settings (model file, threads,
  context, idle, quality, priority), asked for at its start.
- The tool loop is phased (4.4 is replaced by 9.5): ROUTE, ARGS, the tool,
  ANSWER; one tool for each question.  A tool the person does not allow
  ends the answer there ("OK: I have not done it ...").
- Manifests: `riscos.always_confirm` (true for power): asked about whatever
  the settings say.  `riscos.summary` fills "Oak wants to ...".
- AIRun runs every tool as the asking user; AITool's actions (find, read,
  info, volume, theme, network, help, start, recent, openrecent,
  screenshot, wallpaper, wifi, bluetooth, battery, power, configure) are
  compiled into it, because a program run by OS_CLI takes its caller's
  place and AIRun would never see its output.
- Tools (21): files_find, files_read, files_open, files_recent,
  files_open_recent, system_info, tasks_list, apps_start, settings_get,
  settings_set, display_theme, display_wallpaper, sound_volume,
  network_status, wifi, bluetooth_status, battery_status, power,
  screenshot, configure_open, help_search.  No timer or alarm exists in
  the OS, so there is no tool for one.
- History: <Choices$Write>.AI.History.S<login session>, JSON lines, written
  on the asker's own thread (so the file is theirs).
- The engine stops 30 seconds after the last session closes, else after
  the idle time.
- Settings and tools are read by the module's worker, as the system, the
  first time they are wanted; <AI$Dir> is read in the caller's context and
  kept (a desktop session's variables and the machine's may differ).
- "Start Oak when I log in" (Configure, AI, General): the person's own
  Choices:Boot.Tasks.Oak, chown'd to them (the page runs as root); off
  unless ticked.
- AIServe (7.5): a program, not the module: started by !AI's !Boot and by
  the page's Set when "http" goes on; ends within 5 s of it going off.
- The Filer's File menu has "Ask Oak about this file" while Oak is running
  and one file is selected: Message_AIAskOak, flags file and window,
  action summarise, broadcast.
- Packaging: !AI is Sources.SystemRes.DesktopBoot.AI.!AI (not inside
  HardDisc4, which is 5.30's, checked byte for byte); Tools.mkboot copies
  it with AIEngine, AIEngine82, AIRun, AIFetch, AIServe and the module;
  Tools.mkdiscapps puts !Oak in Apps.  Theme drawings: Themes.mkpaper
  "oak" (!ai, !oak, co_ai) and "dict" (!dictionarie).
- The Configure page is under System, beside Spelling and the Bin.


## 12. Desktop control (thelp, 17/12/2026)

Oak can work the desktop for the person, at the Wimp's level: windows,
icons and menu items are found by what they say, never by blind
coordinates, and then pointed at and clicked as a person would.

- Six tools in !AI.Tools.Desktop, risk `desktop`: Windows
  (desktop_windows) and FindControl (desktop_find) only look
  (readOnlyHint, not asked about); Click (desktop_click: opens the
  window's program first if it is not open), Menu (desktop_menu: a
  window's or an icon bar program's menu, items by name, "A > B"), Type
  (desktop_type) and Key (desktop_key) act, and are asked about every
  time ("Oak wants to control the desktop: open Configure and click
  Display"), whatever the settings say; "Allow for this session" is not
  kept for them.  Actions: AITool desktop ... (Engine.aidesk), run by
  AIRun as the person.
- Off by default, per person: their own Choices:AI.Desktop ("control on",
  and "exclude <name>" lines), set by the Configure AI page's "Desktop
  control" group (the tick, and "Never control"), chown'd to them.  The
  module offers the desktop tools only to a request whose asker has it on
  (read on the asker's thread at AI_Ask: request_t.desktop, ai_desktop_ok
  while its prompts are built); the tool checks again.
- While acting, AITool is a Wimp task "Oak" with a red banner at the top
  of the screen (moved to the bottom if what it clicks is under it):
  "Oak is controlling the desktop: press Escape to stop".  Escape
  (INKEY -113, polled between and during every step) stops it at once.
- Never types into a password field (validation string D), never into a
  window of an excluded program, never acts on an excluded program's
  windows or icon bar icon.
- Every step is logged: the kernel's log ("AIDesk: ...") and the
  person's own Choices:AI.DesktopLog.
- What it reads: Wimp_Extend 73 (Desktop.Wimp c.assist, Allocations):
  windows, a window's icons with the text the Wimp keeps copies of, and
  the menu that is up.  How it acts: Programmer.RemoteDebug c.keypress,
  the input the USB keyboard and mouse give (PointerV absolute moves,
  KeyV transitions, the keyboard driver's buffer codes), which also gives
  RemoteDebug *KeyPress and rd's "press": the combinations *Key could
  not give (Ctrl+Space, Super with a letter) now can be.
- The tool loop's time limit is 90 s for a desktop tool (a program may be
  started and its window waited for).
