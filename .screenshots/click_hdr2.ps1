$src = @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public class ClkHdr {
  public delegate bool CB(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int x; public int y; }
  [StructLayout(LayoutKind.Sequential)] public struct RC { public int l; public int t; public int r; public int b; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(CB c, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, CB c, IntPtr l);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll",EntryPoint="SendMessage")] public static extern IntPtr MsgI(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll",EntryPoint="SendMessage")] public static extern IntPtr MsgR(IntPtr h, uint m, IntPtr w, ref RC r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT p);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, UIntPtr e);
  public static IntPtr main=IntPtr.Zero, rem=IntPtr.Zero;
}
"@
Add-Type -TypeDefinition $src
$target = [uint32]$args[0]

$cb = [ClkHdr+CB]{ param($h,$l)
  $sb = New-Object System.Text.StringBuilder 128
  [void][ClkHdr]::GetClassName($h,$sb,128)
  if ($sb.ToString() -like "*CraftFtpMain*" -and [ClkHdr]::IsWindowVisible($h)) {
    $p=[uint32]0; [void][ClkHdr]::GetWindowThreadProcessId($h,[ref]$p)
    if ($p -eq $target) { [ClkHdr]::main=$h; return $false }
  }
  return $true }
[void][ClkHdr]::EnumWindows($cb,[IntPtr]::Zero)
Write-Output ("main=0x{0:X}" -f [ClkHdr]::main.ToInt64())
if ([ClkHdr]::main -eq [IntPtr]::Zero) { Write-Output "NO_MAIN"; exit 1 }

$cb2 = [ClkHdr+CB]{ param($h,$l)
  $sb = New-Object System.Text.StringBuilder 64
  [void][ClkHdr]::GetClassName($h,$sb,64)
  if ($sb.ToString() -eq "SysListView32" -and [ClkHdr]::GetDlgCtrlID($h) -eq 2003) { [ClkHdr]::rem=$h }
  return $true }
[void][ClkHdr]::EnumChildWindows([ClkHdr]::main,$cb2,[IntPtr]::Zero)
Write-Output ("rem=0x{0:X}" -f [ClkHdr]::rem.ToInt64())
if ([ClkHdr]::rem -eq [IntPtr]::Zero) { Write-Output "NO_REM"; exit 1 }

$hdr = [ClkHdr]::MsgI([ClkHdr]::rem, 0x101F, [IntPtr]::Zero, [IntPtr]::Zero)
Write-Output ("hdr=0x{0:X}" -f $hdr.ToInt64())
if ($hdr -eq [IntPtr]::Zero) { Write-Output "NO_HDR"; exit 1 }
$rc = New-Object ClkHdr+RC
[void][ClkHdr]::MsgR($hdr, 0x1207, [IntPtr]4, [ref]$rc)
$pt = New-Object ClkHdr+PT
$pt.x = [int](($rc.l+$rc.r)/2); $pt.y = [int](($rc.t+$rc.b)/2)
[void][ClkHdr]::ClientToScreen($hdr, [ref]$pt)
Write-Output ("ATTR_RECT l={0} t={1} r={2} b={3}" -f $rc.l,$rc.t,$rc.r,$rc.b)
Write-Output ("CENTER_SCREEN={0},{1}" -f $pt.x,$pt.y)
[ClkHdr]::SetCursorPos($pt.x,$pt.y) | Out-Null; Start-Sleep -Milliseconds 250
[ClkHdr]::mouse_event([uint32]2,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60
[ClkHdr]::mouse_event([uint32]4,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero)
Write-Output "CLICKED"
