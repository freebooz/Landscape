param([string]$Engine="D:\UnrealEngine-5.9.0-preview-2\Engine",[string]$Blender="D:\Program Files\Blender Foundation\Blender 5.2\blender.exe",[switch]$VerifyWildlife)
$ErrorActionPreference='Stop'
$base=Split-Path $PSScriptRoot -Parent
$build=Join-Path $base 'Saved\AndroidBuild'
$mobile=Join-Path $build 'BambooValley'
$project=Join-Path $mobile 'BambooValley.uproject'
$env:GRADLE_USER_HOME=Join-Path $build 'GradleHome'
$dist=Join-Path $base 'Dist'
Set-Location -LiteralPath $base
foreach($inputFile in @("$base/Content/Maps/AlpineValley.umap","$PSScriptRoot/Launch.png")+
    @(Get-Content "$PSScriptRoot/Wildlife/SHA256SUMS" | ForEach-Object {Join-Path "$PSScriptRoot/Wildlife" ($_ -split '\s+',2)[1]})){
 if (!(Test-Path -LiteralPath $inputFile -PathType Leaf)) {throw "Missing local asset: $inputFile. See README.md."}
}
foreach($path in @($mobile,$dist,"$mobile\Config","$mobile\Build\Android\res\drawable",$env:GRADLE_USER_HOME)){
 New-Item -Path $path -ItemType Directory -Force |Out-Null
}
Copy-Item -LiteralPath "$PSScriptRoot\BambooValley.uproject.template" -Destination $project
& robocopy "$base\Content" "$mobile\Content" /E /R:2 /W:2 /NFL /NDL /NP
if ($LASTEXITCODE -ge 8){throw 'Unable to copy game assets'}
& "$PSScriptRoot/StageSpells.ps1" -mobile $mobile
$engineConfig=Get-Content "$base\Config\DefaultEngine.ini" -Raw -Encoding UTF8
$engineConfig+=[Environment]::NewLine+(Get-Content "$PSScriptRoot\MobileEngine.ini" -Raw -Encoding UTF8)
$engineConfig |Set-Content "$mobile\Config\DefaultEngine.ini" -Encoding UTF8
(Get-Content "$base\Config\DefaultInput.ini" -Raw -Encoding UTF8).Replace('DefaultTouchInterface=/Engine/MobileResources/HUD/DefaultVirtualJoysticks.DefaultVirtualJoysticks','DefaultTouchInterface=None')|Set-Content "$mobile\Config\DefaultInput.ini" -Encoding UTF8
Copy-Item -LiteralPath "$PSScriptRoot\DefaultGame.ini","$PSScriptRoot\DefaultDeviceProfiles.ini" -Destination "$mobile\Config"
& "$env:JAVA_HOME\bin\java.exe" "$PSScriptRoot\ValleyIcon.java" "$mobile\Build\Android\res"
if ($LASTEXITCODE -ne 0){throw 'Unable to generate icons'}
Copy-Item "$PSScriptRoot\Launch.png" "$mobile\Build\Android\res\drawable\splashscreen_landscape.png"
& "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -run=pythonscript "-script=$PSScriptRoot/PrepareMobile.py" -NullRHI -unattended -nop4 -stdout -UTF8Output
if ($LASTEXITCODE -ne 0){throw 'Preparing mobile lighting failed'}
& "$env:JAVA_HOME/bin/java.exe" "$PSScriptRoot/SpellIcons.java" "$build/Icons"
if ($LASTEXITCODE -ne 0){throw 'Generating spell icons failed'}
& python "$PSScriptRoot/SoundBank.py" "$build/Icons"
if ($LASTEXITCODE -ne 0){throw 'Generating audio failed'}
& "$env:JAVA_HOME/bin/java.exe" "$PSScriptRoot/Canopy.java" "$build/Icons/Canopy.png"
if ($LASTEXITCODE -ne 0){throw 'Generating canopy texture failed'}
& "$env:JAVA_HOME/bin/javac.exe" -encoding UTF-8 -d "$build/Icons" "$PSScriptRoot/LootArt.java"
if ($LASTEXITCODE -ne 0){throw 'Compiling inventory artwork failed'}
& "$env:JAVA_HOME/bin/java.exe" -cp "$build/Icons" LootArt "$build/Icons"
if ($LASTEXITCODE -ne 0){throw 'Generating inventory artwork failed'}
& $Blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python "$PSScriptRoot/Wildlife/Bake.py"
if ($LASTEXITCODE -ne 0){throw 'Baking wildlife animation failed'}
foreach ($stage in @('OptimizeMobile','SpellArt','MobileFX','Elements','CastArt','RamArt','SnowArt','Wildlife/ImportAnimals')) {
 & "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -run=pythonscript "-script=$PSScriptRoot/$stage.py" -NullRHI -unattended -nop4 -stdout -UTF8Output
 if ($LASTEXITCODE -ne 0){throw "Mobile stage failed: $stage"}
}
if ($VerifyWildlife) {
 & $Blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python "$PSScriptRoot/Wildlife/CheckMotion.py"
 if ($LASTEXITCODE -ne 0){throw 'Wildlife motion verification failed'}
 & "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities,GeometryScripting" -run=pythonscript "-script=$PSScriptRoot/Wildlife/Validate.py" -NullRHI -unattended -nop4 -stdout -UTF8Output
 if ($LASTEXITCODE -ne 0){throw 'Verifying imported wildlife meshes failed'}
 & $Blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python "$PSScriptRoot/Wildlife/Preview.py"
 if ($LASTEXITCODE -ne 0){throw 'Rendering wildlife sheet failed'}
}
& "$Engine\Build\BatchFiles\RunUAT.bat" -NoCompile -NoCompileUAT BuildCookRun "-project=$project" -platform=Android -cookflavor=ASTC -clientconfig=Development -noP4 -utf8output -unattended -nocompileeditor -skipbuildeditor "-unrealexe=$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -build -cook -map=/Game/Maps/AlpineValley -stage -pak -iostore -compressed -package -archive "-archivedirectory=$build\Archive"
if ($LASTEXITCODE -ne 0){throw 'BuildCookRun failed'}
$apk=Get-ChildItem "$build\Archive" -Filter '*.apk' -File -Recurse | Where-Object { $_.Name -like 'BambooValley*' } | Sort-Object LastWriteTime -Descending |Select-Object -First 1
if(!$apk){throw 'APK not found'}
& "$env:ANDROID_HOME\build-tools\36.0.0\apksigner.bat" verify --verbose $apk.FullName
if ($LASTEXITCODE -ne 0){throw 'Signature verification failed'}
Copy-Item -LiteralPath $apk.FullName -Destination "$dist\BambooValley-Android-arm64.apk"
Get-FileHash "$dist\BambooValley-Android-arm64.apk"
