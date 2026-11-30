# Realtime Programming

Lecture on realtime programming, based on the script *RTP-Master24* (Prof. Dr. Markus Pfeil).
One LaTeX source builds either the **script** or the **slides**.

## Build

    make script      # build/script.pdf
    make slides      # build/slides.pdf
    make pptx        # pdf/RealtimeProgramming_Slides.pptx (also builds script and slides)
    make             # all three

Or set `\providecommand{\lecturemode}{script|slides}` at the top of `main.tex`.
Requires `pdflatex`, `latexmk`, `beamer`, and the `metropolis` beamer theme.

## PowerPoint deck

`pdf/RealtimeProgramming_Slides.pptx` is the slide deck for presenting with PowerPoint: every page of
`slides.pdf` as a full-slide picture, and as speaker notes the script-only text that follows the frame in
`chapters/*.tex` (the explanations the slides leave out). The slides are pictures, so change them in the
LaTeX source, not in PowerPoint. The deck is committed and must be rebuilt whenever the slides change:

    make pptx         # rebuild; Python packages go into pptx/.venv on the first run
    make check-pptx   # fails if the deck is older than the slide sources
    make hooks        # install a git pre-commit hook that runs the check

`pptx/sources.sha256` holds a hash of the slide sources (`main.tex`, `preamble.tex`, `chapters/*.tex`,
the example files, `pptx/build_pptx.py`) from the last build; the check compares it with the current files.
Commit it together with the deck. With the hook installed, a commit that changes the sources without the
rebuilt deck is refused (`git commit --no-verify` skips the check once, e.g. for Overleaf merges).

## Layout

| Path | Content |
|------|---------|
| `main.tex`, `preamble.tex` | Mode switch, common setup |
| `chapters/` | Lecture content; `\scriptonly{}` / `\slidesonly{}` mark mode-specific text |
| `examples/` | Wokwi projects (`sketch.ino` or MicroPython `main.py`, `diagram.json`, `libraries.txt`), included in the text via `\wokwiexample` / `\pyexample`; `ex05_8051_*`, `ex06_8051_*`: EdSim51 assembler programs (`.asm`), included via `\edsimexample` |
| `examples_vscode/` | Copies of the Wokwi examples as PlatformIO projects for the *Wokwi for VS Code* extension, with a tutorial in `examples_vscode/README.md` |
| `lib/FreeRTOS/` | Patched Arduino FreeRTOS library used in the examples |
| `pptx/`, `pdf/` | PowerPoint deck built from the slides (see above) |

## Wokwi examples

Each example is an Arduino Uno project with a logic analyzer on D0/D1 (pins 10/11).
The patched library drives one trace pin per task: `traceTASK_SWITCHED_IN/OUT` (in `Arduino_FreeRTOS.h`) set the pin stored in the task tag (`vTaskSetApplicationTaskTag`) HIGH when the task is switched in and LOW when it is switched out. Untagged tasks (e.g. idle) use tag NULL = pin 0.
The patched library in `lib/FreeRTOS` is uploaded to Wokwi and referenced in each `libraries.txt` as `FreeRTOS@wokwi:<id>`. After changing `lib/FreeRTOS`, upload it again (Library Manager → "+" → Upload a Library) and update the id in all `libraries.txt` files.
Waveforms: Wokwi exports the logic analyzer capture automatically; open it in <https://app.surfer-project.org/>.
Reference project: <https://wokwi.com/projects/446797093390429185>

Without access to wokwi.com, use the copies in `examples_vscode/` (built locally with PlatformIO, simulated in VS Code); see `examples_vscode/README.md`.

Examples:
- `ex01`–`ex04`: FreeRTOS (tasks, ISR + semaphore, queue, run-time statistics)
- `ex10`–`ex14`: synchronization (chapters `05-synchronization.tex`, `06-queues.tex`), each with DIP switches that select the faulty and the correct variant and a serial output:
  - `ex10_counting_semaphore`: bursts of events from a timer ISR, binary semaphore loses events, counting semaphore does not
  - `ex11_mutex`: two tasks print on the serial port, without and with a mutex
  - `ex12_mars_pathfinder`: the Mars Pathfinder priority inversion (bus, watchdog, comm and meteo task), binary semaphore vs. mutex with priority inheritance
  - `ex13_queue_isr`: timer ISR → queue → filter task → queue → log task; priorities, timeouts, lost samples
  - `ex14_deadlock`: two mutexes in opposite order, fixed lock order, timeout with back-off
- `ex15`–`ex20`: realtime behaviour of C, MicroPython and Rust (chapters `09-languages-execution.tex`, `10-languages-concurrency.tex`) on the Raspberry Pi Pico; each experiment in all three languages with the same pins, DIP switches and output:
  - `ex15_c_jitter`, `ex16_py_jitter`, `ex17_rust_jitter`: periodic job every 2 ms; execution time, heap vs. fixed buffers, MicroPython garbage collection, relative vs. absolute timing
  - `ex18_c_isr_shared`, `ex19_py_irq`, `ex20_rust_isr`: PWM edge → interrupt → 8-word sample shared with the main loop; torn copies, long vs. short critical section, interrupt latency (read from the PWM counter); MicroPython hard/soft IRQ and allocation in the handler; Rust `Mutex<RefCell<_>>` vs. `static mut`, and `examples/race.rs`, which the compiler rejects
  - C and MicroPython (`sketch.ino`/`main.py`) also run on wokwi.com (Pi Pico project). The Rust examples need a local build and exist only in `examples_vscode/`.
