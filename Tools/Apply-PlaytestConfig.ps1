# Run only in the local, version-controlled UE5.9 template checkout, with the editor closed.
param([Parameter(Mandatory=$true)][string]$ProjectRoot)
$ErrorActionPreference = 'Stop'
$root=(Resolve-Path -LiteralPath $ProjectRoot).Path
$cfg=Join-Path $root 'Config\DefaultInput.ini'
$descriptor=Join-Path $root 'Larpsouls.uproject'
if (!(Test-Path -LiteralPath $cfg) -or !(Test-Path -LiteralPath $descriptor)) { throw 'Expected an existing Larpsouls project' }
foreach($name in @('LarpsoulsCameraLab','LarpsoulsSettingsLab','LarpsoulsCombatLab')){
    if(!(Test-Path -LiteralPath (Join-Path $root "Plugins\$name\$name.uplugin"))){throw "Missing $name"}
}
$s=[IO.File]::ReadAllText($cfg)
foreach($key in @('bEnableMouseSmoothing','bEnableFOVScaling','bEnableLegacyInputScales')){
    if($s -notmatch "(?m)^$key=(True|False)\r?$"){throw "Missing $key in template config"}
    $s=$s.Replace("$key=True","$key=False")
}
foreach($key in @('MouseX','MouseY','Mouse2D')){
    $pattern='(?m)^(\+AxisConfig=\(AxisKeyName="'+$key+'",AxisProperties=\(DeadZone=0\.000000,Sensitivity=)(?:0\.070000|1\.000000)(,Exponent=1\.000000,bInvert=False\)\))'
    if($s -notmatch $pattern){throw "Unexpected $key axis config, inspect manually"}
    $s=[regex]::Replace($s,$pattern,'${1}1.000000${2}')
}
# Reserve Tilde for the temporary combat log. Keep a separate UE console
# binding and preserve unrelated input settings/other console keys.
$section='(?m)^\[/Script/Engine.InputSettings\]\r?$'
if($s -notmatch $section){throw 'Missing InputSettings section'}
$s=[regex]::Replace($s,'(?m)^\+?ConsoleKeys=Tilde\r?\n','')
if($s -notmatch '(?m)^-ConsoleKeys=Tilde\r?$'){
    $s=[regex]::Replace($s,$section,{param($m) $m.Value.TrimEnd("`r")+"`n-ConsoleKeys=Tilde"})
}
if($s -notmatch '(?m)^\+ConsoleKeys=F10\r?$'){
    $s=[regex]::Replace($s,$section,{param($m) $m.Value.TrimEnd("`r")+"`n+ConsoleKeys=F10"})
}
$d=Get-Content -LiteralPath $descriptor -Raw | ConvertFrom-Json
foreach($name in @('LarpsoulsCameraLab','LarpsoulsSettingsLab','LarpsoulsCombatLab')){
    $found=@($d.Plugins|Where-Object Name -eq $name)
    if($found.Count -gt 1){throw "Duplicate $name"}
    if($found.Count -eq 1){$found[0].Enabled=$true}
    else{$d.Plugins+=@([pscustomobject]@{Name=$name;Enabled=$true})}
}
[IO.File]::WriteAllText($cfg,$s,[Text.UTF8Encoding]::new($false))
$d|ConvertTo-Json -Depth 10|Set-Content -LiteralPath $descriptor -Encoding UTF8
Write-Output 'Playtest config enabled. Run Wire-MouseLook.py after compiling Settings Lab.'
