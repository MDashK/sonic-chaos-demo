# tools/v3pad.ps1 -Name x -Shots 10,12.5 -Max 60 : the app as a player has it (no bench), with the buttons of tools/scripts/<name>.pad
# fed under SDL by the PADTEST build (src/padtest.c). Seconds count from the app's first log line. Window pictures in win/out/v3k/<name>
param([string]$Name, [double[]]$Shots, [int]$Max = 60)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class W { [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, X, B; }
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }
"@
[W]::SetProcessDPIAware() | Out-Null
$root = Split-Path $PSScriptRoot; $u = "$env:APPDATA\Vita3K\Vita3K\ux0\data\sonicchaos"; $o = "$root\win\out\v3k\$Name"
New-Item -ItemType Directory -Force $o | Out-Null; Get-ChildItem $o -File | Remove-Item
Copy-Item "$root\tools\scripts\$Name.pad" "$u\pad.txt"; if (Test-Path "$u\log.txt") { Remove-Item "$u\log.txt" }
$p = Start-Process E:\vita3k\Vita3K.exe -ArgumentList "--frontend", "sdl", "-r", "SCHAOS001" -WorkingDirectory E:\vita3k -PassThru -RedirectStandardOutput "$o\v3k.txt" -RedirectStandardError "$o\err.txt"
$t0 = Get-Date; while (-not (Test-Path "$u\log.txt") -and ((Get-Date) - $t0).TotalSeconds -lt 20) { Start-Sleep -Milliseconds 50 }
$t0 = Get-Date; $n = 0
foreach ($s in ($Shots + $Max)) {
  $w = $s - ((Get-Date) - $t0).TotalSeconds; if ($w -gt 0) { Start-Sleep -Milliseconds ([int]($w * 1000)) }; $p.Refresh()
  if ($p.HasExited) { "exited early, code $($p.ExitCode)"; break }; if ($s -eq $Max) { break }
  $h = $p.MainWindowHandle; $r = New-Object W+R; [W]::GetClientRect($h, [ref]$r) | Out-Null; if ($r.X -lt 10) { continue }
  $b = New-Object System.Drawing.Bitmap $r.X, $r.B; $g = [System.Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
  [W]::PrintWindow($h, $dc, 3) | Out-Null; $g.ReleaseHdc($dc); $b.Save(("{0}\w{1:d2}.png" -f $o, $n)); $n++; $g.Dispose(); $b.Dispose()
}
if (-not $p.HasExited) { $p.CloseMainWindow() | Out-Null; if (-not $p.WaitForExit(8000)) { Stop-Process -Id $p.Id -Force } }
Remove-Item "$u\pad.txt"; Copy-Item "$u\log.txt" $o; "pictures: $n"; Get-Content "$o\log.txt"