- `ex21_active_object`: realtime patterns (chapter `11-rt-patterns.tex`): ISR → lock-free ring buffer → active object (event-driven state machine) vs. a blocking sequence with `vTaskDelay()`; emergency stop response 0 ms vs. several seconds
- `ex22_scheduling_policies`: scheduling (chapter `07-scheduling.tex`): the same three periodic tasks under FreeRTOS time slicing, rate monotonic, shortest remaining time first and EDF (DIP switches 1/2); DIP switch 3 selects a second task set (two tasks, 91 %) for which RM misses a deadline and EDF does not; the last three are emulated by a dispatcher task that changes the task priorities. Serial output: deadline misses and response times per task
- `ex23`–`ex26`: networking with TCP/IP and UDP (chapter `08-networking.tex`), ESP32 with Wi-Fi in Wokwi:
  - `ex23_net_addressing`: MAC and IPv4 addressing, subnet, routing decision, ARP, DNS; interactive commands on the serial monitor
  - `ex24_loopback_ipc`: two tasks communicate over UDP and TCP on 127.0.0.1 vs. a FreeRTOS queue; Nagle + delayed ACK (DIP 2), burst overload: UDP loses, TCP stalls (DIP 3)
  - `ex25_remote_echo`: NTP round trip and offset, TCP handshake time, echo client to the PC (`host.wokwi.internal`) and echo server with port forwarding (Wokwi for VS Code)
  - `ex26_host_ipc`: not a Wokwi example; C client and Python echo server on the PC (UDP, TCP, TCP with Nagle, Unix socket), `run_all.sh`
  - `net_addressing.html`: interactive page (MAC decoder, subnet calculator, longest prefix match, NAT/port forwarding), published at <https://claude.ai/artifact/VqT8USR6z6M9vvYcV8eqF1>
  - `tcpip_walkthrough.html`: interactive click-through of one HTTP request through a switch and three routers (ARP, DNS, NAT, TCP handshake, data, ACKs, close) with decoded frames and all device tables, published at <https://claude.ai/artifact/5Aqd267tSTAbDKoFTuVuf9>
- `ex07_time_slicer`: binary time slicer without RTOS (TimerOne library), chapter `03-time-slicer.tex`. D0–D2 = pins 13/12/11 (slot jobs), D3 = pin 10 (ISR active); DIP switch 1 makes slot 2 longer than a time slice. Based on <https://wokwi.com/projects/414976138190111745>.

## EdSim51 examples (8051 assembler)

The machine-level part (`chapters/02-machine-level.tex`: execution, interrupts, static analysis) uses the 8051 simulator EdSim51 (<https://www.edsim51.com/>) instead of Wokwi, because the effects are visible on the level of instructions, stack bytes and machine cycles.
Load the `.asm` file, press *Assm*, then *Step* or *Run*. Switch SW0 (P2.0) selects short or long ISR work.

- `ex05_8051_isr_overrun`: ISR longer than the timer period → lost ticks, starved main loop
- `ex06_8051_stack_overflow`: re-enabling the interrupt inside the ISR (nesting) → stack overflow

Both folders also contain a version for the browser simulator <https://schweigi.github.io/assembler-simulator/> (`*_sim8.asm`), which needs no installation.
That CPU has no timer, interrupts or input pins, so the subroutine `tick` emulates timer and interrupt logic (called once per loop pass, period 10 ticks).
Paste the file into the editor, edit `NWORK` (4 = short work, 25 = long work), press *Assemble* and *Run* (speed 256 Hz or more).
The console shows a tick timeline (example 5) or SETPOINT plus a nesting-depth bar (example 6).

> Status of `ex23`–`ex26` (2026-11-27): ex23, ex24 (all switch settings) and the NTP/TCP part of ex25 run with wokwi-cli, ex26 run on Linux; the numbers in chapter 8 come from these runs. The echo/port-forwarding part of ex25 (needs the VS Code private gateway) has not been run.

> Status of `ex22` (2026-11-13): built with PlatformIO and run with wokwi-cli in all eight settings of switches 1–3; the numbers in chapter 7 come from these runs. Not yet run inside the VS Code extension or on wokwi.com.
>
> Status of `ex15`–`ex21` (2026-11-10): built with PlatformIO / cargo / `make_uf2.py` and run with wokwi-cli (Wokwi simulation API) in the switch settings described in the chapters; the numbers in the chapters come from these runs. Not yet run inside the VS Code extension or on wokwi.com.
>
> Status: the Wokwi examples have not yet been run in the Wokwi simulator. The `examples_vscode/` copies compile with PlatformIO (`pio run`, atmelavr), but have not yet been run in Wokwi for VS Code. The EdSim51 examples were checked with a cycle-accurate model of the used instructions, not yet in EdSim51 itself. The `*_sim8.asm` versions were run with the simulator's original assembler and CPU code (`asm.js`, `cpu.js`) under Node.js, not yet in the browser UI.
