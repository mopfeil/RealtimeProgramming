# Wokwi examples for VS Code

Copies of the Wokwi examples in `../examples/` (`ex01`–`ex04`, `ex07`–`ex16`, `ex18`, `ex19`, `ex21`–`ex25`) that run in the
**Wokwi for VS Code** extension instead of the browser simulator on wokwi.com, plus the Rust examples
`ex17` and `ex20`, which exist only here (see [C, MicroPython and Rust on the Pico](#c-micropython-and-rust-on-the-pico-ex15ex20)).

The difference to the browser: Wokwi for VS Code does **not compile** anything.
You build the firmware locally with PlatformIO, and Wokwi simulates the resulting `.hex`/`.elf` file.

```
src/sketch.ino ──(PlatformIO: Build)──▶ .pio/build/uno/firmware.hex/.elf
                                                   │
diagram.json + wokwi.toml ──(Wokwi: Start Simulator)┘──▶ simulation, serial output, wokwi.vcd
```

## Folder layout

Each example folder is a self-contained PlatformIO project (the MicroPython and Rust examples `ex16`, `ex17`,
`ex19`, `ex20` differ, see [below](#c-micropython-and-rust-on-the-pico-ex15ex20)):

| File | Purpose |
|------|---------|
| `src/sketch.ino` | Copy of `../examples/<ex>/sketch.ino` |
| `diagram.json` | Copy of `../examples/<ex>/diagram.json` (circuit: Uno, logic analyzer, button, …) |
| `platformio.ini` | Build settings: board `uno`, Arduino framework, libraries |
| `wokwi.toml` | Tells Wokwi where the firmware is and where to write the logic analyzer capture |
| `<ex>.code-workspace` | VS Code workspace with just this example (open this one) |

Libraries replace `libraries.txt`:

- FreeRTOS examples (`ex01`–`ex04`, `ex09`–`ex14`, `ex21`, `ex22`) link the patched library directly from `../lib/FreeRTOS`
  (`lib_deps = symlink://../../lib/FreeRTOS`). Changes to the library take effect on the next build;
  no upload to wokwi.com and no library id are needed.
- `ex07_time_slicer` gets `TimerOne` from the PlatformIO registry.
- `ex08_avr_isr_nesting` needs no library.

> The sketches and diagrams are duplicates; `../examples/` is the master copy (the LaTeX script includes the files from there).
> After changing an example there, run `./sync.sh` to copy `sketch.ino` (or `main.py`) and `diagram.json` here.
> `./sync.sh --check` only lists differences (exit code 1 if any).

## One-time setup

1. Install [VS Code](https://code.visualstudio.com/).
2. Install the extensions **PlatformIO IDE** (`platformio.platformio-ide`) and
   **Wokwi Simulator** (`wokwi.wokwi-vscode`).
   PlatformIO downloads the AVR compiler and the Arduino core on the first build (takes a few minutes).
3. Activate the Wokwi license (free, needs a Wokwi account):
   `F1` → **Wokwi: Request a New License** → confirm in the browser (*Get your license*) →
   confirm again in VS Code. VS Code shows *License activated for …*.
   The free license has to be renewed from time to time; VS Code tells you when.

## Workflow

### 1. Open an example

Open the workspace file of one example: *File → Open Workspace from File… →
`ex01_tasks_priorities/ex01_tasks_priorities.code-workspace`* (or double-click the file;
*File → Open Folder… → `ex01_tasks_priorities`* works as well).
Each workspace contains exactly one example, so PlatformIO, Wokwi and Cargo find their
config files (`platformio.ini`, `wokwi.toml`, `Cargo.toml`) in the root without asking which project is meant,
and VS Code recommends only the extensions this example needs.
To work on two examples at the same time, open each in its own VS Code window.

### 2. Build

Click the ✓ (*PlatformIO: Build*) in the status bar, or run `pio run` in the example folder.
Successful output ends with `[SUCCESS]` and creates `.pio/build/uno/firmware.hex` and `firmware.elf`.

The warning `implicit declaration of function 'analogWrite'` comes from the trace macro in the
patched FreeRTOS library and is harmless.

### 3. Simulate

`F1` → **Wokwi: Start Simulator**. A tab with the circuit opens and the simulation starts.

- Click parts to interact: push button in `ex02`, DIP switches in `ex07`, `ex09`–`ex14` and `ex22`, potentiometer in `ex13`.
- Serial output (`ex04`, `ex07`, `ex10`–`ex14`, `ex22`) appears in the VS Code terminal panel; you can also type input there.
- The simulation runs only while the simulator tab is visible. Keep it open, e.g. in a split editor next to the code.
- Pause/resume with the button in the simulator tab.

### 4. Edit, rebuild, restart

Change `src/sketch.ino`, build again (✓), then restart the simulation
(`F1` → **Wokwi: Start Simulator** again).
Wokwi always simulates the last built firmware: if the code change seems to have no effect, check that the build succeeded.

### 5. Look at the waveforms (logic analyzer)

The logic analyzer records while the simulation runs. When you **stop** the simulation
(close the simulator tab or `F1` → **Wokwi: Stop Simulator**), Wokwi writes `wokwi.vcd` into the example folder
(path set by `vcdFile` in `wokwi.toml`).
Open it in [Surfer](https://app.surfer-project.org/) (drag and drop the file), or in GTKWave or the
*Surfer* VS Code extension.

Channels as in the browser version: D0 = pin 10, D1 = pin 11 (one trace pin per task, HIGH while the task is running);
in `ex07`: D0–D2 = pins 13/12/11 (slot jobs), D3 = pin 10 (ISR active).

Keep the run short (a few seconds of simulated time): the logic analyzer has a limited sample buffer.

### 6. Optional: debugging with GDB

Every `wokwi.toml` already sets `gdbServerPort = 3333` (`ex09`: 3334). `ex08` and `ex09` come with a
complete debug setup, see [Stack examples with the debugger](#stack-examples-with-the-debugger-ex08-ex09).
For the other examples:

1. Install the **C/C++** extension (`ms-vscode.cpptools`) and a recent `avr-gdb`
   (the one bundled with the Arduino IDE is too old; see <https://docs.wokwi.com/vscode/debugging>).
2. Create `.vscode/launch.json` in the example folder:

   ```json
   {
     "version": "0.2.0",
     "configurations": [
       {
         "name": "Wokwi GDB",
         "type": "cppdbg",
         "request": "launch",
         "program": "${workspaceFolder}/.pio/build/uno/firmware.elf",
         "cwd": "${workspaceFolder}",
         "MIMode": "gdb",
         "miDebuggerPath": "avr-gdb",
         "miDebuggerServerAddress": "localhost:3333"
       }
     ]
   }
   ```

3. `F1` → **Wokwi: Start Simulator and Wait for Debugger**, then `F5`. Always start Wokwi first.

Note: breakpoints stop the whole simulated CPU, including the FreeRTOS tick, so the timing on the logic analyzer
is not meaningful while debugging.

## Stack examples with the debugger (ex08, ex09)

AVR versions of the 8051 example `ex06` (nested ISR, stack overflow), made to be watched in the debugger:

| Folder | Content |
|--------|---------|
| `ex08_avr_isr_nesting` | Arduino C, no RTOS. Timer 1 ISR every 1 ms re-enables interrupts (`sei`, the `allowNesting` of the 8051 version); with long work each tick nests one level deeper. The stack grows down from `RAMEND` (0x8FF) into the application data `app` at the top of the static RAM; a stack guard stops the program. |
| `ex09_rtos_isr_nesting` | The same ISR under FreeRTOS. The ISR frames land on the stack of the interrupted task (Idle), which lies on the FreeRTOS heap. DIP switch 2 switches to deferred interrupt handling (ISR only notifies a Worker task). |

Circuit: DIP switch 1 = long work (pin 2), DIP switch 2 = deferred mode (pin 3, `ex09` only),
LEDs 4..7 = actuator output of `setpoint` (all on = correct), pin 13 = stack guard / FreeRTOS stack overflow hook.

Extra files in these two folders:

| File | Purpose |
|------|---------|
| `.vscode/launch.json` | Debug configuration *Wokwi GDB + debug.gdb* (C/C++ extension, `avr-gdb`, connects to Wokwi) |
| `debug.gdb` | Breakpoints and view commands, loaded automatically after connecting |
| `platformio.ini` | `build_type = debug` (`-Og -g`): arguments, locals and FreeRTOS TCBs are visible |

### Prerequisites

- Extension **C/C++** (`ms-vscode.cpptools`).
- A recent `avr-gdb` (version 12 or newer). The `avr-gdb` of the Arduino IDE (7.8) and of PlatformIO is too old:
  VS Code then fails with *Failed to find thread 1 for break event*.
  - **Windows:** download the latest `avr-gcc-…-x64-windows.zip` from
    <https://github.com/ZakKemble/avr-gcc-build/releases> and put `avr-gdb.exe` into `C:\avr-gcc`, so that
    `C:\avr-gcc\avr-gdb.exe` exists. Check with `C:\avr-gcc\avr-gdb.exe --version`.
    `launch.json` uses this path on Windows (`"windows": { "miDebuggerPath": … }`); for another folder change it there.
    Allow the firewall prompt for private networks: GDB connects to `localhost:3333`/`3334`.
  - **Linux:** `sudo apt install gdb-avr`. **macOS:** see <https://docs.wokwi.com/vscode/debugging>.
    On Linux and macOS `launch.json` expects `avr-gdb` in the `PATH`; otherwise put the full path into `miDebuggerPath`.

### Run a debug session

1. Build (✓).
2. `F1` → **Wokwi: Start Simulator and Wait for Debugger**.
3. `F5` (configuration *Wokwi GDB + debug.gdb*). The program runs normally (short work).
4. In the simulator tab, switch DIP switch 1 ON (long work); for `ex09` first choose switch 2.
   The program runs to the first breakpoint.
5. `F5` continues to the next breakpoint.

The times in the table below count from the moment the long work starts: in `ex08` right after flipping the switch,
in `ex09` at the next scheduler tick (the Ctrl task reads the switches after each tick).

To run both examples side by side, open each folder in its own VS Code window
(*File → Open Folder…*); `ex08` uses GDB port 3333, `ex09` port 3334.

PlatformIO adds its own *PIO Debug* entries to `launch.json` when it opens the project. They do not work with
Wokwi; keep *Wokwi GDB + debug.gdb* selected in the *Run and Debug* view.

### Breakpoints

The `dbg…()` functions in the sketches are empty; `debug.gdb` sets breakpoints on them. The breakpoints come from GDB,
not from the editor, so VS Code shows a hit like an exception (*Hit breakpoint N at 0x…*) and does not list them in
the *Breakpoints* view. Each hit prints a view in the **Debug Console**.

| Breakpoint | ex08 (Arduino C), long work | ex09 (FreeRTOS), long work, switch 2 OFF | Printed |
|------------|------|------|---------|
| `dbgNested` | 2 ms: first nested ISR, depth 2 | 2 ms: both levels on the Idle stack | `levels` |
| `dbgSetpointCorrupted` | 79 ms: level 79 overwrites `app.setpoint` | 7–8 ms: level 7 or 8 overwrites `app->setpoint` | `memmap`/`heap`, `levels` |
| `dbgStackOverflow` | 83 ms: own stack guard trips | – | `memmap` |
| `dbgRtosStackOverflow` | – | 16 ms, level 16: FreeRTOS notices at the next task switch, Idle SP about 250 bytes below its stack | `tasks`, `heap` |
| `dbgOverrun` | – | switch 2 ON: 3 ms, the Worker missed a tick (stacks stay flat) | `tasks` |
| `dbgTick` | every ISR entry, disabled | same | – |

Enable/disable: `-exec enable 6`, `-exec disable 3` (numbers from `-exec info breakpoints`).
You can of course also set your own breakpoints in the editor.

With the short work (switch 1 OFF) no breakpoint is hit: the depth stays 1. Enable `dbgTick` to look at single ISR entries.

### Views

**Run and Debug sidebar**

- *Variables → Locals*: the arguments of the `dbg…()` function, e.g. `level`, `sp`.
- *Variables → Registers → CPU*: `r0`–`r31`, `SREG` (bit 7 = I: interrupts enabled), `SP`, `PC`.
- *Call Stack*: `dbgNested` ← `__vector_11` (the Timer 1 ISR). GDB cannot unwind further through an interrupt; use `levels`.
- *Watch* (add with `+`), useful expressions:

  | Expression | Shows |
  |------------|-------|
  | `depth`, `maxDepth`, `ticks` | nesting depth, deepest depth, ISR entries |
  | `levelSP` | SP of each nesting level (difference = bytes per level) |
  | `levelTask` (ex09) | task whose stack each level uses |
  | `app` (ex08), `*app` (ex09) | application data; `setpoint` = 0xf0 when intact |
  | `*(unsigned char(*)[32])($sp + 1)` | the 32 bytes on top of the stack |
  | `$SREG >> 7` | I flag |
  | `*pxCurrentTCB` (ex09) | TCB of the running task: `pxStack` = start (lowest address) of its stack |

**Debug Console** (commands with the prefix `-exec`):

| Command | Shows |
|---------|-------|
| `-exec sv` | SP, SREG, depth and the 48 bytes on top of the stack (ex09: also the running task and its bytes left) |
| `-exec levels` | one line per nesting level: SP, bytes added, (ex09: task) and the code it interrupted, decoded from the return address on the stack |
| `-exec memmap` (ex08) | RAM layout: `RAMEND`, SP, `app.setpoint`, guard limit, `.bss` |
| `-exec tasks` (ex09) | all tasks: priority, stack start, SP, bytes left (negative = overflow) |
| `-exec heap` (ex09) | FreeRTOS heap in address order: stacks, TCBs, `app` |
| `-exec info registers` | all registers |
| `-exec x/64xb $sp+1` | raw stack memory |

GDB shows RAM addresses with an offset of 0x800000 (`0x8008d2` = RAM address 0x8d2):
on the AVR, flash and RAM both start at address 0, GDB needs the offset to tell them apart.

`levels` finds the return address of each level above the registers pushed by the ISR prologue.
Their number is set in `debug.gdb` (`$isrPushes`). After changing the ISR, `levels` warns if the value no
longer fits.

While the program is stopped, the whole simulated CPU stops, including the timers: when you continue,
the program carries on as if there had been no pause.

## Synchronization examples (ex10–ex14)

Examples for chapter 5 (synchronization) and 6 (queues). Each one runs a faulty and a correct variant,
selected with the DIP switches while the simulation runs, and prints what happens on the serial monitor.
Scheduler tick: 16 ms. Trace pins on the logic analyzer as usual (HIGH while the task runs).

| Folder | DIP switches | Serial output | Logic analyzer |
|--------|--------------|---------------|----------------|
| `ex10_counting_semaphore` | 1: OFF binary, ON counting semaphore | per burst of 5 events: `given`, `failed`, `handled` | D0 ISR, D1 Handler, D2 Report; LED 13: events lost |
| `ex11_mutex` | 1: ON = use the mutex | the status and alarm lines, mixed up without the mutex (9600 baud) | D0 Status, D1 Alarm, D2 Status holds the mutex |
| `ex12_mars_pathfinder` | 1: OFF binary semaphore (Pathfinder), ON mutex with priority inheritance (the fix) | longest wait of the bus task per second, `SYSTEM RESET` from the watchdog | D0 Bus, D1 Comm, D2 Met, D3 Met holds the lock; LED 13: reset |
| `ex13_queue_isr` | 1: slow filter (overload), 2: sensor silent (timeouts) | `mean`, `fill` of the sample queue, `wait` on the log queue, `lost`, `timeouts` (9600 baud) | D0 ISR, D1 Filter, D2 Log; LED 13: sample lost |
| `ex14_deadlock` | 1: ON = opposite lock order, 2: ON = timeout and back-off | progress counters, or `DEADLOCK?` with who holds and waits for what | D0 Meas, D1 Disp; LEDs 4/5: progress, LED 13: no progress |

What to look for:

- `ex12`: once per second (tick 64k+1) the comm task wakes while the meteo task holds the bus lock and the bus task waits.
  Without inheritance the comm task runs its 300 ms first: the bus task waits about 300 ms, the watchdog reports two resets.
  With the mutex the meteo task finishes its critical section with priority 3 first: the bus task waits about 4 ms.
  In the waveform, compare D1 (Comm) and D3 (lock held) around this tick.
- `ex14`: the deadlock is permanent: both tasks wait without timeout. Changing the switches does not help any more;
  restart the simulation. With switch 2 the display task gives up after 3 ticks and tries again (`retries`).
- `ex13`: with switch 1 the filter task needs 30 ms per 20 ms sample; switch it off again to see how many samples were lost.
  Exercise: set `LOG_BAUD` to 4800, the log task becomes too slow on average and the queues overflow.

## C, MicroPython and Rust on the Pico (ex15–ex20)

Examples for chapters 9 and 10 (realtime behaviour of C, Python and Rust). They run on the
**Raspberry Pi Pico** (RP2040), because only this board runs all three languages in Wokwi.
Each experiment exists three times, with the same job, pins, DIP switches and output format:

| Experiment | C (PlatformIO) | MicroPython | Rust (cargo) |
|------------|----------------|-------------|--------------|
| periodic job: speed, heap, GC, relative vs. absolute timing | `ex15_c_jitter` | `ex16_py_jitter` | `ex17_rust_jitter` |
| interrupt and shared data: torn reads, critical sections, latency | `ex18_c_isr_shared` | `ex19_py_irq` | `ex20_rust_isr` |

### Build

- **C** (`ex15`, `ex18`): PlatformIO as for the other examples. `platformio.ini` uses the community platform
  `https://github.com/maxgerhardt/platform-raspberrypi.git` with the arduino-pico core (the official
  `raspberrypi` platform does not have it); the first build downloads it (a few minutes).
  Firmware: `.pio/build/pico/firmware.uf2`. Output on `Serial1` (GP0/GP1) → Wokwi serial monitor.
- **MicroPython** (`ex16`, `ex19`): Wokwi for VS Code cannot copy `main.py` onto the simulated Pico.
  `../make_uf2.py` builds one file `build/main.uf2` from the MicroPython 1.29 firmware (downloaded once into
  `.micropython/`) and a LittleFS file system that contains `main.py`. Once: Run Task **set up ../.venv (once)**
  (installs `littlefs-python` and `mpremote` from `requirements.txt`). Then Run Task
  **build main.uf2** (or `python ../make_uf2.py` in the example folder) after every change of `main.py`.
  Output: the MicroPython REPL on USB, shown in the Wokwi terminal. The REPL is also reachable on
  port 4000: `mpremote connect port:rfc2217://localhost:4000` (e.g. to `run` a changed `main.py` without rebuilding).
- **Rust** (`ex17`, `ex20`): once `rustup target add thumbv6m-none-eabi`, then `cargo build --release`
  (default build task). Firmware: `target/thumbv6m-none-eabi/release/<name>` (ELF, `debug = false` keeps it small).
  `cargo build --release --example race` in `ex20` is **rejected on purpose** (E0277: a `RefCell` shared with an ISR).
  The Rust examples have no copy in `../examples/` and are not touched by `sync.sh`.

### What to look for

| Folder | DIP switches | Serial output | Logic analyzer |
|--------|--------------|---------------|----------------|
| `ex15`–`ex17` | 1: log record on the heap, 2: relative timing, 3: `gc.collect()` in the slack (Python only) | per 500 periods: period min/avg/max, job min/max, overruns | D0 = GP2 job, D1 = GP3 heap operation / GC |
| `ex18`–`ex20` | 1: protect the copy (interrupts off), 2: short critical section; Python: 3 soft IRQ, 4 handler allocates | per second: interrupts, copies, torn copies, latency min/max | D0 = GP5 PWM (interrupt source, wired to GP6), D1 = GP3 ISR, D2 = GP2 main copies |

Measured in Wokwi (simulated time): job time C 13–16 µs, Rust 6–7 µs, MicroPython 338–373 µs;
MicroPython with allocation: GC pause of about 6 ms every 2 s. Interrupt latency C 2 µs, Rust 1 µs,
MicroPython 18–25 µs (hard IRQ); a long critical section raises it to 89/80/161 µs.

## Realtime patterns (ex21)

`ex21_active_object` (Uno, FreeRTOS, chapter 11): pedestrian crossing. Buttons *walk* (pin 2) and
*emergency* (pin 3) → ISR → lock-free ring buffer → controller task. DIP switch 1 OFF: active object
(event-driven state machine, emergency handled at once). ON: blocking sequence with `vTaskDelay()`
(emergency handled up to 5 s late). LEDs: car red/yellow/green = pins 5/6/7, walk = pin 8.
Logic analyzer: D0 = controller task, D1 = emergency button, D2 = car red.

## Scheduling policies (ex22)

`ex22_scheduling_policies` (Uno, FreeRTOS, chapter 7): periodic tasks, deadline = end of the period
(1 tick = 16 ms). Task set 1 (DIP switch 3 OFF):

| Task | Period | CPU time per job |
|------|--------|------------------|
| A | 4 ticks (64 ms) | 36 ms |
| B | 8 ticks (128 ms) | 20 ms |
| C | 16 ticks (256 ms) | 24 ms |

FreeRTOS only offers fixed priorities and time slicing. The task `Sched` (priority 3) emulates the other
policies: at every tick and whenever a job finishes it gives the task of the chosen job priority 2 and all
others priority 1. It also releases the jobs and checks the deadlines (a late job is counted and dropped).
DIP switches 1 and 2 select the policy; a change takes effect at the next tick 16k, when all periods start together.

| Switch 1 | Switch 2 | Policy | Result per 64 ticks (measured in Wokwi) |
|----------|----------|--------|------------------------------------------|
| OFF | OFF | FreeRTOS time slicing: all three tasks priority 1, round robin with one tick per slice | A misses 4 of 16 deadlines, average response 56 ms |
| ON | OFF | rate monotonic: shortest period first | no miss; response A 37, B 57, C 119 ms, average 54 ms |
| OFF | ON | shortest remaining time first | A misses 4 of 16 deadlines; B 20 ms, C 45 ms, average 35 ms |
| ON | ON | earliest deadline first | no miss, same schedule as RM for this task set |

Serial output every 64 ticks (about 1 s): jobs done and missed, average and longest response time per task.
Logic analyzer: D0–D2 = A, B, C (pins 10–12), D3 = Sched (pin 9), D4 = Idle (pin 8),
D5 = deadline missed (pin 13, HIGH for one tick, also the LED).

DIP switch 3 selects task set 2, where RM fails and EDF does not: A 5 ticks (80 ms) / 30 ms, B 7 ticks (112 ms) / 60 ms,
total 91 %. Results per 70 ticks (two hyperperiods of 35 ticks), measured in Wokwi:

| Policy (switch 3 ON) | Result |
|----------------------|--------|
| time slicing | no miss (by chance, not guaranteed) |
| rate monotonic | B misses 2 of 10 deadlines: at 80 ms A preempts B, which still needs 11 ms until its deadline at 112 ms |
| shortest remaining time first | no miss (by chance, not guaranteed) |
| earliest deadline first | no miss; response of A 31–55 ms instead of always 31 ms |

A change of switch 3 takes effect when all periods of the current set start together (every 16 or 35 ticks).

What to look for in the waveform of task set 1, starting at a tick 16k (all three jobs released):

- Time slicing: A, B, C take turns, 16 ms each. After 64 ms A has had only 32 of its 36 ms: miss.
- RM: A runs its 36 ms at the start of each of its periods, B and C fill the gaps. C is preempted by A and finishes after 119 ms.
- SRTF: B (20 ms) and C (24 ms) run first, A starts after 44 ms and is not finished at 64 ms: miss.
  Short jobs get the best response times, but the policy does not know deadlines.

## Networking on the ESP32 (ex23–ex25)

Examples for chapter 8 (TCP/IP and UDP). ESP32 DevKit with the Arduino core 3.x (pioarduino platform; the
first build downloads it, several minutes). Wokwi for VS Code simulates the merged image
`.pio/build/esp32/firmware.factory.bin`. The ESP32 connects to the simulated access point `Wokwi-GUEST`;
the built-in **private gateway** of the extension forwards its traffic to your PC's network and the Internet.

| Folder | What it does | Controls |
|--------|--------------|----------|
| `ex23_net_addressing` | prints MAC, IP, netmask, gateway, DNS; then commands on the serial monitor: `mac <addr>`, `ip <addr>/<prefix>`, `route <addr>`, `send <addr>` (UDP + ARP table), `arp`, `dns <name>`, `show` | type in the serial monitor |
| `ex24_loopback_ipc` | two tasks talk over UDP / TCP on 127.0.0.1 (or a FreeRTOS queue); latency min/avg/max and losses every 2 s | DIP 1 UDP/TCP, 2 Nagle + two writes, 3 burst of 16 + slow receiver, 4 queue |
| `ex25_remote_echo` | NTP (UDP) round trips, TCP handshake time; TCP echo server on port 7; optional echo to the PC every 50 ms | DIP 2 ON at start: echo to `host.wokwi.internal:5005`, DIP 1 UDP/TCP |

`ex25` with the PC: start the echo server of `../examples/ex26_host_ipc` first (`python3 echo_server.py`).
The ESP32 reaches the PC as `host.wokwi.internal`. In the other direction `wokwi.toml` forwards
`localhost:8180` to port 7 of the ESP32:

```
[[net.forward]]
from = "localhost:8180"
to = "target:7"
```

so `./rtt_client tcp localhost 8180` (in `../examples/ex26_host_ipc`) measures round trips to the simulated ESP32.
`ping` does not work: the Wokwi gateway does not forward ICMP.

`ex26_host_ipc` is not a Wokwi example: a C client and a Python echo server for UDP, TCP and Unix sockets on
the PC (`../examples/ex26_host_ipc/run_all.sh`, Linux or macOS; on Windows use WSL).

> Status (2026-11-27): ex23, ex24 (all switch settings) and the NTP/TCP part of ex25 were run with wokwi-cli;
> the numbers in chapter 8 come from these runs. The echo to the PC and the port forwarding of ex25 need the
> private gateway of the extension and were not run yet. With wokwi-cli, traffic to `host.wokwi.internal` made
> the cloud simulation drop the connection, so leave DIP switch 2 off there.

## Command line (without VS Code)

```
cd ex01_tasks_priorities
pio run                     # build
wokwi-cli --timeout 5000 .  # simulate 5 s (needs WOKWI_CLI_TOKEN from https://wokwi.com/dashboard/ci)
```

## Troubleshooting

| Symptom | Cause / fix |
|---------|-------------|
| *Firmware not found* when starting Wokwi | Build first; check the path in `wokwi.toml` |
| Wokwi asks for a license | `F1` → **Wokwi: Request a New License** |
| Simulation stalls | Simulator tab hidden: bring it to the front |
| No `wokwi.vcd` | The file is written only when the simulation is stopped |
| `Arduino_FreeRTOS.h: No such file` | The example was moved: `lib_deps` in `platformio.ini` is a path relative to the example folder |
| `F5` fails: *Unable to start debugging* / connection refused | Start Wokwi first with **Start Simulator and Wait for Debugger**; check that the port in `launch.json` matches `gdbServerPort` in `wokwi.toml` |
| `F5` fails: `avr-gdb` not found | Install `avr-gdb` or set the full path in `miDebuggerPath` |
| `F5` fails: *Failed to find thread 1 for break event* | `avr-gdb` too old (Arduino IDE / PlatformIO): use a current one, see [Prerequisites](#prerequisites) |
| No breakpoint is hit (ex08/ex09) | DIP switch 1 is OFF (short work): nothing goes wrong. Switch it ON |
| MicroPython example shows only the REPL banner, no output | `build/main.uf2` not built or old: Run Task **build main.uf2** |
| `cargo build`: *can't find crate for `core`* | `rustup target add thumbv6m-none-eabi` |
