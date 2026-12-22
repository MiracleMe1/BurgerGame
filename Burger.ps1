param([ValidateSet('Edit','PackedTest','PackedTestPerf','TestPerf','Check','Editor','Maps','Play','Test','Perf','Game','Package','Init','Smoke','Bench','Packed','PackedPerf','PackedSmoke')]$Task='Check',
[string]$Root=$env:UE58_ROOT,[string]$Filter='ProjectBurger.',[int]$Tier=1,[string]$Extra='')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$project=(Resolve-Path BurgerGame.uproject).Path
$out="$PSScriptRoot\Builds"
$packedExe="$out\Windows\BurgerGame\Binaries\Win64\BurgerGame.exe"
if($Task -notlike 'Packed*' -or $Task -like 'PackedTest*'){
if(!$Root -and (Test-Path LocalEngine.txt)){ $Root=(Get-Content LocalEngine.txt -First 1).Trim() }
if(!$Root){ $Root=(Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.8' -ErrorAction SilentlyContinue).InstalledDirectory }
if(!$Root -and (Test-Path BurgerGame.sln)){
    $match=Select-String -Path BurgerGame.sln -Pattern '"([A-Z]:\\[^"]*?\\UE_5\.8)\\Engine\\' | Select-Object -First 1
    if($match){ $Root=$match.Matches[0].Groups[1].Value }
}
if(!$Root){$Root='C:\Program Files\Epic Games\UE_5.8'}
$e="$Root\Engine"
$ver=Get-Content "$e\Build\Build.version" -Raw | ConvertFrom-Json
if($ver.MajorVersion -ne 5 -or $ver.MinorVersion -ne 8){throw 'Pass -Root <UE_5.8>'}
$cmd="$e\Binaries\Win64\UnrealEditor-Cmd.exe"
$editor="$e\Binaries\Win64\UnrealEditor.exe"
$build="$e\Build\BatchFiles\Build.bat"
$uat="$e\Build\BatchFiles\RunUAT.bat"
}
$maps='/Game/ProjectBurger/Maps'
$log="$PSScriptRoot\Saved\Logs"
New-Item $log -ItemType Directory -Force | Out-Null
function Assert-BurgerExit { if($LASTEXITCODE -ne 0){throw "UE exit $LASTEXITCODE. See $log"} }
function Build-BurgerTarget($name){
    & $build $name Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=4
    Assert-BurgerExit
}
if($Task -eq 'Check'){
    $ver
    Get-Item $cmd,$editor,$build,$uat,"$e\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll"
    Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*','C:\Program Files (x86)\Windows Kits\10\Include\*'
    return
}
if($Task -in 'Editor','Init'){Build-BurgerTarget BurgerGameEditor; if($Task -eq 'Editor'){return}}
if($Task -eq 'Game'){Build-BurgerTarget BurgerGame; return}
if($Task -in 'Init','Maps'){
    & $cmd $project -run=pythonscript "-script=$PSScriptRoot\Tools\Maps.py" -unattended -nullrhi -nosound -nop4 -NoSplash "-abslog=$log\Maps.log"
    Assert-BurgerExit
    if(!(Select-String -Path "$log\Maps.log" -SimpleMatch -Pattern 'BURGER_MAPS_OK')){throw 'See Maps.log'}
    return
}
foreach($level in 'L_Kitchen','L_PerformanceTest'){
    if(!(Test-Path "Content\ProjectBurger\Maps\$level.umap")){throw 'Run ./Burger.ps1 Init'}
}
if($Task -eq 'Edit'){
    $view="$PSScriptRoot\Tools\KitchenView.py"
    Start-Process -FilePath $editor -ArgumentList @("`"$project`"","$maps/L_Kitchen",'-nosplash',"-ExecCmds=`"py $view`"") -WindowStyle Normal
    return
}
if($Task -eq 'Package'){
    Build-BurgerTarget BurgerGameEditor
    & $uat BuildCookRun -nocompileeditor "-ubtargs=-NoHotReloadFromIDE" "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$out" -package -unattended -utf8output
    Assert-BurgerExit
    return
}
if($Task -in 'Test','TestPerf','PackedTest','PackedTestPerf'){
    $testMap=if($Task -like '*Perf'){'L_PerformanceTest'}else{'L_Kitchen'}
    $testArgs=@($project,"$maps/$testMap",'-game','-nullrhi')
    if($Task -like 'Packed*'){
        $html="$out\Windows\Engine\Content\Automation"
        New-Item -ItemType Directory -Force $html | Out-Null
        Copy-Item -LiteralPath "$e\Content\Automation\Report-Template.html" -Destination "$html\Report-Template.html" -Force
        $cmd=$packedExe
        $testArgs=@("$maps/$testMap",'-windowed','-ResX=1280','-ResY=720')
    }else{Build-BurgerTarget BurgerGameEditor}
    $report="$PSScriptRoot\Saved\Automation\$(Get-Date -Format yyyyMMdd-HHmmss)"
    $testArgs+=@('-unattended','-nosound','-nop4',"-ExecCmds=Automation RunTests $Filter","-TestExit=Automation Test Queue Empty","-ReportExportPath=$report","-abslog=$log\$Task.log")
    $quoted=$testArgs | ForEach-Object { '"'+$_+'"' }
    $testProcess=Start-Process $cmd -ArgumentList $quoted -WindowStyle Hidden -PassThru -Wait
    if($testProcess.ExitCode){throw "Test process exit $($testProcess.ExitCode). See $Task.log"}
    $r=Get-Content "$report\index.json" -Raw | ConvertFrom-Json
    Write-Host "$report passed=$($r.succeeded) failed=$($r.failed)"
    if(!$r.succeeded -or $r.failed -or $r.notRun -or $r.inProcess){throw 'Incomplete or failed tests'}
    return
}
$level=if($Task -in 'Perf','Bench','PackedPerf'){'L_PerformanceTest'}else{'L_Kitchen'}
$exe=$editor
$a=@("`"$project`"","$maps/$level",'-game')
if($Task -like 'Packed*'){$exe=$packedExe;$a=@("$maps/$level")}
$a+=@('-windowed','-ResX=1280','-ResY=720','-nosplash','-nop4',"-BurgerTier=$Tier","-abslog=`"$log\$Task$Tier.log`"")
if($Extra){$a+=$Extra}
if($Task -in 'Smoke','PackedSmoke','Bench'){
    $a+=@('-unattended',"-Burger$Task")
    $p=Start-Process $exe -ArgumentList $a -PassThru -Wait -WindowStyle Hidden
    if($p.ExitCode -or !(Select-String -Path "$log\$Task$Tier.log" -Pattern 'BURGER_OK')){throw "See $Task$Tier.log"}
}else{Start-Process $exe -ArgumentList $a -WindowStyle Normal}

