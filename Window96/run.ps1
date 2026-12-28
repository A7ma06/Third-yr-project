param([switch]$Check, [switch]$Benchmark, [switch]$RTL)
$ErrorActionPreference = "Stop"
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build,results | Out-Null
    function Build-WindowProgram($source,$name) {
        g++ -O3 -march=native -std=c++20 -funroll-loops -flto $source -o "build/$name.exe"
        if ($LASTEXITCODE -ne 0) { throw "Problem compiling $source" }
    }
    Build-WindowProgram main.cpp main
    ./build/main.exe
    if ($LASTEXITCODE -ne 0) { throw 'Example failed' }
    if ($Check) {
        Build-WindowProgram tests/check.cpp check
        ./build/check.exe | Tee-Object -FilePath results/accuracy.csv
        if ($LASTEXITCODE -ne 0) { throw 'Accuracy test failed' }
    }
    if ($Benchmark) {
        Build-WindowProgram benchmark.cpp bench
        ./build/bench.exe | Tee-Object -FilePath results/summary.txt
        if ($LASTEXITCODE -ne 0) { throw 'Benchmark failed' }
    }
    if ($RTL) {
        Build-WindowProgram tests/vectors.cpp vectors
        ./build/vectors.exe | Set-Content -Encoding ascii build/vectors.txt
        if ($LASTEXITCODE -ne 0) { throw 'Generating RTL vectors failed' }
        $iv='C:\iverilog\bin\iverilog.exe'
        $vvp='C:\iverilog\bin\vvp.exe'
        if (!(Test-Path $iv)) { $iv='iverilog'; $vvp='vvp' }
        $sim='build/row_'+[Guid]::NewGuid().ToString('N')
        & $iv -g2012 -s test_row -o $sim tests/lane.sv tests/test_row.sv
        if ($LASTEXITCODE -eq -1073741819 -and (Test-Path $sim)) {
            Write-Warning 'Icarus crashed after writing the simulation. Checking this fresh output with vvp. Confirm with a clean compiler before sign-off.'
        } elseif ($LASTEXITCODE -ne 0) { throw 'RTL compilation failed' }
        $log = & $vvp $sim
        $status=$LASTEXITCODE
        $log | Tee-Object -FilePath results/rtl.txt
        if ($status -ne 0 -or !($log -match '^PASS 120 prices')) { throw 'RTL comparison failed' }
    }
} finally {
    Pop-Location
}
