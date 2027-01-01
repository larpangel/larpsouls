# Run from any location. Requires PowerShell 5.1+; no network or Unreal process launch.
[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateSet('Laptop','Cinematic')][string]$Profile='Laptop',
    [switch]$Preview,
    [switch]$SelfTest
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$cfg=Join-Path $root 'Config/DefaultEngine.ini'
$profiles=Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'RenderProfiles.json') | ConvertFrom-Json
$keys=@('r.RayTracing','r.RayTracing.RayTracingProxies.ProjectEnabled','r.Lumen.HardwareRayTracing','r.Lumen.Reflections.HardwareRayTracing.Translucent.Refraction.EnableForProject','DefaultGraphicsPerformance','PercentageUnusedShaderCompilingThreads')
function Get-ProfileValues([string]$name) {
    $obj=$profiles.$name
    if(!$obj){throw "Missing profile: $name"}
    $values=[ordered]@{}
    if(@($obj.PSObject.Properties.Name).Count -ne $keys.Count){throw 'Unexpected profile keys'}
    foreach($key in $keys){
        $value=[string]$obj.$key
        if($key -eq 'DefaultGraphicsPerformance'){
            if($value -notin @('Scalable','Maximum')){throw "Invalid value for $key"}
        } elseif($key -eq 'PercentageUnusedShaderCompilingThreads'){
            if($value -notmatch '^(?:100|[0-9]{1,2})$'){throw "Invalid value for $key"}
        } elseif($value -notin @('True','False')){throw "Invalid value for $key"}
        $values[$key]=$value
    }
    if(($values['r.RayTracing'] -eq 'False') -and (($values['r.Lumen.HardwareRayTracing'] -eq 'True') -or ($values['r.RayTracing.RayTracingProxies.ProjectEnabled'] -eq 'True') -or ($values['r.Lumen.Reflections.HardwareRayTracing.Translucent.Refraction.EnableForProject'] -eq 'True'))){throw 'Hardware RT options require r.RayTracing=True'}
    return $values
}
function Convert-ProfileConfig([string]$text,$values) {
    foreach($key in $keys){
        # Match only complete key lines; never replace unrelated renderer settings.
        $pattern='(?m)^'+[regex]::Escape($key)+'=[^\r\n]*'
        if(([regex]::Matches($text,$pattern)).Count -ne 1){throw "Expected exactly one setting: $key; no config written"}
        $text=[regex]::Replace($text,$pattern,($key+'='+$values[$key]))
    }
    return $text
}
if($SelfTest) {
    $laptop=Get-ProfileValues 'Laptop'; $cinematic=Get-ProfileValues 'Cinematic'
    $fixture=($keys|ForEach-Object{$_+'='+$laptop[$_]}) -join "`r`n"
    $fixture+="`r`nGameDefaultMap=/Game/Unchanged`r`nSecurityToken=`r`n"
    $up=Convert-ProfileConfig $fixture $cinematic
    if($up -notmatch '(?m)^r\.RayTracing=True\r?$' -or $up -notmatch '(?m)^DefaultGraphicsPerformance=Maximum\r?$'){throw 'Cinematic test failed'}
    if((Convert-ProfileConfig $up $laptop) -cne $fixture){throw 'Round-trip changed unrelated settings'}
    if((Convert-ProfileConfig $up $cinematic) -cne $up){throw 'Idempotence failed'}
    $rejected=$false;try{Convert-ProfileConfig ($fixture+"`r`nr.RayTracing=False") $laptop|Out-Null}catch{$rejected=$true}
    if(!$rejected){throw 'Duplicate setting accepted'}
    Write-Output 'PASS: both profiles, unchanged unrelated keys, round-trip, idempotence, duplicate rejection.'
    return
}
if(!(Test-Path -LiteralPath (Join-Path $root 'Larpsouls.uproject')) -or !(Test-Path -LiteralPath $cfg)){throw 'Run within the Larpsouls project'}
$settings=Get-ProfileValues $Profile
$before=[IO.File]::ReadAllText($cfg)
$after=Convert-ProfileConfig $before $settings
Write-Output "Profile: $Profile"
foreach($key in $keys){Write-Output "$key=$($settings[$key])"}
if($Preview){Write-Output 'Preview only. No changes.'; return}
if(Get-Process -Name UnrealEditor -ErrorAction SilentlyContinue){throw 'Close Unreal Editor normally before switching profiles.'}
$log=Join-Path $root 'Saved/Logs/Larpsouls.log'
if((Test-Path -LiteralPath $log) -and ((Get-Content -Tail 1 -LiteralPath $log) -notmatch 'Log file closed')){throw 'Last Unreal session is not confirmed closed. Save and close first.'}
if($before -ceq $after){Write-Output 'Already selected; nothing changed.'; return}
if($PSCmdlet.ShouldProcess($cfg,"Set $Profile render profile")){
    $backup=Join-Path $root ('Saved/RenderProfileBackups/'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
    New-Item -ItemType Directory -Path $backup | Out-Null
    Copy-Item -LiteralPath $cfg -Destination (Join-Path $backup 'DefaultEngine.ini')
    if([IO.File]::ReadAllText($cfg) -cne $before){throw 'Config changed since preview; no write performed.'}
    [IO.File]::WriteAllText($cfg,$after,[Text.UTF8Encoding]::new($false))
    if([IO.File]::ReadAllText($cfg) -cne $after){throw 'Config verification failed; use ignored backup.'}
    Write-Output 'Saved profile. A new editor launch may compile shaders. Your previous config is backed up under Saved/RenderProfileBackups.'
}