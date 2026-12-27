<#
Build, import and run DEADLINE.

  .\Scripts\Build\build.ps1              compile the editor target
  .\Scripts\Build\build.ps1 -Import      also build /Game content headlessly
  .\Scripts\Build\build.ps1 -Play        also start the game
  .\Scripts\Build\build.ps1 -Package     make a standalone Windows build in Saved\Package
  -Jobs 4                                compile this many files at once (about 2 GB of memory each)
#>
param([string]$Engine = $env:UE_ROOT, [switch]$Import, [switch]$Play, [switch]$Package, [int]$Jobs = 4)
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path "$PSScriptRoot\..\..").Path
$Project = Join-Path $Root 'Deadline.uproject'

if (-not $Engine) {
    $Installs = Get-ChildItem 'HKLM:\SOFTWARE\EpicGames\Unreal Engine' -ErrorAction SilentlyContinue |
        ForEach-Object { [pscustomobject]@{ Version = [version]$_.PSChildName; Path = (Get-ItemProperty $_.PSPath).InstalledDirectory } } |
        Where-Object { $_.Version -ge [version]'5.4' } | Sort-Object Version -Descending
    # The launcher does not always write the registry key, but it keeps a manifest per install.
    $Installs = @($Installs) + @(Get-ChildItem "$env:ProgramData\Epic\EpicGamesLauncher\Data\Manifests\*.item" -ErrorAction SilentlyContinue |
        ForEach-Object { Get-Content $_.FullName -Raw | ConvertFrom-Json } |
        Where-Object { $_.AppName -match '^UE_\d+\.\d+$' -and -not $_.bIsIncompleteInstall } |
        ForEach-Object { [pscustomobject]@{ Version = [version]($_.AppName -replace '^UE_'); Path = $_.InstallLocation } } |
        Where-Object { $_.Version -ge [version]'5.4' })
    $Installs = @($Installs | Where-Object { $_ -and (Test-Path "$($_.Path)\Engine\Build\BatchFiles\Build.bat") } | Sort-Object Version -Descending)
    if ($Installs) { $Engine = $Installs[0].Path }
}
if (-not $Engine -or -not (Test-Path "$Engine\Engine\Build\BatchFiles\Build.bat")) {
    throw 'Unreal Engine 5.4 or newer was not found. Install it from the Epic Games Launcher, or pass -Engine "C:\Path\UE_5.x".'
}
Write-Host "Using $Engine"

function Invoke-Step([string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$(Split-Path $Exe -Leaf) failed with exit code $LASTEXITCODE" }
}

Invoke-Step "$Engine\Engine\Build\BatchFiles\Build.bat" @('DeadlineEditor', 'Win64', 'Development', "-Project=$Project", '-WaitMutex', "-MaxParallelActions=$Jobs")
$Ready = Join-Path $Root 'Saved\content-ready.txt'
if ($Import -or (($Play -or $Package) -and -not (Test-Path $Ready))) {
    Invoke-Step "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @($Project, '-ExecutePythonScript=deadline_import.py', '-unattended', '-stdout')
    if (-not (Test-Path $Ready)) { throw 'The import did not finish. The reason is near the end of Saved\Logs\Deadline.log.' }
}
if ($Package) {
    Invoke-Step "$Engine\Engine\Build\BatchFiles\RunUAT.bat" @('BuildCookRun', "-project=$Project", '-platform=Win64', '-clientconfig=Shipping', '-build', '-cook', '-stage', '-pak', '-archive', "-archivedirectory=$Root\Saved\Package", '-noP4')
}
if ($Play) { Start-Process "$Engine\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList "`"$Project`"", '-game', '-windowed', '-ResX=1600', '-ResY=900' }
