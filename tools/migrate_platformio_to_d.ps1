param([switch]$Execute)
$ErrorActionPreference = 'Stop'

# Keep the old path valid: both existing virtual environments refer to its Python.
$source = 'C:\Users\53360\.platformio'
$destination = 'D:\PlatformIO-Core'
$project = 'D:\codex\灯板'
$reportPath = Join-Path $project 'diagnostics\platformio-migration.json'
$backup = 'C:\Users\53360\.platformio-migration-' + (Get-Date -Format 'yyyyMMdd-HHmmss')

if (-not $Execute) {
    Write-Output "Source: $source"
    Write-Output "Destination: $destination"
    Write-Output 'Copy, verify every file with SHA256, replace source with a junction, verify Python, then remove the verified source backup.'
    exit 0
}

if ([IO.Path]::GetFullPath($source) -cne 'C:\Users\53360\.platformio' -or
    [IO.Path]::GetFullPath($destination) -cne 'D:\PlatformIO-Core' -or
    [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($backup)) -cne 'C:\Users\53360' -or
    [IO.Path]::GetFileName($backup) -notmatch '^\.platformio-migration-\d{8}-\d{6}$') {
    throw 'Migration path validation failed.'
}

$sourceItem = Get-Item -LiteralPath $source -Force
if ($sourceItem.Attributes -band [IO.FileAttributes]::ReparsePoint) {
    throw 'Source is already a link. Inspect it before running migration again.'
}
if (Test-Path -LiteralPath $destination) { throw 'Destination already exists; refusing to overwrite it.' }
if (Test-Path -LiteralPath $backup) { throw 'Backup path already exists.' }
$busy = Get-CimInstance Win32_Process | Where-Object {
    $_.Name -match '^(python.*|platformio|esptool|ninja|xtensa.*)\.exe$' -and
    $_.CommandLine -match '(?i)(platformio|pixeldesk|D:\\codex\\灯板)'
}
if ($busy) { throw ('Close running PlatformIO tasks first: ' + (($busy | ForEach-Object { $_.ProcessId }) -join ', ')) }
if (Get-ChildItem -LiteralPath $source -Force -Recurse | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint } | Select-Object -First 1) {
    throw 'Source contains nested links; refusing an incomplete copy.'
}

New-Item -ItemType Directory -Path (Split-Path -Parent $reportPath) -Force | Out-Null
New-Item -ItemType Directory -Path $destination | Out-Null
Write-Output 'Copying PlatformIO files to D: ...'
& robocopy.exe $source $destination /E /COPY:DAT /DCOPY:DAT /R:1 /W:1 /XJ /NFL /NDL /NJH /NJS /NP
if ($LASTEXITCODE -ge 8) { throw "Robocopy failed: $LASTEXITCODE. Source was not changed." }

Write-Output 'Verifying file counts, sizes, and SHA256 ...'
$sourceFiles = @(Get-ChildItem -LiteralPath $source -Recurse -Force -File)
$destinationFiles = @(Get-ChildItem -LiteralPath $destination -Recurse -Force -File)
if ($sourceFiles.Count -ne $destinationFiles.Count) { throw 'File count mismatch. Source was not changed.' }
$totalBytes = [long]0
$checkedFiles = 0
foreach ($file in $sourceFiles) {
    $relative = $file.FullName.Substring($source.Length + 1)
    $copy = Get-Item -LiteralPath (Join-Path $destination $relative)
    if ($copy.Length -ne $file.Length -or
        (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne
        (Get-FileHash -LiteralPath $copy.FullName -Algorithm SHA256).Hash) {
        throw "Verification failed: $relative. Source was not changed."
    }
    $totalBytes += $file.Length
    $checkedFiles++
    if ($checkedFiles % 5000 -eq 0) { Write-Output "Verified $checkedFiles / $($sourceFiles.Count) files." }
}

# The validated backup stays beside the original path so this rename is atomic.
Move-Item -LiteralPath $source -Destination $backup
try {
    New-Item -ItemType Junction -Path $source -Target $destination | Out-Null
} catch {
    Move-Item -LiteralPath $backup -Destination $source
    throw
}
$junction = Get-Item -LiteralPath $source -Force
if ($junction.LinkType -ne 'Junction' -or $junction.Target -ne $destination) {
    throw "Junction verification failed. Original data retained at $backup"
}
foreach ($python in @(
    'C:\Users\53360\.platformio\python3\python.exe',
    'C:\Users\53360\.platformio\penv\Scripts\python.exe',
    'D:\PlatformIO-PixelDesk\penv\Scripts\python.exe'
)) {
    & $python -B -c 'import sys,ssl; print(sys.executable, sys.version.split()[0])'
    if ($LASTEXITCODE -ne 0) { throw "Python verification failed. Original backup retained: $backup" }
}
& 'C:\Users\53360\.platformio\penv\Scripts\python.exe' -B -m platformio --version
if ($LASTEXITCODE -ne 0) { throw "PlatformIO verification failed. Original backup retained: $backup" }

# Recheck the exact absolute deletion target; never traverse the new junction.
$backupItem = Get-Item -LiteralPath $backup -Force
if ($backupItem.FullName -cne $backup -or
    $backupItem.Attributes -band [IO.FileAttributes]::ReparsePoint -or
    $backupItem.Parent.FullName -cne 'C:\Users\53360') {
    throw 'Backup deletion target validation failed.'
}
$migrationReport = [ordered]@{
    completedAt = (Get-Date -Format o)
    sourceCompatibilityJunction = $source
    physicalDestination = $destination
    projectData = 'D:\PlatformIO-PixelDesk'
    verifiedFileCount = $sourceFiles.Count
    verifiedBytes = $totalBytes
    verification = 'SHA256 for every copied file; Python and PlatformIO version checks'
    originalCopyRemoved = $false
    remainingBackup = $backup
    firmwareCompiledOrUploaded = $false
}
$migrationReport | ConvertTo-Json | Set-Content -LiteralPath $reportPath -Encoding utf8
try {
    Remove-Item -LiteralPath $backup -Recurse -Force
    $migrationReport.originalCopyRemoved = $true
    $migrationReport.remainingBackup = $null
} catch {
    $migrationReport.cleanupError = $_.Exception.Message
    $migrationReport | ConvertTo-Json | Set-Content -LiteralPath $reportPath -Encoding utf8
    throw
}
$migrationReport | ConvertTo-Json | Set-Content -LiteralPath $reportPath -Encoding utf8
Write-Output "Migration complete: $($sourceFiles.Count) files, $([math]::Round($totalBytes/1GB,2)) GiB moved to D:."
Write-Output "Report: $reportPath"
