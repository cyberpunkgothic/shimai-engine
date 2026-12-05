param([string]$File, [int]$Cmd = 307, [string]$Proc = "PalmSim")
# Send a menu command to the simulator, then answer its file dialog with $File (no mouse use).
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class S {
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, string l);
 [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
 public delegate bool EnumProc(IntPtr h, IntPtr p);
 [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr p);
 [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EnumProc cb, IntPtr p);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 public static string Cls(IntPtr h) { var s = new StringBuilder(256); GetClassName(h, s, 256); return s.ToString(); }
 public static string Txt(IntPtr h) { var s = new StringBuilder(256); GetWindowText(h, s, 256); return s.ToString(); }
 public static IntPtr FindDialog(uint pid) { IntPtr found = IntPtr.Zero;
  EnumWindows((h, p) => { uint q; GetWindowThreadProcessId(h, out q);
   if (q == pid && IsWindowVisible(h) && Cls(h) == "#32770") { found = h; return false; } return true; }, IntPtr.Zero); return found; }
 public static string Texts(IntPtr dlg) { var sb = new StringBuilder();
  EnumChildWindows(dlg, (h, p) => { var t = Txt(h); if (t.Length > 0) sb.Append(t).Append(" / "); return true; }, IntPtr.Zero); return sb.ToString(); }
 public static IntPtr FindEdit(IntPtr dlg) { IntPtr found = IntPtr.Zero;
  EnumChildWindows(dlg, (h, p) => { if (Cls(h) == "Edit") { found = h; return false; } return true; }, IntPtr.Zero); return found; } }
"@
$p = Get-Process $Proc | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
[S]::PostMessage($p.MainWindowHandle, 0x0111, [IntPtr]$Cmd, [IntPtr]::Zero) | Out-Null
$dlg = [IntPtr]::Zero
for ($i = 0; $i -lt 30 -and $dlg -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 200; $dlg = [S]::FindDialog([uint32]$p.Id) }
if ($dlg -eq [IntPtr]::Zero) { "no dialog"; exit 1 }
"dialog: " + [S]::Txt($dlg)
if (-not $File) { exit 0 }
$edit = [S]::FindEdit($dlg)
[S]::SendMessage($edit, 0x000C, [IntPtr]::Zero, $File) | Out-Null   # WM_SETTEXT
Start-Sleep -Milliseconds 200
[S]::PostMessage($dlg, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null  # IDOK
# (a big database takes a while: wait for the dialog to go, up to 6 s, then look for an error box)
$left = $dlg
for ($i = 0; $i -lt 30 -and $left -eq $dlg; $i++) { Start-Sleep -Milliseconds 200; $left = [S]::FindDialog([uint32]$p.Id) }
Start-Sleep -Milliseconds 500
$left = [S]::FindDialog([uint32]$p.Id)
if ($left -ne [IntPtr]::Zero) { "still open: " + [S]::Txt($left) + ": " + [S]::Texts($left) } else { "done" }
