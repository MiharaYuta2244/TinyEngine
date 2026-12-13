# Accept one file or a wildcard covering multiple sessions.
param([string]$Path = "$PSScriptRoot\..\..\Logs\App_*.log")

$attempts = foreach ($file in Get-ChildItem -Path $Path -File) {
    foreach ($line in Get-Content -LiteralPath $file.FullName -Encoding UTF8) {
        if ($line -notmatch '\[App\]\[INFO\] attempt_end ') { continue }
        $fields = @{}
        foreach ($pair in [regex]::Matches($line, '(\w+)=(\S+)')) {
            $fields[$pair.Groups[1].Value] = $pair.Groups[2].Value
        }
        if ($fields.result -notin 'clear', 'death', 'abandon') { continue }
        [pscustomobject]@{
            Stage = [int]$fields.stage
            Result = $fields.result
            Seconds = [double]$fields.time_s
            Hits = [int]$fields.hits
        }
    }
}

if (!$attempts) {
    Write-Warning 'No completed attempts found.'
    return
}

$attempts | Group-Object Stage | Sort-Object { [int]$_.Name } | ForEach-Object {
    $clears = @($_.Group | Where-Object Result -eq 'clear')
    [pscustomobject]@{
        Stage = [int]$_.Name
        Attempts = $_.Count
        Clears = $clears.Count
        Deaths = @($_.Group | Where-Object Result -eq 'death').Count
        Abandons = @($_.Group | Where-Object Result -eq 'abandon').Count
        ClearPct = [math]::Round(100 * $clears.Count / $_.Count, 1)
        AvgClearSec = $(if ($clears.Count) { [math]::Round(($clears | Measure-Object Seconds -Average).Average, 2) })
        AvgHits = [math]::Round(($_.Group | Measure-Object Hits -Average).Average, 2)
    }
}
