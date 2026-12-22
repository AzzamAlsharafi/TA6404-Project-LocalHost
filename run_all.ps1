param([int]$Repeats = 5)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
function Invoke-Checked($Command, [string[]]$Arguments) {
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Failed: $Command $Arguments" }
}
Invoke-Checked python @("datasets/verify_inputs.py")
Invoke-Checked cmake @("-S", ".", "-B", "build/cmake", "-DCMAKE_BUILD_TYPE=Release")
Invoke-Checked cmake @("--build", "build/cmake", "--config", "Release", "--parallel", "4")
Invoke-Checked ctest @("--test-dir", "build/cmake", "-C", "Release", "--output-on-failure")
$Bin = "build/cmake/Release"
if (-not (Test-Path "$Bin/phase2_experiment.exe")) { $Bin = "build/cmake" }
$i = 1
while (Test-Path (Join-Path $PSScriptRoot "output/experiment_$i")) { $i++ }
$Output = Join-Path $PSScriptRoot "output/experiment_$i"
New-Item -ItemType Directory -Force (Join-Path $Output "results") | Out-Null
Invoke-Checked "$Bin/phase2_experiment.exe" @("--mode","all","--input","results","--root",$Output,"--repeats","$Repeats")
Invoke-Checked "$Bin/sibling_benchmark.exe" @($Output)
Invoke-Checked "$Bin/sibling_rank_validation.exe" @((Join-Path $Output "results/sibling_rank_validation.csv"))
Invoke-Checked "$Bin/phase2_real_data.exe" @("--mode","wordlist","--input","datasets/real/hunspell/en_US.dic","--root",$Output,"--repeats","$Repeats")
$env:MPLBACKEND = "Agg"
Invoke-Checked python @("visualization/plot_results.py","--root",$Output)
Write-Host "Complete. Results: $Output/results (peak RSS requires Linux)."
