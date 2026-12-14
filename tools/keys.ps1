# Отправка клавиш в окно игры (Windows).
param(
    [string]$Name = "boulder",
    [string]$Keys = "Right,Right,Down,Down,Left",
    [int]$Delay = 180
)

Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Kbd {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    public const uint KEYUP = 2;
    public static void Press(byte vk) {
        keybd_event(vk, 0, 0, UIntPtr.Zero);
        System.Threading.Thread.Sleep(60);
        keybd_event(vk, 0, KEYUP, UIntPtr.Zero);
    }
}
"@

$proc = Get-Process -Name $Name -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $proc) { Write-Error "процесс '$Name' не найден"; exit 1 }
[Kbd]::SetForegroundWindow($proc.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 500

$map = @{
    'Up'=0x26; 'Down'=0x28; 'Left'=0x25; 'Right'=0x27;
    'Space'=0x20; 'R'=0x52; 'Esc'=0x1B
}

foreach ($k in $Keys.Split(',')) {
    $k = $k.Trim()
    if ($map.ContainsKey($k)) {
        [Kbd]::Press([byte]$map[$k])
        Start-Sleep -Milliseconds $Delay
    } else {
        Write-Warning "неизвестная клавиша: $k"
    }
}
Write-Output "sent: $Keys"
