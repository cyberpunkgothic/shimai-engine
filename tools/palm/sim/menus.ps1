param([string]$Proc = "PalmSim")
# List the simulator window's menus: each item's ID (for post.ps1 / simcmd.ps1) and text.
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class M {
 [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
 [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
 [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int i);
 [DllImport("user32.dll")] public static extern uint GetMenuItemID(IntPtr m, int i);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetMenuString(IntPtr m, uint id, StringBuilder s, int n, uint flags);
 public static string Str(IntPtr m, int i) { var s = new StringBuilder(256); GetMenuString(m, (uint)i, s, 256, 0x400); return s.ToString(); }
}
"@
function Walk([IntPtr]$m, [string]$indent) {
  $n = [M]::GetMenuItemCount($m)
  for ($i = 0; $i -lt $n; $i++) {
    $sub = [M]::GetSubMenu($m, $i)
    $t = [M]::Str($m, $i)
    if ($sub -ne [IntPtr]::Zero) { "$indent$t >"; Walk $sub ($indent + "  ") }
    elseif ($t) { "$indent$([M]::GetMenuItemID($m, $i))  $t" }
  }
}
$p = Get-Process $Proc | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if (-not $p) { "no simulator window"; exit 1 }
$menu = [M]::GetMenu($p.MainWindowHandle)
if ($menu -eq [IntPtr]::Zero) { "no menu bar (PalmSim keeps its menu on a right-click: none listed)"; exit 0 }
Walk $menu ""
