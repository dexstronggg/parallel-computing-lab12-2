$ErrorActionPreference = 'Stop'
$env:I_MPI_FABRICS = 'shm'
$env:I_MPI_PIN = '0'
$env:OMP_DYNAMIC = 'FALSE'
$env:OMP_WAIT_POLICY = 'PASSIVE'
$env:LAB_PIN = '1'
New-Item -ItemType Directory -Force report/raw | Out-Null
$env:OMP_NUM_THREADS = '4'
mpiexec -n 2 .\build\hybrid.exe hello | Tee-Object -Variable hello
if ($LASTEXITCODE -or $hello.Count -ne 8) { throw 'Hello' }
$hello | Set-Content -Encoding ascii report/hello.txt
$configs = @('1,1','2,1','4,1','8,1','12,1','1,2','1,4','1,8','1,12',
             '2,2','2,4','4,2','2,6','4,3')
$rng = [Random]::new(1202)
foreach ($round in 1,2,3) {
    foreach ($pair in ($configs | Sort-Object { $rng.Next() })) {
        $p, $t = $pair.Split(',')
        $env:OMP_NUM_THREADS = $t
        $exe = if ($t -eq '1') { 'mpi' } else { 'hybrid' }
        $file = "report/raw/r${round}_p${p}_t${t}.csv"
        Write-Output $file
        if ($round -eq 1) {
            mpiexec -n $p ".\build\$exe.exe" check | Out-Null
            if ($LASTEXITCODE) { throw "Check $pair" }
        }
        mpiexec -n $p ".\build\$exe.exe" bench $file
        if ($LASTEXITCODE) { throw "Benchmark $pair" }
    }
}
