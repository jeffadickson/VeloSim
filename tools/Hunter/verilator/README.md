# Faults of Verilator 5.050

**67 different faults**, each shown by a small program here that slang takes as legal: 60 wrong results, 2 crashes or endless waits while a
model runs, 2 internal errors, 2 times C++ that doesn't compile and 1 refusal of legal code. VeloSim gives the right result for all of them.
`check.sh VERILATOR` runs them all and prints those that a version of Verilator still gets wrong.

| | What goes wrong | Kind | Also with -O0 | Example |
|---|---|---|---|---|
| 1 | `->> event` never wakes anything | wrong result | yes | `01_nonblocking_event.sv` |
| 2 | A task that waits for an event it got as an argument misses it | wrong result | yes | `02_event_argument.sv` |
| 3 | `process.await()` in a loop over forked processes never returns (without -O0) or stops with a null pointer (with it) | crash | yes | `03_await_loop.sv` |
| 4 | `item.index` is always 0 in `sum() with (...)` of a fixed array | wrong result | yes | `04_item_index.sv` |
| 5 | A store to an index outside of a vector or array changes another bit or element | wrong result | yes | `05_store_outside.sv` |
| 6 | The action of an assertion runs before other processes of the same clock edge read what it changes | wrong result | yes | `06_assert_action_early.sv` |
| 7 | The action of `cover property` never runs | wrong result | yes | `07_cover_action.sv` |
| 8 | Logic that reads a variable isn't calculated again after `mailbox.get()` stored to it | wrong result | yes | `08_mailbox_get.sv` |
| 9 | `push_back(a + b)` calculates with the bits of `a` and `b`, not with those of the queue's elements | wrong result | yes | `09_push_back_bits.sv` |
| 10 | `force` on a signal of one instance also reaches another instance of the module | wrong result | only there | `10_force_other_instance.sv` |
| 11 | `'{a >>> 1, a / n}` with signed values is calculated as unsigned if the array's elements are unsigned | wrong result | yes | `11_pattern_signed_ops.sv` |
| 12 | A nonblocking store uses the old value of an index that is forced, and so does a continuous read of an array | wrong result | yes | `12_forced_index.sv` |
| 13 | A clocked block that reads through a virtual interface sees what another block stores at the same edge, and others see what it stores through one | wrong result | yes | `13_vif_new_value2.sv` |
| 14 | `{p.x, p.y} = {p.y, p.x}` on variables of an interface gives both the same value | wrong result | yes | `14_swap_interface.sv` |
| 15 | Associative arrays put negative keys after the positive ones | wrong result | yes | `15_negative_keys.sv` |
| 16 | Slices of an empty queue, or with an index outside, crash the program | crash | yes | `16_empty_slice.sv` |
| 17 | `sort`, `rsort`, `min` and `max` of a queue take negative numbers for the largest | wrong result | yes | `17_signed_queue_order.sv` |
| 18 | `q = '{a}` keeps more bits than an element of the queue has | wrong result | only there | `18_pattern_queue_bits.sv` |
| 19 | `1'(a)` of a signed `a` prints all its bits | wrong result | only there | `19_print_one_bit_cast.sv` |
| 20 | `foreach` over a fixed array of queues that starts at 3 counts from the wrong index | wrong result | yes | `20_queues_index_base.sv` |
| 21 | `r = q.pop_front()` of a row of three takes three rows from the queue | wrong result | yes | `21_pop_row_once.sv` |
| 22 | `next` and `prev` of an associative array find nothing if the key itself isn't in it | wrong result | yes | `22_next_missing_key.sv` |
| 23 | An assertion `a ##1 b \|-> (c \|\| d)` never fails | wrong result | yes | `23_implication_or.sv` |
| 24 | A method of a class inside a module reads the signals of another instance of the module | wrong result | yes | `24_class_in_module_instance.sv` |
| 25 | `%p` of an array of texts prints only the first one | wrong result | yes | `25_print_rows_of_text.sv` |
| 26 | A method called at a clock edge sees the value that another block stores at that edge | wrong result | in some designs | `26_class_method_new_value.sv` |
| 27 | `'{default: {b, a}}` for an array of packed structures fills whole structures instead of each field | wrong result | yes | `27_default_concat.sv` |
| 28 | `always @(s.f)` also runs when another field of `s` changes | wrong result | yes | `28_event_on_field_comb.sv` |
| 29 | `s.getc(0) > m` compares as unsigned with a negative `m` | wrong result | yes | `29_getc_sign.sv` |
| 30 | `solve s before d` has no effect: `s` was 1 in 0 of 400 draws, where the standard asks for about half | wrong result | yes | `30_rand_solve.sv` |
| 31 | A weak driver wins against the pull of a `tri1` or `tri0` net | wrong result | yes | `31_weak_tri1.sv` |
| 32 | Streams put bits in the wrong places of queue and array elements over 64 bits | wrong result | yes | `32_stream_unpack_wide.sv` |
| 33 | `a = '{a[3], a[2], a[1], a[0]}` overwrites elements before it has read them | wrong result | yes | `33_store_reads_array.sv` |
| 34 | `a <= #12 v` loses a value that still waits when the next one is stored | wrong result | yes | `34_delayed_waiting.sv` |
| 35 | Delayed stores to a whole vector and to parts of it end in the wrong order | wrong result | no | `35_delayed_overlap.sv` |
| 36 | A shift in a constraint, `(f << 3) == 0` with a narrow `f`, makes every draw fail | wrong result | yes | `36_rand_shift.sv` |
| 37 | `d.sum() with (int'(item)) <= 60` in a constraint makes every draw fail | wrong result | yes | `37_rand_array_size_sum.sv` |
| 38 | `randomize() with {soft ...}` breaks the limits that another constraint gives the size of a queue | wrong result | yes | `38_rand_size_with_soft.sv` |
| 39 | `(-(a <= b)) >> 1` keeps a bit too many | wrong result | only there | `39_minus_compare_shift.sv` |
| 40 | `text = #4 value` in a loop ignores the delay | wrong result | yes | `40_text_delay_loop.sv` |
| 41 | A default of a constructor argument that reads an earlier argument | internal error | yes | `41_ctor_default_arg.sv` |
| 42 | Queues or associative arrays of fixed rows whose elements have over 64 bits | internal error | yes | `42_wide_rows.sv` |
| 43 | A calculated argument of `super.new` with over 64 bits | bad C++ | yes | `43_super_new_wide.sv` |
| 44 | `'{default: ...}` for a structure with an array in it | bad C++ | yes | `44_default_nested_struct.sv` |
| 45 | `'{default: '{default: C}}` for arrays of packed arrays of an enumeration | refusal | yes | `45_default_enum_array.sv` |
| 46 | `a <= b` for whole unpacked arrays does nothing in an `initial` block, and after a wait in any block | wrong result | yes | `46_nba_whole_array.sv` |
| 47 | `case` takes a signed item such as `4'shf` for negative, though an unsigned expression makes the comparison unsigned | wrong result | yes | `47_case_signed_item.sv` |
| 48 | A `primitive` that turns 0 to 1 and 1 to 0 at the same edge gives its new value late or never | wrong result | yes | `48_primitive_toggles.sv` |
| 49 | `a <= b` right after a `wait fork` that has nothing to wait for comes too late, at the next time at which something runs | wrong result | yes | `49_wait_fork_nba.sv` |
| 50 | `min` and `max` with an expression, such as `q.min with (item * item)`, round the elements of a `real` queue before they calculate | wrong result | yes | `50_real_min_with.sv` |
| 51 | A `case` that picks a generate block takes a wrong branch if a signed constant is compared with items of other sizes | wrong result | yes | `51_generate_case_signed.sv` |
| 52 | `$sscanf` with `%d` doesn't extend the sign of a negative number in a variable of more than 64 bits | wrong result | yes | `52_sscanf_wide_signed.sv` |
| 53 | `find`, `find_first` and `find_last` search an array such as `[2:0]` from its lowest index, not from the left | wrong result | yes | `53_find_descending.sv` |
| 54 | `(a << s) << r` becomes one shift by `s + r`, and that sum is cut to the bits of `s` and `r` | wrong result | no | `54_shift_of_shift.sv` |
| 55 | `5'(rows >> n)` with a packed array of rows takes only the lowest 5 bits of `rows` into the shift | wrong result | yes | `55_cast_shifted_rows.sv` |
| 56 | `(~x) >> n` and `(~x) / n` in 32 bits are calculated as signed if `x` is an element or member of up to 16 bits | wrong result | yes | `56_inverted_element.sv` |
| 57 | A negative number of up to 31 bits that is shifted by a constant of 32 or more, `r >>> 32`, becomes 0 instead of -1. So does one of 40 bits with `9'd232` | wrong result | yes | `57_long_constant_shift.sv` |
| 58 | A bit of a `tri0` net, or of one with a `pulldown`, that nothing else drives is 0, but `net === 1'bz` says that it floats | wrong result | yes | `58_tri0_floats.sv` |
| 59 | A 0 in a wire that is only a copy of another signal counts as floating in `wire === 1'bz` | wrong result | yes | `59_copied_zero_floats.sv` |
| 60 | A drive of a bit outside of a clocking output, `cb.v[8] <= 1` for four bits, sets another bit | wrong result | yes | `60_clocking_output_outside.sv` |
| 61 | `always @(r[5:7]) w = r;` also runs when only another bit of `r` changes | wrong result | yes | `61_event_on_part.sv` |
| 62 | A static variable in a loop of a static function is already changed in the first call from a loop in `always_ff` | wrong result | yes | `62_static_local_in_loop.sv` |
| 63 | `{<< 33 {a}} = x` into an unpacked array takes the wrong bits if `x` is wider than `a` | wrong result | yes | `63_stream_from_wider.sv` |
| 64 | `a = '{a[2], a[0], a[1]}` reads elements that the same assignment has already changed | wrong result | yes | `64_pattern_reads_itself.sv` |
| 65 | `%c` of 0 cuts off the rest of the printed text | wrong result | yes | `65_print_zero_character.sv` |
| 66 | The minus sign of `%-6h` also moves later values to the left | wrong result | yes | `66_left_flag_stays.sv` |
| 67 | The value of a clocking output with a skew, `output #4 q`, arrives before a process that an event wakes at that time, not after it | wrong result | yes | `67_clocking_drive_too_early.sv` |

Not counted:

- What Verilator says it doesn't support: assignment of events, `= repeat (n) @(...)`, `process.suspend()`, some net strengths, streams of texts.
- More internal errors and bad C++ that random designs run into, without a small example so far: `V3Expand: Width mismatch`,
  `Underflow of indentation`, `Reduction over single bit value`, `STREAML w/ no temp`, `Not every generic interface implicit param is used`,
  `Can't locate varref scope`, `Inconsistent assignment`, and missing functions or types in C++ for wide assignments, streams and queues.
- Suspected from random designs, but not shown by a small program: narrow casts of wide right shifts, two shifts merged into one, signed shifts by the
  width or more, drives of clocking outputs that get lost, and `{a, b} = #4 value`.
- Cases where the standard leaves room, such as the order of processes at time 0.
- Constraints that broke on this PC on December 25 and 26 because Verilator's models had no solver. With one, Verilator still broke them in 4 of 24
  designs. Three causes are in the list. A fourth, enumerations that get a value they don't have, has no small example yet (seed 2200090005).
