# Original procedural sword test sounds

`Tools/Generate-SwordSFX.py` creates short, original, non-musical test sound
effects using Python's standard library (fixed-seed noise, filters, damped
inharmonic resonances and amplitude envelopes). No internet connection,
third-party sound recordings, copyrighted music, sample pack, model or
paid asset is involved. No external asset attribution is required.
These are Larpsouls project-created placeholders, intended to be edited
or replaced as audio direction develops. This does not grant rights to
unrelated third-party assets or change the repository's licensing.

## Generate

From the project root:

```powershell
python Tools/Generate-SwordSFX.py --check
```

Python 3.9+ recommended. (Uses annotations, f-strings, stdlib wave.)
Default output is `Saved/LarpsoulsSFX`, not `Content` or source control.
To avoid accidentally replacing another sound, different content at an
existing filename causes the entire generation to stop before writing.
Identical files are reused. Choose `--out` to generate elsewhere;
`--overwrite` deliberately replaces differing output files.
`--check` synthesizes twice in memory to verify identical bytes.
The generator validates all WAV headers, headroom, finite audible signal,
RMS, zero-valued endpoints and distinct file hashes.

## Files and usage

Every file is mono 48 kHz uncompressed 16-bit PCM WAV. Mono allows UE
spatialization for arena hits. Import locally as sound waves; do not
commit binary audio or generated Unreal assets to the public source branch.

| Files (variants) | Duration | Peak | Intended cue |
|---|---:|---:|---|
| `LS_SwordWhoosh_01â€“03.wav` | .31â€“.42 s | âˆ’6 dBFS | One swing cue shortly before active contact; not once per collision sample |
| `LS_ImpactMetal_01â€“03.wav` | .33â€“.42 s | âˆ’4 dBFS | Struck metal / clash / armored contact |
| `LS_ImpactWood_01â€“03.wav` | .20â€“.25 s | âˆ’4 dBFS | Wood/crate/block contact |
| `LS_ImpactBody_01â€“03.wav` | .20â€“.27 s | âˆ’5 dBFS | Blunt training-pad/body contact (non-graphic) |
| `LS_MagicCharge_01â€“02.wav` | 1.18â€“1.24 s | âˆ’8 dBFS | Charge start with smooth rising spectral texture and .075 s tail |
| `LS_MagicRelease_01â€“02.wav` | .43â€“.51 s | âˆ’5 dBFS | Distinct charged release cue, short bright burst |

Each variant has a two-digit suffix
`_01`, `_02`, or `_03` exactly. For magic, only `_01` and `_02` exist.

Use the hold-start event for charge and stop/fade that component on cancel
or release; these are one-shots, not seamless loops. A charge lasting longer
than the recorded rise should not automatically retrigger it. Play the
release once for an accepted skill, and impact only after genuinely accepted
damage/contact. Choose a modest randomized variant among the family for
variety. Keep weapon whoosh and contact volume separate, allow users to mute,
and avoid duplicating sounds every trace sample. If mixing multiple families,
retain master headroom and tune gain in UE rather than renormalizing all
sounds to full scale. No ambient track or music is generated.

## Verification

Linux Python execution produced all 16 WAVs (667,904 total bytes). Every
file passed header/sample-count, clipping/headroom, RMS and endpoint
checks; all 16 hashes were distinct and repeat generation was byte-identical.
Observed peaks .398â€“.631, RMS .061â€“.105 normalized. Generated artifacts
remain in the test workspace only, not GitHub. A real Unreal audio import,
mix/spatialization test and human listening/playtest are still required.

## Unreal integration

After generation, with Unreal closed, run UE5.9 UnrealEditor-Cmd against the
project with `-run=pythonscript -script=Tools/Import-SwordSFX.py -nullrhi
-unattended -NoShaderCompile` (use the absolute script path on Windows). It
imports into `/Game/Larpsouls/Audio/Combat` and never overwrites existing assets.
Keep `/Content/Larpsouls/Audio/Combat/` in the local git exclude file. Windows
repeat generation and all 16 UE SoundWave files verified. The first import
report used an unsupported SoundWave duration accessor; import itself finished,
and the script now reports verified source WAV duration instead.

The native arena caches 17 optional clips (16 original sword cues and one perfect parry cue), cycles variations deterministically,
plays a whoosh once on the first valid active sweep, one material-appropriate
contact sound per swing, charge on accepted start, fade on cancellation/release,
and release only when the accepted skill montage starts. The existing scenery
feedback switch now governs both sound and shake for non-damageable contact.
The Experimental / Combat Audio options independently control swing, contact,
and charge/release volume (0 is silent, defaults .7/.8/.55). A missing clip is
silent; it cannot block damage. Actual listening and tuning are part of playtest.
