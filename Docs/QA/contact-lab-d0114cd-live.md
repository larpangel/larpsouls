# Contact Lab d0114cd — first live playtest follow-up (2 Jan 2027)

Exact experimental revision: d0114cdfda5fb8e63e63d30d5372d3207f499996. Stable Combat Base v1 remains untouched. Independent full UE 5.9 Development Editor build completed 31/31 actions; all three module DLLs linked; standalone combat map and normal combat actions loaded. No source or asset changes in this follow-up.

## Severity: HIGH — intended live clash experience not demonstrated

Player reported no perceptible changes or clashes. First standalone run had `ls.SteelClash 2` enabled but no gameplay steel responses. In a fresh standalone session from 17:56–17:58 China time, ran `ls.BladeDiagnostics 1`, `ls.SteelClash 2`, `ls.ContactProbe draw 1.15`, and both relevant log categories at VeryVerbose. Logged 35 completed player swing/skill diagnostics, 18 enemy windups, 12 enemy contact events, three armed enemies and two existing perfect parries. Six observer crossings (all blocked=0) versus zero actual game steel responses/guard interceptions.

| Game time (s) | Blade station u | Station v | Probe count |
|---:|---:|---:|---:|
|38.705299|0.935|0.000|7|
|43.139931|0.457|0.437|13|
|46.945766|1.000|0.925|6|
|49.875969|0.990|0.024|6|
|51.282790|0.825|0.645|12|
|52.158795|0.940|0.176|7|

These observer events are rounded proxy, not tapered gameplay matches; they include passive/idle and guard crossings. At least two occur around ordinary parry or block/contact. Do not classify them as six missed eligible clashes without phase, eligibility, and tapered-query evidence. No confirmed critical fault, but no acceptance of the new model until controlled eligible contacts actually respond. Existing 88/100 offline score remains explicitly offline; runtime score withheld.

## Next verification

Add opt-in aggregated rejection telemetry in FindSteel (both sampled montage phases, state eligibility, intersection of active intervals, initial overlap vs impact, query status, earlier damage dispatch, walls, accepted response); retain a small targeted event trace. Run a controlled one-on-one encounter with known mutually active crossing intervals; compare tapered vs round profile and normal vs raised enemy guard. Confirm animation interruption and both-view presentation against actual response logs. No gameplay tuning or implementation changes by the independent QA reviewer.

[Coordination comment](https://github.com/larpangel/larpsouls/issues/1#issuecomment-8304253754)
