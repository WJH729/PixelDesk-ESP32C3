$ErrorActionPreference = 'Stop'
$source = 'C:\Users\53360\.platformio'
$destination = 'D:\PlatformIO-Core'
$backup = 'C:\Users\53360\.platformio-migration-20261017-131737'
$reportPath = 'D:\codex\灯板\diagnostics\platformio-migration.json'
$report = [ordered]@{
    sourceCompatibilityJunction = $source
    physicalDestination = $destination
    projectData = 'D:\PlatformIO-PixelDesk'
    verification = 'Every copied file passed SHA256 before replacing the source; Python 3.11.7 and PlatformIO Core 6.2.0 startup passed.'
    originalCopyRemoved = $false
    remainingBackup = $backup
    firmwareCompiledOrUploaded = $false
}
try {
    $link = Get-Item -LiteralPath $source -Force
    if ($link.LinkType -ne 'Junction' -or $link.Target -ne $destination) { throw 'Unexpected source mapping.' }
    if ([IO.Path]::GetFullPath($backup) -cne 'C:\Users\53360\.platformio-migration-20261017-131737') { throw 'Unexpected backup path.' }
    if (Test-Path -LiteralPath $backup) {
        $item = Get-Item -LiteralPath $backup -Force
        if ($item.FullName -cne $backup -or $item.Parent.FullName -cne 'C:\Users\53360' -or
            ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Unsafe backup deletion target.' }
        # Only stop PlatformIO Home services that still use this Python environment.
        # Never stop the editor, unrelated Python programs, or build/upload tasks.
        $homeServices = Get-CimInstance Win32_Process | Where-Object {
            $_.Name -match '^python.*\.exe$' -and
            $_.ExecutablePath -like 'C:\Users\53360\.platformio\*' -and
            $_.CommandLine -match '(?i)platformio' -and
            $_.CommandLine -match '(?i)\bhome\b' -and
            $_.CommandLine -notmatch '(?i)\b(run|upload|test|debug)\b'
        }
        foreach ($service in $homeServices) { Stop-Process -Id $service.ProcessId -ErrorAction Stop }
        if ($homeServices) { Start-Sleep -Seconds 2 }
        # This backup is the original tree, already verified against D: before the rename.
        Remove-Item -LiteralPath $backup -Recurse -Force
    }
    $report.originalCopyRemoved = -not (Test-Path -LiteralPath $backup)
    $report.remainingBackup = $null
    $report.completedAt = Get-Date -Format o
    $copied = Get-ChildItem -LiteralPath $destination -Recurse -File -Force | Measure-Object Length -Sum
    $report.fileCountAtCompletion = $copied.Count
    $report.bytesAtCompletion = $copied.Sum
    $report | ConvertTo-Json | Set-Content -LiteralPath $reportPath -Encoding utf8
} catch {
    $report.cleanupError = $_.Exception.Message
    $report | ConvertTo-Json | Set-Content -LiteralPath $reportPath -Encoding utf8
    throw
}
