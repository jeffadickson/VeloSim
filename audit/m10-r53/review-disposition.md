# Audit review dispositions

Review perspectives here are AI subagent reviews, not external human experts.
The reviewer was read-only and ran no builds/tests. Production was unchanged.

| Finding | Disposition and evidence |
|---|---|
| Duplicate successful generation phases could replace compile/link | Reproduced by failing `DuplicateSuccessfulGenerateCannotReplaceCompileAndLink`, then fixed with ordered unique prefix validation. |
| Negative acceptance could be labeled positive | Reproduced by failing `NegativeCannotInflatePositiveCount`, then fixed with exact derived verdict. |
| Copied source plus self-reported hash could override manifest | Reproduced by failing `InputAndSelfReportedHashCannotOverrideManifestSource`, then bound authoritative manifest source hash. |
| Host returned zero on unfinished evaluation budget | Changed host to return 124 with stderr; actual `unfinished` probe rejected after printing PASS. |
| Missing driver/generated/manifest provenance | Added hashes and local inventory; completeness strengthened after a second review. Content integrity remains distinct from execution attestation. |
| Recorded commands did not enforce policy | Reproduced by failing `AlteredGenerationCommandRejected`, then validate exact command arguments and compiler executable hashes. |
| Empty successful generated inventory accepted | Reproduced by failing `EmptySuccessfulGeneratedInventoryRejected`, then require actual generated file set and Vtop.h on successful builds. |
| Importer is snapshot-only | Explicitly documented blocked custom-driver/oracle/variant/revision/log integration; no full replay claim. Synthetic positive import fixture added. |
| Immediate assertion continuation may be legal | Report distinguishes default language error continuation from stricter declared batch policy. |
| Signed member expectation needed independent support | Hand-derived four-bit 1110=-2 for declared signed member; independent packaged Verilator reference command included. Historical Accellera discussion is explanatory, not current normative LRM. |
| F08 lacked runtime evidence in report draft | Separate unknown-system-task probe subsequently demonstrated silent PASS/zero exit, with Icarus reporting an undefined task. Unresolved function is a passing rejection control and is not conflated with F08. |

Final tests and exact mutation/coverage scope are in evidence/verification.json.
Remaining limitations: trusted local manifest/inventory, incomplete dependency
closure, no original regression inputs, no live STB host, and no broad language,
concurrency, hardware or formal qualification.
