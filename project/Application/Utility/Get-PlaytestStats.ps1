# One row per participant. Only completed attempts (including abandon) are counted.
param([string]$Directory = (Join-Path $PSScriptRoot '../../Logs/Playtest'))
$ErrorActionPreference = 'Stop'
Get-ChildItem -LiteralPath $Directory -Filter 'P*.csv' -File | Sort-Object Name | ForEach-Object {
    $id = $_.BaseName
    $stats = [ordered]@{
        Participant=$id; Attempts=0; Clears=0; Deaths=0; Abandons=0; Seconds=0.0
        Detections=0; Shots=0; Blocked=0; Left=0; LateBreaks=0
        Damage=0; Heals=0; StartedAtOne=0; DamagedToOne=0; RecoveredFromOne=0
        Opened=0; Spawned=0; Picked=0; PickupPercent=$null; MedianPickupSeconds=$null; NumericHPUsed=$false
    }
    $times = @()
    Import-Csv -LiteralPath $_.FullName | Group-Object attempt | ForEach-Object {
        $rows = $_.Group
        $end = $rows[-1]
        if ($rows[0].event -ne 'start' -or $end.event -notin 'death','clear','abandon') {
            Write-Warning "Skipping $id attempt $($_.Name) (incomplete or debug)"
            return
        }
        $stats.Attempts++
        $stats.Seconds += [double]$end.time_s
        $opened = @{}
        $hp = [double]$rows[0].hp
        foreach ($row in $rows) {
            if ($row.numeric_hp -eq '1') { $stats.NumericHPUsed = $true }
            switch ($row.event) {
                start { if ($hp -eq 1) { $stats.StartedAtOne++ } }
                clear { $stats.Clears++ }
                death { $stats.Deaths++ }
                abandon { $stats.Abandons++ }
                detected { $stats.Detections++ }
                shot { $stats.Shots++ }
                charge_blocked { $stats.Blocked++ }
                charge_left { $stats.Left++ }
                damage {
                    $stats.Damage++
                    if ([double]$row.hp -eq 1) { $stats.DamagedToOne++ }
                }
                heal {
                    $stats.Heals++
                    if ($hp -eq 1) { $stats.RecoveredFromOne++ }
                }
                chest_full { $stats.Opened++ }
                reward_spawn {
                    $stats.Opened++
                    $stats.Spawned++
                    $opened[$row.chest] = [double]$row.time_s
                }
                pickup {
                    if ($opened.ContainsKey($row.chest)) {
                        $stats.Picked++
                        $times += [double]$row.time_s - $opened[$row.chest]
                        $opened.Remove($row.chest)
                    }
                }
            }
            if ($row.event -in 'charge_blocked','charge_left' -and [double]$row.charge -ge 0.5) {
                $stats.LateBreaks++
            }
            $hp = [double]$row.hp
        }
    }
    if ($stats.Spawned) {
        $stats.PickupPercent = [math]::Round(100.0 * $stats.Picked / $stats.Spawned, 1)
    }
    if ($times.Count) {
        $sorted = @($times | Sort-Object)
        $mid = [int][math]::Floor($sorted.Count / 2)
        $stats.MedianPickupSeconds = [math]::Round(($sorted[$mid] + $sorted[$sorted.Count-1-$mid]) / 2, 3)
    }
    if ($stats.Attempts) {
        $stats.Seconds = [math]::Round($stats.Seconds, 2)
        [pscustomobject]$stats
    }
}
