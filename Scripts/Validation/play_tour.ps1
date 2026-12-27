<# Plays through the built game without a window and collects screenshots and frame times.
   -Quality 0..3 picks the graphics preset. Uses its own save folder, so progress is not touched. #>
param([string]$Engine = "$env:ProgramFiles\Epic Games\UE_5.9", [int]$Quality = 1, [int]$Scale = 75, [int]$Seconds = 240)
$Root = (Resolve-Path "$PSScriptRoot\..\..").Path
$User = Join-Path $Root '.build\TourUser'
Remove-Item "$User\Saved\Tour" -Recurse -Force -ErrorAction SilentlyContinue
$Exec = "sg.ViewDistanceQuality $Quality,sg.ShadowQuality $Quality,sg.PostProcessQuality $Quality,sg.TextureQuality $Quality,sg.EffectsQuality $Quality,sg.FoliageQuality $Quality,sg.ShadingQuality $Quality,r.ScreenPercentage $Scale,t.MaxFPS 0,r.VSync 0,Deadline.Tour"
$P = Start-Process "$Engine\Engine\Binaries\Win64\UnrealEditor.exe" -PassThru -ArgumentList "`"$Root\Deadline.uproject`"", '-game', '-RenderOffscreen',
    '-ResX=1920', '-ResY=1080', '-ForceRes', '-unattended', '-nosplash', "-UserDir=`"$User`"", "-ExecCmds=`"$Exec`"", "-abslog=`"$Root\.build\tour.log`""
if (-not $P.WaitForExit($Seconds * 1000)) { $P.Kill(); 'Stopped: took too long.' }
Get-ChildItem $User -Recurse -Filter report.csv | ForEach-Object { Get-Content $_.FullName }
Select-String "$Root\.build\tour.log" -Pattern 'Fatal|Ensure|Assertion|Tour: finished|Deadline.*(Error|Warning)' | Select-Object -First 20 | ForEach-Object Line
