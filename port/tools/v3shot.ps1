# tools/v3shot.ps1 -Name run -Frames 3000 -Every 2 -Real 1 : recorded input in Vita3K, with pictures of its window (win/out/v3k/<name>/w*.png)
param([string]$Name = "run", [int]$Frames = 3000, [double]$Every = 3, [int]$Real = 1, [int]$Max = 80, [int]$Hold = 0, [int]$From = 0, [int]$Batch = 1)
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
New-Item -ItemType Directory -Force $o, "$u\b" | Out-Null; Get-ChildItem $o, "$u\b" -File | Remove-Item
Copy-Item "$root\tools\scripts\$Name.txt" "$u\script.txt"
[IO.File]::WriteAllText("$u\bench.txt", "SC_OUT=ux0:data/sonicchaos/b`nSC_SCRIPT=ux0:data/sonicchaos/script.txt`nSC_FRAMES=$Frames`nSC_EVERY=0`nSC_REAL=$Real`nSC_HOLD=$Hold`nSC_FROM=$From`nSC_BATCH=$Batch`n")
$p = Start-Process E:\vita3k\Vita3K.exe -ArgumentList "--frontend", "sdl", "-r", "SCHAOS001" -WorkingDirectory E:\vita3k -PassThru -RedirectStandardOutput "$o\v3k.txt" -RedirectStandardError "$o\err.txt"
$t0 = Get-Date; $n = 0
while (-not $p.HasExited -and ((Get-Date) - $t0).TotalSeconds -lt $Max) {
  Start-Sleep -Milliseconds ([int]($Every * 1000)); $p.Refresh(); if ($p.HasExited) { break }
  $h = $p.MainWindowHandle; if ($h -eq [IntPtr]::Zero) { continue }
  $r = New-Object W+R; [W]::GetClientRect($h, [ref]$r) | Out-Null; if ($r.X -lt 10) { continue }
  $b = New-Object System.Drawing.Bitmap $r.X, $r.B; $g = [System.Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
  [W]::PrintWindow($h, $dc, 3) | Out-Null; $g.ReleaseHdc($dc); $b.Save(("{0}\w{1:d2}.png" -f $o, $n)); $n++; $g.Dispose(); $b.Dispose()
}
if (-not $p.HasExited) { $p.CloseMainWindow() | Out-Null; if (-not $p.WaitForExit(8000)) { Stop-Process -Id $p.Id -Force }; "stopped after $Max s" }
Remove-Item "$u\bench.txt", "$u\script.txt"; Get-ChildItem "$u\b" -File | Move-Item -Destination $o -Force; Copy-Item "$u\log.txt" $o
"pictures: $n"; Get-Content "$o\log.txt" -Tail 5
