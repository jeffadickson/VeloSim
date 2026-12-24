# C# randomization recovery through QUAL-244

Of the 117 drivers failing at QUAL-178, **110 now pass and 7 still fail**. All 48 baseline drivers currently report success. Two of their historical passes were false positives through QUAL-239. See the correction below. A separate regression in QUAL-209 was restored in QUAL-210. Of the 158 passing contracts, 154 executed simulations, 1 requested native compilation only (t_srandom_class_dep), 2 requested lint only (t_std_randomize_mod, t_std_randomize_no_args) and 1 required a compile error (t_constraint_array_limit). Supplemental checks do not add pass credit. The [inventory](../verification/m10/csharp-recovery.json) records each original failure, its first passing checkpoint if any, and its latest stage and first diagnostic. This is a focused two-state comparison. The 2,238-driver qualification gate is unchanged.

| Checkpoint | Group | Passing of 165 | Gains | Losses |
|---|---|---:|---:|---:|
| 178 | Baseline | 48 | 0 | 0 |
| 179 | Typed associative keys and sparse iteration | 56 | 8 | 0 |
| 180 | Wide associative keys | 57 | 1 | 0 |
| 181 | Mixed keys and fixed rows | 58 | 1 | 0 |
| 182 | Iterator projections and reductions | 62 | 4 | 0 |
| 183 | Handle assignments | 64 | 2 | 0 |
| 184 | Random state and replay | 67 | 3 | 0 |
| 185 | Package aliases and set membership | 69 | 2 | 0 |
| 186 | Weighted choices | 71 | 2 | 0 |
| 187 | Production joins | 73 | 2 | 0 |
| 188 | Null draws | 74 | 1 | 0 |
| 189 | Typed bounds and callbacks | 76 | 2 | 0 |
| 190 | Nested draws | 78 | 2 | 0 |
| 191 | Cyclic permutations | 80 | 2 | 0 |
| 192 | Per-instance modes | 82 | 2 | 0 |
| 193 | Scope arrays and rank-two sequences | 84 | 2 | 0 |
| 194 | Soft preferences | 86 | 2 | 0 |
| 195 | Graph state and staged sequence writes | 88 | 2 | 0 |
| 196 | Scoped static members and implicit draws | 91 | 3 | 0 |
| 197 | Bit predicates and failure guards | 93 | 2 | 0 |
| 198 | Process handles and copies | 96 | 3 | 0 |
| 199 | Binary schedules and seed side effects | 100 | 4 | 0 |
| 200 | Scoped set membership | 101 | 1 | 0 |
| 201 | Pure projected method bounds | 103 | 2 | 0 |
| 202 | Parameterized bases and cyclic field draws | 106 | 3 | 0 |
| 203 | Type and width forwarding | 107 | 1 | 0 |
| 204 | Two positive lint contracts | 109 | 2 | 0 |
| 205 | Validation-only null activation | 110 | 1 | 0 |
| 206 | Explicit uniqueness and structure state reads | 112 | 2 | 0 |
| 207 | Inherited array length and index constraints | 113 | 1 | 0 |
| 208 | Seeded two-state X reset | 114 | 1 | 0 |
| 209 | Pure constraints, empty conjunctions and external definitions | 117 | 4 | 1 |
| 210 | Shared activation and restored ordered factors | 120 | 3 | 0 |
| 211 | Immediate child processes and deferred weighted branches | 122 | 2 | 0 |
| 212 | Guarded pins with live module state | 124 | 2 | 0 |
| 213 | Bounded integer powers and inverse draws | 125 | 1 | 0 |
| 214 | Nested ranges and joint object distributions | 126 | 1 | 0 |
| 215 | Explicit solve order and conditional membership | 127 | 1 | 0 |
| 216 | Struct and union member domains | 129 | 2 | 0 |
| 217 | Whole-array uniqueness on inherited enum fields | 130 | 1 | 0 |
| 218 | Handle array ordering and live queue state | 132 | 2 | 0 |
| 219 | Shift ranges and sibling handle modes | 134 | 2 | 0 |
| 220 | Nested and inherited soft defaults | 136 | 2 | 0 |
| 221 | Array recurrences and interface class constructors | 138 | 2 | 0 |
| 222 | Width parameters, wide cyclic draws and packed reductions | 140 | 2 | 0 |
| 223 | Virtual child draws and nested enum fields | 142 | 2 | 0 |
| 224 | Implications and live distribution tables | 144 | 2 | 0 |
| 225 | Sequence exits and public flat storage | 146 | 2 | 0 |
| 226 | Inherited rules and equality alternatives | 147 | 1 | 0 |
| 227 | Nested queue and handle array growth | 148 | 1 | 0 |
| 228 | Fixed-array predecessor grids | 149 | 1 | 0 |
| 229 | Compiled startup and random concatenations | 150 | 1 | 0 |
| 230 | Projected reduction size diagnostics | 151 | 1 | 0 |
| 231 | Packed sets and wide nonzero fields | 152 | 1 | 0 |
| 232 | Mixed fixed and ragged row constraints | 153 | 1 | 0 |
| 233 | Implications and conditional soft cancellation | 154 | 1 | 0 |
| 234 | Array element and record solve order | 155 | 1 | 0 |
| 235 | String tuple and aggregate array draws | 156 | 1 | 0 |
| 236 | Scalar arithmetic and signed literal diagnostics | 156 | 0 | 0 |
| 237 | Handle projection and ordered handle diagnostics | 156 | 0 | 0 |
| 238 | Projected record columns and retained row domains | 157 | 1 | 0 |
| 239 | Keyed scalar class identifiers and protected conflict warnings | 158 | 1 | 0 |
| 240 | Wildcard state and two corrected real-valued checks | 158 | 0 | 0 |
| 241 | Ragged dynamic sizes and signed state bounds | 158 | 0 | 0 |
| 242 | Recursive receiver transactions and nested signed state | 158 | 0 | 0 |
| 243 | Typed handle keys, tuple axes and update expressions | 158 | 0 | 0 |
| 244 | Typed aliases and defaults | 158 | 0 | 0 |

