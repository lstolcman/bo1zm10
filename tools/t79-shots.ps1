<#
.SYNOPSIS
  Task 79 supporting evidence: periodic PrintWindow shots of the visible headed
  clients during a soak. The bo1_animstall sampler is the detector; these frames
  are the visual cross-check.

.EXAMPLE
  powershell -File tools\t79-shots.ps1 -OutDir "%TEMP%\opencode\t79\zombie_cod5_prototype\stock\shots" -EverySec 30 -Count 12
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$EverySec = 30,
    [int]$Count = 12,
    [int]$MaxClients = 3
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
if (-not ('T79Win' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class T79Win
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    public delegate bool EnumProc(IntPtr h, IntPtr lp);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr lp);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    public static IntPtr[] FindGame()
    {
        var list = new System.Collections.Generic.List<IntPtr>();
        EnumProc cb = (h, lp) => {
            var b = new StringBuilder(128); GetClassNameW(h, b, 128);
            if (IsWindowVisible(h) && b.ToString() == "CoDBlackOps") list.Add(h);
            return true;
        };
        EnumWindows(cb, IntPtr.Zero);
        return list.ToArray();
    }
    public static int[] Rect(IntPtr h) { RECT r; GetWindowRect(h, out r); return new int[] { r.Left, r.Top, r.Right - r.Left, r.Bottom - r.Top }; }
    public static bool Print(IntPtr h, IntPtr hdc) { return PrintWindow(h, hdc, 2); }
}
'@
}
if (-not (Test-Path -LiteralPath $OutDir)) { New-Item -ItemType Directory -Force -Path $OutDir | Out-Null }

for ($i = 0; $i -lt $Count; ++$i) {
    $hs = @([T79Win]::FindGame() | Select-Object -First $MaxClients)
    $k = 0
    foreach ($h in $hs) {
        $k++
        $r = [T79Win]::Rect($h)
        if ($r[2] -le 0 -or $r[3] -le 0) { continue }
        $bmp = New-Object System.Drawing.Bitmap -ArgumentList $r[2], $r[3]
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $hdc = $g.GetHdc()
        $ok = [T79Win]::Print($h, $hdc)
        $g.ReleaseHdc($hdc)
        $g.Dispose()
        $path = Join-Path $OutDir ('shot-{0:D3}-client{1}.png' -f $i, $k)
        $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
        $bmp.Dispose()
    }
    if ($i -lt $Count - 1) { Start-Sleep -Seconds $EverySec }
}
