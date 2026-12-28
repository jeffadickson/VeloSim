# Messages and logs

VeloSim's programs and the models they generate report through [LogForge](../external/LogForge/README.md): errors, warnings and notes of
`vfe-cs`, `velosim_cc`, `velosim_build` and `velosim_coverage`, those of a running model, and what the design prints.

Without any setting nothing looks different. Messages go to stderr, and `$display`, `$write`, `$monitor`, `$strobe`, `$info`, `$warning`,
`$error` and `$fatal` print the same text in the same order as before, at once and in order with what DPI or C++ code prints.

## A log file

| Setting | Meaning |
|---|---|
| `VELOSIM_LOG=run.jsonl` | Also write every message, and every line that the design prints, to this file. New records are added at its end |
| `VELOSIM_LOG=tcp://localhost:9000` | Send them to this address instead |

Each line is a JSON record with time, level, logger and text. The logger is `velosim` for messages and `design` for what the design prints, which also has the
simulated time as `SimTime`. A line with `%Error`, `%Warning` or `%Fatal` gets that level. The front end adds the code, file, line and column of a message.

The simulation copies output to a queue. A low-priority thread turns it into records. If more than 128 MB waits, the simulation makes records itself.
LogForge's normal-priority writer builds JSON and a separate thread sends it to a TCP viewer. The writer and sender each have a 4 MiB queue limit.
VeloSim waits for room when a queue fills, so a slow viewer can eventually delay the simulation. A disconnected viewer can miss records.

The program drains pending output at exit, including after `$fatal`. On Linux the crash handler gives the queues a short time to drain.
A crash or an external kill can leave the log incomplete.

## Cost

Measured on 2026-12-27 with Clang 19 in the cloud.

- Without `VELOSIM_LOG`, FIR-bank and PicoRV32 execute as many instructions per clock cycle as before, and 3 million `$display` lines take 1.4 s as before.
- With it, the simulation isn't held up: a program that prints 2 million lines finished its loop in about 0.5 s, and its file was complete 2.8 to 3.1 s after the start.

## For developers

- Report with `native/compiler/velosim_log.hpp`: `vsim_log::error`, `warning`, `say`, and `print` for what the design prints. It doesn't include LogForge, whose
  header takes over a second to compile and brings names such as `send` and `bind` into every model.
- `velosim_messages.cpp` connects it to LogForge. `velosim_build` compiles it once and links it into every model. A model that is compiled without
  `velosim_build` prints the same text directly, but doesn't know `VELOSIM_LOG`. To add it, compile `velosim_messages.cpp` too, with `-Iexternal/LogForge`.
- A plain model of `velosim_cc`, without `--verilator-compat`, needs no runtime and prints directly.
- The test `compiler_messages` checks text, order, and that no line is lost.
