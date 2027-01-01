# Editable rendering and gameplay

## Rendering profiles
**Laptop** is the active development default. **Cinematic** is an opt-in high-end starting point for a desktop, not a finished photorealistic style or benchmark. The switcher only edits six renderer/worker settings; map, materials, post-processing, meshes and gameplay remain independent. Epic's project settings and engine scalability controls remain available in the editor.

From PowerShell in the project directory, with Unreal closed:
- Preview: `.\Tools\Set-RenderProfile.ps1 -Profile Cinematic -Preview`
- Apply: `.\Tools\Set-RenderProfile.ps1 -Profile Cinematic`
- Revert: `.\Tools\Set-RenderProfile.ps1 -Profile Laptop`

Edit `Tools/RenderProfiles.json` to tune the profiles. A preview never writes files; the switcher refuses ambiguous/missing settings and live editor changes, keeps an ignored backup, preserves unrelated config and does not launch Unreal. Changing hardware ray tracing can cause another shader compilation. Never delete the existing shader cache merely to switch profiles.

## Art and combat architecture
- **Target:** photographic realism like bodycam footage, but a dark original fairy-tale world. Anime influence only in sword skills, blade glow, and minimal health UI.
- Keep the template map as a smoke-test baseline. Create a separate test arena for the camera comparison and future lighting passes.
- Use Blueprint components and data assets for reusable attack timing, damage, stamina, dodge/recovery and camera variables. Do not bake balance into animations or level scripting.
- Use sockets and replaceable skeletal mesh/material instances for weapons/armor/characters. Keep placeholders separable from combat logic, so manually commissioned assets can replace them later.
- Use material instances and Post Process settings for visual treatment rather than hard-wiring a particular camera filter or lighting style into character logic. Keep a readable neutral combat view as the baseline.
- Use one short same-enemy combat encounter in both first- and third-person views; compare readability and responsiveness before choosing.
- No new models, assets, camera toggles or dodge have been implemented by this document. Next test: open the combat map, verify movement, look, attack/combo, targeting, enemy retaliation and health display.