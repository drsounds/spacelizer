# Opens every drop-down menu of the plugin with the mouse, as a person would, and chooses from it.
#   menus.ps1 <program> [arguments]     the app itself, or a host that shows the plugin's window
param([Parameter(Mandatory)][string]$Program, [string[]]$Arguments = @(), [string]$Pictures = "menus")

$ErrorActionPreference = "Stop"
Add-Type -ReferencedAssemblies System.Drawing.Common, System.Drawing.Primitives, System.Windows.Forms -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Desk {
  public delegate bool Each(IntPtr window, IntPtr data);
  [StructLayout(LayoutKind.Sequential)] public struct Rect { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct Point { public int X, Y; }
  [DllImport("user32.dll")] static extern bool EnumWindows(Each each, IntPtr data);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, Each each, IntPtr data);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr window, StringBuilder text, int length);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr window);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr window, out Rect rect);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr window, ref Point point);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr window, out Rect rect);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(Point point);
  [DllImport("user32.dll")] public static extern IntPtr GetAncestor(IntPtr window, uint which);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr context);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint flags, int x, int y, int data, IntPtr extra);
  public static string ClassOf(IntPtr window) { var text = new StringBuilder(256); GetClassName(window, text, 256); return text.ToString(); }
  /** A visible window of a class, on its own or in another, in one process. */
  public static IntPtr Find(uint process, string name) {
    IntPtr found = IntPtr.Zero;
    Each look = (window, data) => {
      uint owner; GetWindowThreadProcessId(window, out owner);
      if (owner == process && ClassOf(window) == name && IsWindowVisible(window)) found = window;
      return found == IntPtr.Zero;
    };
    EnumWindows((window, data) => { look(window, data); if (found == IntPtr.Zero) EnumChildWindows(window, look, data); return found == IntPtr.Zero; }, IntPtr.Zero);
    return found;
  }
}
"@
[Desk]::SetProcessDpiAwarenessContext([IntPtr]-4) | Out-Null
New-Item -ItemType Directory -Force $Pictures | Out-Null

$started = if ($Arguments) { Start-Process -PassThru $Program $Arguments } else { Start-Process -PassThru $Program }
$name = [IO.Path]::GetFileNameWithoutExtension($Program)
$failed = @()
function Say($text) { Write-Host "::notice title=Menus in $name::$text" }

function Wait-For($what, $seconds = 5) {
  for ($end = (Get-Date).AddSeconds($seconds); (Get-Date) -lt $end; Start-Sleep -Milliseconds 50) { if (& $what) { return $true } }
  return $false
}
function Find-Menu { [Desk]::Find($started.Id, "#32768") }
# Places are those of the interface before it is scaled.
function Get-Place($x, $y) {
  $rect = New-Object Desk+Rect; $corner = New-Object Desk+Point
  [Desk]::GetClientRect($plugin, [ref]$rect) | Out-Null; [Desk]::ClientToScreen($plugin, [ref]$corner) | Out-Null
  $scale = $rect.R / 1100
  return ($corner.X + $x * $scale), ($corner.Y + $y * $scale), $scale
}
function Press($sx, $sy, $held = 60) {
  [Desk]::SetCursorPos($sx, $sy) | Out-Null; Start-Sleep -Milliseconds 150
  [Desk]::mouse_event(2, 0, 0, 0, 0); Start-Sleep -Milliseconds $held; [Desk]::mouse_event(4, 0, 0, 0, 0)
}
function Press-At($x, $y) { $at = Get-Place $x $y; Press $at[0] $at[1] }
function Save-Picture($file) {
  $size = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $picture = New-Object System.Drawing.Bitmap $size.Width, $size.Height
  $g = [System.Drawing.Graphics]::FromImage($picture); $g.CopyFromScreen(0, 0, 0, 0, $picture.Size); $g.Dispose()
  $picture.Save("$PWD\$Pictures\$name-$file.png"); $picture.Dispose()
}
# What a value looks like, with the mouse away from it.
function Read-Value($x, $y) {
  $away = Get-Place 200 15; [Desk]::SetCursorPos($away[0], $away[1]) | Out-Null; Start-Sleep -Milliseconds 400
  $at = Get-Place ($x - 65) ($y - 9); $w = [int](110 * $at[2]); $h = [int](18 * $at[2])
  $picture = New-Object System.Drawing.Bitmap $w, $h
  $g = [System.Drawing.Graphics]::FromImage($picture); $g.CopyFromScreen([int]$at[0], [int]$at[1], 0, 0, $picture.Size); $g.Dispose()
  $bits = for ($i = 0; $i -lt $w; $i++) { for ($j = 0; $j -lt $h; $j += 2) { $p = $picture.GetPixel($i, $j); [int](($p.R + $p.G + $p.B) -gt 420) } }
  return -join $bits
}

try {
  if (-not (Wait-For { ($script:plugin = [Desk]::Find($started.Id, "IPlugWndClass")) -ne [IntPtr]::Zero } 20)) { throw "The plugin's window never came. Exited: $($started.HasExited)" }
  Start-Sleep 2
  $top = [Desk]::GetAncestor($plugin, 2)
  [Desk]::SetForegroundWindow($top) | Out-Null
  Start-Sleep -Milliseconds 500
  $at = Get-Place 0 0; $size = New-Object Desk+Rect; [Desk]::GetClientRect($plugin, [ref]$size) | Out-Null
  $middle = New-Object Desk+Point; $m = Get-Place 550 300; $middle.X = $m[0]; $middle.Y = $m[1]
  Say "window $($size.R) x $($size.B) at $($at[0]), $($at[1]); in front: $([Desk]::GetForegroundWindow() -eq $top); on top there: $([Desk]::ClassOf([Desk]::WindowFromPoint($middle)))"
  Save-Picture "start"

  # Tab, name, and where the menu is
  $menus = @(
    @(0, "preset", 660, 33), @(791, "rate", 990, 83),
    @(877, "chord", 990, 83), @(877, "interval", 990, 114), @(877, "next note", 990, 269), @(877, "fit", 990, 300),
    @(877, "key", 990, 331), @(877, "scale", 990, 362))
  $results = foreach ($menu in $menus) {
    $tab, $what, $x, $y = $menu
    if ($tab) { Press-At $tab 33; Start-Sleep -Milliseconds 300 }
    $before = Read-Value $x $y
    Press-At $x $y
    $opened = Wait-For { (Find-Menu) -ne [IntPtr]::Zero } 3
    Start-Sleep -Milliseconds 600
    $stayed = (Find-Menu) -ne [IntPtr]::Zero
    Save-Picture $what.Replace(" ", "-")
    $chosen = $false
    if ($stayed) {
      # The last item is never the one from the start.
      $rect = New-Object Desk+Rect; [Desk]::GetWindowRect((Find-Menu), [ref]$rect) | Out-Null
      Press (($rect.L + $rect.R) / 2) ($rect.B - 14)
      $closed = Wait-For { (Find-Menu) -eq [IntPtr]::Zero } 3
      Start-Sleep -Milliseconds 300
      $chosen = $closed -and (Read-Value $x $y) -ne $before
    }
    if (-not $chosen) { $failed += $what }
    "${what}: opened $opened, stayed $stayed, chosen $chosen"
  }
  Say ($results -join "; ")
  Save-Picture "end"
} catch {
  Say "stopped: $_ $($_.ScriptStackTrace -replace "`n", " | ")"
  throw
} finally {
  if (-not $started.HasExited) { $started.Kill() }
}
if ($failed) { throw "These menus don't work: $($failed -join ', ')" }
