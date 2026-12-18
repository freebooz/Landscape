param([string]$mobile,[string]$v=$env:VFX_ROOT)
$ErrorActionPreference='Stop'
if (!$v) { $v=Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'VFXTestProjects' }
foreach($src in @("$v/Content/Frostbolt","$v/MagicAttack/Content/Emberbolt","$v/ArcaneMissiles/Content/ArcaneMissiles")){
 $dst=Join-Path "$mobile/Content" (Split-Path $src -Leaf)
 & robocopy $src $dst '*.uasset' /E /NP /NFL /NDL /NJH /NJS /R:1 /W:1 /XD Demo Starwake Dragon /XF 'BP_*.uasset'
 if($LASTEXITCODE -ge 8){throw "Unable to copy $src"}
}
Copy-Item "$PSScriptRoot/Source" -Destination $mobile -Recurse -Force