## Cross-check

Use the 165-case C# reports under verification/m10 from QUAL-178 through QUAL-244 in numerical order. Match driver ID and SHA-256 to the baseline. For each baseline failure, record the first checkpoint with after equal to pass and the expected statuses. Positive phases require zero. For a negative compile require exit 1, no signal, an upstream pass, a matching diagnostic and golden file, and no emitted graph or executable. Simulation needs elaboration, generation, compilation and execution. Positive lint requires elaboration, generation and syntax-only validation. Check each successive before against the prior after. Track each regression separately. Native compilation alone requires elaboration, generation and a successful build. The scan covered 11055 driver records with one transient loss. The restored t_randomize is included among gains, never counted as a new recovery from the original 117. Individual reports retain the source revisions and timings. Guard replays and development previews earn no additional passes. See [qualification notes](m10-qualification.md) for reproductions.

## Interpretation

All six typed associative drivers pass their original contracts. In t_constraint_assoc_arr_basic the original driver leaves two checks in an uncalled routine. Only the separate supplemental experiment exercised those checks. Two inherited cyclic drivers have no failure guards. See QUAL-202 for the independent 16-bit permutation checks. A pass here does not imply complete language support, four-state compatibility or repeatability of a full gate.

The original t_constraint_struct_complex driver reached 38 of 40 guards. Its dynamic allocation is nested inside an empty foreach loop. Separate populated replays reached both remaining checks and deliberately corrupted values stopped at lines 320 and 321. See [QUAL-238 and the seven unresolved contracts](m10-qualification.md#seven-unresolved-contracts).

## Historical correction for real-valued checks

The table tracks raw driver statuses. Two baseline passes were false positives through QUAL-239, **t_math_real_random** and **t_randomize_real**. Across all 62 historical checkpoints, the former compared seven single bits to zero and the latter used a one-bit draw with two thresholds of zero. Withhold those 124 historical outcomes. This leaves at most 46 valid passes at QUAL-178 and 156 at QUAL-239. At QUAL-240 both drivers exercise binary64 data, and their results were checked independently. These corrections sit outside the 117 originally failing drivers. [Evidence and replay](m10-qualification.md#qual-240--wildcard-storage-and-two-false-positives-in-real-arithmetic) include mutation checks for all seven sums, the sign bit and bit zero.

## Selected row sizes and typed map checks

At QUAL-241 the exact t_randomize_method_types_unsup source returned success from both calls under separate observation. Its driver still requests the Verilator-specific negative golden. In t_randomize_complex_associative_arrays four independent mutations triggered the expected four guards. A separate check covered all 281 feasible tuples for t_constraint_global_nested, whose source only checks the randomize return. [Evidence and replay](m10-qualification.md#qual-241--ragged-dynamic-sizes-and-live-signed-state) give the test scope.

## Recursive and nested receiver tests

QUAL-242 covers 32,768 graph and activation combinations and 6,144 register checks. Two injected register failures escaped the original startup checks and were caught independently. Both unmodified models passed. See [scope and limitations](m10-qualification.md#qual-242--live-recursive-receivers-and-nested-signed-bounds).

## Map cohorts outside this denominator

The full C# inventory and all eight t_assoc drivers are reported separately. QUAL-243 recovered two of the latter, QUAL-244 a third. QUAL-245 tested 19 selected cases, including these eight. None of those map results changes the original 117. See [qualification notes](m10-qualification.md#qual-244--typed-aliases-and-non-mutating-defaults) for a reference disagreement and the exact scope.
