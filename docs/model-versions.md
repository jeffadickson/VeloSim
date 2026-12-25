# The two versions of a model's settled logic

Most models hold their combinational logic twice. The checked version compares each signal with its old value and skips
logic whose inputs didn't change. The plain version goes by the clocks alone and computes more, without comparing.
Which one is faster depends on the design and on what it is doing, so a model times both now and then while it runs
and keeps the faster one. Both give the same results.

`VELOSIM_SETTLE=checked` or `VELOSIM_SETTLE=plain` in the environment keeps every model of a program on that version.
Any other value, or none, leaves the choice to the model. Use it

- to count instructions, since otherwise the choice can change the count from run to run
- to find out whether a wrong result comes from one version only

Models with more than 2 MB of settled logic, with coverage or that can be saved hold the checked version alone, and
ignore the setting. Models built with `VELOSIM_CHECK_SETTLE`, as the tests are, change the version every 64 steps
unless it is set.
