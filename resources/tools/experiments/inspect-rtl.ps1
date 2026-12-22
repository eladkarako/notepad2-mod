# Inspects the interactive RTL switch on a built Notepad2-mod executable.
#
# By default it copies the built x64 Release executable and a UTF-8 sample
# file into a temporary folder, starts the copy with its own settings file
# (RTL=1), checks the editor's WS_EX_LAYOUTRTL style before and after the
# Ctrl+Left Shift / Ctrl+Right Shift shortcuts, and optionally saves a
# screenshot of each state. Nothing outside the temporary folder is touched.

param(
  [string]$Exe = '',
  [string]$Sample = '',
  [string]$Out = '',
  [switch]$NoScreenshot
)

$ErrorActionPreference = 'Stop'

if (-not $Exe) {
  $Exe = Join-Path (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')) 'bin\x64\Release\notepad2.exe'
}
if (-not $Sample) {
  $Sample = Join-Path $PSScriptRoot 'samples\rtl-sample.txt'
}
if (-not (Test-Path -LiteralPath $Exe)) {
  throw "Executable not found: $Exe"
}
if (-not (Test-Path -LiteralPath $Sample)) {
  throw "Sample file not found: $Sample"
}

Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class RtlInspect {
  [DllImport("user32.dll", CharSet=CharSet.Unicode)]
  public static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string cls, string title);
  [DllImport("user32.dll")] public static extern IntPtr GetWindowLongPtr(IntPtr h, int index);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern IntPtr GetFocus();
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT rect);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int command);
  [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr SetFocus(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool attach);
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("gdi32.dll")] public static extern uint GetLayout(IntPtr hdc);
  [DllImport("user32.dll")] public static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
  public static void Focus(IntPtr main, IntPtr edit) {
    uint pid;
    uint foreground = GetWindowThreadProcessId(GetForegroundWindow(), out pid);
    uint target = GetWindowThreadProcessId(main, out pid);
    uint current = GetCurrentThreadId();
    if (foreground != 0) AttachThreadInput(current, foreground, true);
    if (target != 0) AttachThreadInput(current, target, true);
    ShowWindow(main, 5);
    BringWindowToTop(main);
    SetForegroundWindow(main);
    SetFocus(edit);
    if (target != 0) AttachThreadInput(current, target, false);
    if (foreground != 0) AttachThreadInput(current, foreground, false);
  }
  public static void Key(byte vk, byte scan, bool up) {
    keybd_event(vk, scan, up ? 2u : 0u, UIntPtr.Zero);
  }
}
"@

function Get-EditorLayout([IntPtr]$Editor) {
  $dc = [RtlInspect]::GetDC($Editor)
  try {
    return [RtlInspect]::GetLayout($dc)
  } finally {
    if ($dc -ne [IntPtr]::Zero) { [RtlInspect]::ReleaseDC($Editor, $dc) | Out-Null }
  }
}

function Save-Screenshot([IntPtr]$Window, [string]$Path) {
  Add-Type -AssemblyName System.Drawing
  $rect = New-Object RtlInspect+RECT
  [RtlInspect]::GetWindowRect($Window, [ref]$rect) | Out-Null
  $width = $rect.Right - $rect.Left
  $height = $rect.Bottom - $rect.Top
  $bitmap = New-Object System.Drawing.Bitmap $width, $height
  $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
  try {
    $graphics.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bitmap.Size)
    $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
  } finally {
    $graphics.Dispose()
    $bitmap.Dispose()
  }
}

function Send-Shortcut([IntPtr]$Main, [IntPtr]$Editor, [bool]$RightShift, [string]$Name) {
  [RtlInspect]::Focus($Main, $Editor)
  Start-Sleep -Milliseconds 80
  [RtlInspect]::Key(0x11, 0x1D, $false)       # Ctrl down
  Start-Sleep -Milliseconds 50
  $scan = if ($RightShift) { [byte]0x36 } else { [byte]0x2A }
  [RtlInspect]::Key(0x10, $scan, $false)      # Shift down
  Start-Sleep -Milliseconds 100
  [RtlInspect]::Key(0x10, $scan, $true)
  [RtlInspect]::Key(0x11, 0x1D, $true)
  Start-Sleep -Milliseconds 400
  $style = [RtlInspect]::GetWindowLongPtr($Editor, -20).ToInt64()
  Write-Host ("{0}: exstyle=0x{1:X}, LAYOUT_RTL={2}" -f $Name, $style, (($style -band 0x400000) -ne 0))
}

$temp = Join-Path ([System.IO.Path]::GetTempPath()) ("notepad2-rtl-experiment-" + $PID + "-" + [Environment]::TickCount)
New-Item -ItemType Directory -Path $temp | Out-Null
$process = $null
try {
  $app = Join-Path $temp 'notepad2.exe'
  $ini = Join-Path $temp 'rtl.ini'
  $text = Join-Path $temp 'sample.txt'
  Copy-Item -LiteralPath $Exe -Destination $app
  Copy-Item -LiteralPath $Sample -Destination $text
  [System.IO.File]::WriteAllText($ini, "[notepad2]`r`n[Settings]`r`nRTL=1`r`n", [System.Text.Encoding]::Unicode)

  $process = Start-Process -FilePath $app -ArgumentList @('-n', '-f', "`"$ini`"", "`"$text`"") -WorkingDirectory $temp -PassThru
  Start-Sleep -Milliseconds 1800
  $process.Refresh()
  $main = $process.MainWindowHandle
  if ($main -eq [IntPtr]::Zero) { throw 'The application window did not appear.' }
  $edit = [RtlInspect]::FindWindowEx($main, [IntPtr]::Zero, 'Scintilla', $null)
  if ($edit -eq [IntPtr]::Zero) { throw 'The Scintilla editor was not found.' }

  $style = [RtlInspect]::GetWindowLongPtr($edit, -20).ToInt64()
  Write-Host ("initial: exstyle=0x{0:X}, LAYOUT_RTL={1}, dclayout=0x{2:X}" -f $style, (($style -band 0x400000) -ne 0), (Get-EditorLayout $edit))

  if ($Out -and -not $NoScreenshot) {
    Save-Screenshot $main (Join-Path $Out 'rtl-initial.png')
  }

  Send-Shortcut $main $edit $false 'Ctrl+LeftShift'
  if ($Out -and -not $NoScreenshot) {
    Save-Screenshot $main (Join-Path $Out 'rtl-to-ltr.png')
  }

  Send-Shortcut $main $edit $true 'Ctrl+RightShift'
  if ($Out -and -not $NoScreenshot) {
    Save-Screenshot $main (Join-Path $Out 'rtl-restored.png')
  }

  $process.CloseMainWindow() | Out-Null
  if (-not $process.WaitForExit(3000)) { $process.Kill() }
}
finally {
  if ($process -ne $null -and -not $process.HasExited) {
    $process.Kill()
  }
  Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
}
