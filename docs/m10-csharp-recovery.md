# C# randomization recovery through QUAL-195

Of the 117 drivers failing at QUAL-178, **40 now pass and 77 still fail**. The original 48 passes held. The [inventory](../verification/m10/csharp-recovery.json) records each original failure, its first passing checkpoint if any, and its latest stage and first diagnostic. This is a focused two-state comparison. The 2,238-driver qualification gate is unchanged.

| Checkpoint | Group | Passing of 165 | New |
|---|---|---:|---:|
| 178 | Baseline | 48 | 0 |
| 179 | Typed associative keys and sparse iteration | 56 | 8 |
| 180 | Wide associative keys | 57 | 1 |
| 181 | Mixed keys and fixed rows | 58 | 1 |
| 182 | Iterator projections and reductions | 62 | 4 |
| 183 | Handle assignments | 64 | 2 |
| 184 | Random state and replay | 67 | 3 |
| 185 | Package aliases and set membership | 69 | 2 |
| 186 | Weighted choices | 71 | 2 |
| 187 | Production joins | 73 | 2 |
| 188 | Null draws | 74 | 1 |
| 189 | Typed bounds and callbacks | 76 | 2 |
| 190 | Nested draws | 78 | 2 |
| 191 | Cyclic permutations | 80 | 2 |
| 192 | Per-instance modes | 82 | 2 |
| 193 | Scope arrays and rank-two sequences | 84 | 2 |
| 194 | Soft preferences | 86 | 2 |
| 195 | Graph state and staged sequence writes | 88 | 2 |

## Cross-check

Use the 165-case C# reports under verification/m10 from QUAL-178 through QUAL-195 in numerical order. Match driver ID and SHA-256 to the baseline. For each baseline failure, record the first checkpoint with after equal to pass and all four statuses zero. Check each successive before against the prior after. Require every recovered driver to keep passing. The scan covered 2970 driver records with no losses. Individual reports retain the source revisions and timings. Guard replays and development previews earn no additional passes. See [qualification notes](m10-qualification.md) for reproductions.

## Interpretation

All six typed associative drivers pass their original contracts. In t_constraint_assoc_arr_basic the original driver leaves two checks in an uncalled routine. Only the separate supplemental experiment exercised those checks. A pass here does not imply complete language support, four-state compatibility or repeatability of a full gate.
