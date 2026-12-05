param([string]$Exe)
# List the menus in a simulator's PalmSim.exe (its right-click popup lives there): IDs and texts,
# for post.ps1 / simcmd.ps1.  Run it from outside the simulator's folder (its own System.dll
# would get in PowerShell's way).
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class R {
 [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr LoadLibraryEx(string f, IntPtr h, uint flags);
 [DllImport("user32.dll")] public static extern IntPtr LoadMenu(IntPtr h, IntPtr id);
 [DllImport("user32.dll")] public static extern int GetMenuItemCount(IntPtr m);
 [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr m, int i);
 [DllImport("user32.dll")] public static extern uint GetMenuItemID(IntPtr m, int i);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetMenuString(IntPtr m, uint id, StringBuilder s, int n, uint flags);
 public static string Str(IntPtr m, int i) { var s = new StringBuilder(256); GetMenuString(m, (uint)i, s, 256, 0x400); return s.ToString(); }
}
"@
function Walk([IntPtr]$m, [string]$indent) {
  $n = [R]::GetMenuItemCount($m)
  for ($i = 0; $i -lt $n; $i++) {
    $sub = [R]::GetSubMenu($m, $i)
    $t = [R]::Str($m, $i)
    if ($sub -ne [IntPtr]::Zero) { "$indent$t >"; Walk $sub ($indent + "  ") }
    elseif ($t) { "$indent$([R]::GetMenuItemID($m, $i))  $t" }
  }
}
$h = [R]::LoadLibraryEx($Exe, [IntPtr]::Zero, 2)    # as a data file
if ($h -eq [IntPtr]::Zero) { "can't open $Exe"; exit 1 }
for ($id = 1; $id -lt 1000; $id++) {
  $m = [R]::LoadMenu($h, [IntPtr]$id)
  if ($m -ne [IntPtr]::Zero) { "== menu $id"; Walk $m "" }
}
