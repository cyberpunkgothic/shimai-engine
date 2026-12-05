param([int]$Cmd, [int]$SimPid)
# Send one menu command to the Palm simulator (e.g. 304: Reset > Soft), no dialog, no mouse.
# Menu IDs: list them with C:\Projects\sid-player\tools\sim\menus.ps1 on PalmSim.exe.
Add-Type @"
using System; using System.Runtime.InteropServices;
public class P { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); }
"@
$p = if ($SimPid) { Get-Process -Id $SimPid } else { Get-Process PalmSim | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1 }
if (-not $p -or $p.MainWindowHandle -eq 0) { "no simulator window"; exit 1 }
[P]::PostMessage($p.MainWindowHandle, 0x0111, [IntPtr]$Cmd, [IntPtr]::Zero) | Out-Null
"sent $Cmd"
