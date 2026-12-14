# Скриншот окна по имени процесса (Windows).
param(
    [string]$Name = "boulder",
    [string]$Out = "docs\shot_win32.png"
)

Add-Type -AssemblyName System.Drawing

Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Win32Cap {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [StructLayout(LayoutKind.Sequential)]
    public struct POINT { public int X, Y; }
}
"@

$proc = Get-Process -Name $Name -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $proc) { Write-Error "процесс '$Name' не найден"; exit 1 }

$h = $proc.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Error "нет главного окна"; exit 1 }

[Win32Cap]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 600

# клиентская область: без рамки и заголовка
$cr = New-Object Win32Cap+RECT
[Win32Cap]::GetClientRect($h, [ref]$cr) | Out-Null
$pt = New-Object Win32Cap+POINT
[Win32Cap]::ClientToScreen($h, [ref]$pt) | Out-Null

$w = $cr.Right - $cr.Left
$hh = $cr.Bottom - $cr.Top

$bmp = New-Object System.Drawing.Bitmap $w, $hh
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($pt.X, $pt.Y, 0, 0, $bmp.Size)
$full = Join-Path (Get-Location) $Out
$bmp.Save($full, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()

Write-Output "saved $full (${w}x${hh})"
